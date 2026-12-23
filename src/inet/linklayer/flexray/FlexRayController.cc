//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

#include <cmath>

#include "inet/clock/common/ClockEvent_m.h"
#include "inet/clock/model/OscillatorBasedClock.h"
#include "inet/clock/oscillator/ConstantDriftOscillator.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/packet/Message.h"
#include "inet/common/packet/chunk/ByteCountChunk.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

Define_Module(FlexRayController);
Register_Class(FlexRayBufferEvent);

FlexRayController::~FlexRayController()
{
    if (clock && boundaryTimer != nullptr && boundaryTimer->isScheduled())
        clock->cancelClockEvent(boundaryTimer);
    cancelAndDelete(boundaryTimer);
    for (auto timer : dynamicTimers) {
        if (clock && timer != nullptr && timer->isScheduled())
            clock->cancelClockEvent(timer);
        cancelAndDelete(timer);
    }
    for (auto timer : {wakeupTimer, wakeupNoiseTimer, startupTimer, startupAuxTimer}) {
        if (clock && timer != nullptr && timer->isScheduled())
            clock->cancelClockEvent(timer);
        cancelAndDelete(timer);
    }
}

void FlexRayController::initialize(int stage)
{
    OperationalBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        clock.reference(this, "clockModule", true);
        configuration.reference(this, "configurationModule", true);
        boundaryTimer = new ClockEvent("boundaryTimer");
        // Incoming decode/idle indications at a boundary precede the MAC timer.
        boundaryTimer->setSchedulingPriority(10);
        for (auto& timer : dynamicTimers) {
            timer = new ClockEvent("dynamicTimer");
            timer->setSchedulingPriority(9);
        }
        wakeupTimer = new ClockEvent("wakeupTimer");
        wakeupTimer->setSchedulingPriority(10);
        wakeupNoiseTimer = new ClockEvent("wakeupNoiseTimer");
        wakeupNoiseTimer->setSchedulingPriority(10);
        startupTimer = new ClockEvent("startupTimer");
        startupTimer->setSchedulingPriority(10);
        startupAuxTimer = new ClockEvent("startupAuxTimer");
        startupAuxTimer->setSchedulingPriority(10);
        cycleStartedSignal = registerSignal("cycleStarted");
        staticSlotStartedSignal = registerSignal("staticSlotStarted");
        frameAssembledSignal = registerSignal("frameAssembled");
        frameRejectedSignal = registerSignal("frameRejected");
        hostWriteRejectedSignal = registerSignal("hostWriteRejected");
        bufferEventSignal = registerSignal("bufferEvent");
        frameSentSignal = registerSignal("frameSent");
        dynamicSlotSignals = {registerSignal("dynamicSlotA"), registerSignal("dynamicSlotB")};
        dynamicOverrunSignal = registerSignal("dynamicOverrun");
        symbolWindowStartedSignal = registerSignal("symbolWindowStarted");
        networkIdleStartedSignal = registerSignal("networkIdleStarted");
        stateSignal = registerSignal("controllerState");
        syncMeasuredSignal = registerSignal("syncMeasured");
        startupIdentityEligibleSignal = registerSignal("startupIdentityEligible");
        syncOverflowSignal = registerSignal("syncOverflow");
        offsetCorrectionSignal = registerSignal("offsetCorrection");
        offsetStatusSignal = registerSignal("offsetCorrectionStatus");
        rateCorrectionSignal = registerSignal("rateCorrection");
        rateStatusSignal = registerSignal("rateCorrectionStatus");
        wakeupResultSignal = registerSignal("wakeupResult");
        hostCommandRejectedSignal = registerSignal("hostCommandRejected");
        casSentSignal = registerSignal("casSent");
        coldstartAttemptsSignal = registerSignal("coldstartAttempts");
        startupChannelSignal = registerSignal("startupChannel");
        startupGridSignal = registerSignal("startupGrid");
        startupAbortedSignal = registerSignal("startupAborted");

        WATCH_EXPR("state", std::string(getStateName(state)));
        WATCH(wakeupChannel);
        WATCH(wakeupSymbolsSent);
        WATCH(coldstartAttempts);
        WATCH(coldstartInhibited);
        WATCH(startupChannel);
        WATCH(startupSourceId);
        WATCH(startupGrid);
        WATCH(startupConfirmed);

        WATCH(running);
        WATCH(cycleCount);
        WATCH(cycleStart);
        WATCH(staticSlot);
        WATCH(dynamicSegment);
        WATCH_EXPR("dynamicSlotA", dynamicSegment && node != nullptr && node->channels[0] ? dynamicChannels[0].id : 0);
        WATCH_EXPR("dynamicSlotB", dynamicSegment && node != nullptr && node->channels[1] ? dynamicChannels[1].id : 0);
        WATCH_EXPR("channelBusyA", channelBusy[0]);
        WATCH_EXPR("channelBusyB", channelBusy[1]);

        WATCH(synchronize);
        WATCH_EXPR("offsetCorrectionMicroticks", offsetTerm.value);
        WATCH_EXPR("rateCorrectionMicroticks", rateTerm.value);
        WATCH_EXPR("appliedRateMicroticks", appliedRate);
        WATCH(missingDoubleCycles);
    }
    else if (stage == INITSTAGE_LINK_LAYER)
        registerService(flexrayProtocol, gate("hostIn"), SP_REQUEST);
}

bool FlexRayController::isInitializeStage(int stage) const
{
    return stage == INITSTAGE_LINK_LAYER;
}

bool FlexRayController::isModuleStartStage(int stage) const
{
    return stage == ModuleStartOperation::STAGE_LINK_LAYER;
}

bool FlexRayController::isModuleStopStage(int stage) const
{
    return stage == ModuleStopOperation::STAGE_LINK_LAYER;
}

void FlexRayController::handleStartOperation(LifecycleOperation *operation)
{
    cycle = &configuration->getCycle();
    node = &configuration->getNode(par("nodeName").stringValue());
    auto oscillatorClock = dynamic_cast<const OscillatorBasedClock *>(clock.get());
    if (oscillatorClock == nullptr || typeid(*oscillatorClock) != typeid(OscillatorBasedClock) ||
        !oscillatorClock->par("useFutureEventSet").boolValue())
        throw cRuntimeError("FlexRay requires an OscillatorBasedClock with future event set scheduling");
    auto oscillator = dynamic_cast<const ConstantDriftOscillator *>(oscillatorClock->getOscillator());
    if (oscillator == nullptr || oscillator->getNominalTickLength() != SimTime(25, SIMTIME_NS))
        throw cRuntimeError("FlexRay requires a constant drift oscillator with a 25 ns nominal tick");
    double drift = units::values::ppm(oscillator->par("driftRate")).get() * 1e-6;
    if (std::abs(drift) > cycle->clockDeviationMax)
        throw cRuntimeError("FlexRay oscillator drift exceeds gClockDeviationMax");
    simtime_t granularity = oscillatorClock->par("clockGranularity");
    if (granularity != SIMTIME_ZERO && granularity != oscillator->getNominalTickLength())
        throw cRuntimeError("FlexRay requires oscillator microtick clock granularity");
    for (int channel = 0; channel < 2; channel++) {
        if (gate("phyOut", channel)->isConnected() != node->channels[channel])
            throw cRuntimeError("FlexRay node '%s' channel %c configuration does not match the PHY ports",
                    par("nodeName").stringValue(), 'A' + channel);
        driverAwake[channel] = node->channels[channel] && par("initiallyAwake").boolValue();
        if (driverAwake[channel])
            sendWakeupConfiguration(channel);
    }
    wakeupChannel = node->channels[0] ? 0 : 1;
    for (const auto& entry : node->transmit)
        buffers.try_emplace(entry.key, TransmitBuffer{&entry, nullptr});
}

void FlexRayController::handleStopOperation(LifecycleOperation *operation)
{
    clearController();
}

void FlexRayController::handleCrashOperation(LifecycleOperation *operation)
{
    clearController();
}

void FlexRayController::clearController()
{
    cancelSchedule();
    clearStartupTimers();
    clearWakeupTimers();
    for (auto& [key, buffer] : buffers) {
        bool wasValid = buffer.valid;
        uint64_t clearedVersion = buffer.version;
        buffer.payload = nullptr;
        buffer.valid = false;
        if (wasValid) {
            FlexRayBufferEvent cleared;
            cleared.kind = FlexRayBufferEvent::Kind::BUFFER_CLEARED;
            cleared.key = key;
            cleared.previousValidVersion = clearedVersion;
            cleared.reason = "lifecycle";
            emit(bufferEventSignal, &cleared);
        }
    }
    coldstartInhibited = true;
    channelBusy = {};
    channelFrameThreshold = {};
    setState(CONFIG);
}

void FlexRayController::cancelSchedule()
{
    if (boundaryTimer->isScheduled())
        clock->cancelClockEvent(boundaryTimer);
    for (auto timer : dynamicTimers)
        if (timer->isScheduled())
            clock->cancelClockEvent(timer);
    for (auto& slot : slots) {
        if (slot.snapshotValid && slot.selected != nullptr) {
            FlexRayBufferEvent resolved;
            resolved.kind = FlexRayBufferEvent::Kind::SNAPSHOT_RESOLVED;
            resolved.key = slot.selected->configuration->key;
            resolved.version = slot.version;
            resolved.frameSent = slot.frameSent;
            emit(bufferEventSignal, &resolved);
        }
    }
    slots = {};
    running = false;
    dynamicSegment = false;
    synchronize = false;
    appliedRate = 0;
    missingDoubleCycles = 0;
    passiveRecoveryPairs = 0;
    offsetTerm = {};
    rateTerm = {};
    staticSlot = 0;
}

void FlexRayController::handleMessageWhenUp(cMessage *message)
{
    if (message == boundaryTimer)
        handleBoundary();
    else if (message == dynamicTimers[0] || message == dynamicTimers[1])
        handleDynamicBoundary(message == dynamicTimers[0] ? 0 : 1);
    else if (message == wakeupTimer)
        handleWakeupTimer();
    else if (message == wakeupNoiseTimer)
        handleWakeupNoiseTimer();
    else if (message == startupTimer || message == startupAuxTimer)
        handleStartupTimer(message == startupAuxTimer);
    else if (message->arrivedOn("hostIn")) {
        std::unique_ptr<cMessage> owner(message);
        if (auto packet = dynamic_cast<Packet *>(message))
            updateBuffer(*packet);
        else if (auto tagged = dynamic_cast<Message *>(message)) {
            const auto& request = tagged->findTag<FlexRayCommandReq>();
            if (request != nullptr)
                handleHostCommand(*request);
            else
                emit(hostCommandRejectedSignal, "missing FlexRayCommandReq");
        }
        else
            emit(hostCommandRejectedSignal, "expected a tagged FlexRay command");
    }
    else {
        std::unique_ptr<FlexRayPhyEvent> event(check_and_cast<FlexRayPhyEvent *>(message));
        handlePhyEvent(message->getArrivalGate()->getIndex(), *event);
    }
}

void FlexRayController::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void FlexRayController::updateBuffer(Packet& packet)
{
    const auto& request = packet.findTag<FlexRayReq>();
    if (request == nullptr || request->getChannel() < 0 || request->getChannel() > 1) {
        EV_WARN << "Rejecting host write: missing or invalid FlexRayReq" << endl;
        emit(hostWriteRejectedSignal, "missing or invalid FlexRayReq");
        FlexRayBufferEvent rejected;
        rejected.kind = FlexRayBufferEvent::Kind::WRITE_REJECTED;
        rejected.reason = "missing or invalid FlexRayReq";
        emit(bufferEventSignal, &rejected);
        return;
    }
    FlexRayBufferKey key{request->getSlotId(), static_cast<FlexRayChannel>(request->getChannel()),
        request->getCycleRepetition(), request->getCycleOffset()};
    auto it = buffers.find(key);
    if (it == buffers.end()) {
        EV_WARN << "Rejecting host write for unconfigured slot " << key.slotId
                << " on channel " << "AB"[request->getChannel()] << ", repetition " << key.cycleRepetition
                << ", offset " << key.cycleOffset << endl;
        emit(hostWriteRejectedSignal, "unconfigured transmit buffer");
        FlexRayBufferEvent rejected;
        rejected.kind = FlexRayBufferEvent::Kind::WRITE_REJECTED;
        rejected.key = key;
        rejected.reason = "unconfigured transmit buffer";
        emit(bufferEventSignal, &rejected);
        return;
    }
    auto& buffer = it->second;
    if (!request->getInvalidate() && (packet.getDataLength().get() % 16 != 0 ||
        (key.slotId > cycle->staticSlots && packet.getDataLength() != B(2 * buffer.configuration->payloadWords)))) {
        EV_WARN << "Rejecting host write of " << packet.getDataLength() << " for slot " << key.slotId
                << " on channel " << "AB"[request->getChannel()] << ": wrong payload length" << endl;
        emit(hostWriteRejectedSignal, "wrong transmit payload length");
        FlexRayBufferEvent rejected;
        rejected.kind = FlexRayBufferEvent::Kind::WRITE_REJECTED;
        rejected.key = key;
        rejected.reason = "wrong transmit payload length";
        emit(bufferEventSignal, &rejected);
        return;
    }
    bool hadValid = buffer.valid;
    uint64_t previousVersion = buffer.version;
    buffer.valid = !request->getInvalidate();
    buffer.payload = buffer.valid && packet.getDataLength() > b(0) ? packet.peekData() : nullptr;
    buffer.version++;
    FlexRayBufferEvent event;
    event.kind = request->getInvalidate() ?
        FlexRayBufferEvent::Kind::BUFFER_INVALIDATED :
        FlexRayBufferEvent::Kind::BUFFER_UPDATED;
    event.key = key;
    event.version = buffer.version;
    if (hadValid)
        event.previousValidVersion = previousVersion;
    emit(bufferEventSignal, &event);
    EV_DETAIL << (buffer.valid ? "Updated" : "Invalidated") << " transmit buffer for slot " << key.slotId
              << " on channel " << "AB"[request->getChannel()] << ", repetition " << key.cycleRepetition
              << ", offset " << key.cycleOffset << ", version " << buffer.version << endl;
}

void FlexRayController::startAtEpoch(int count, clocktime_t epoch, bool synchronize)
{
    Enter_Method("startAtEpoch");
    ASSERT(!running && 0 <= count && count <= cycle->cycleCountMax);
    running = true;
    this->synchronize = synchronize;
    setState(NORMAL_ACTIVE);
    cycleCount = count;
    cycleStart = epoch;
    scheduleBoundary(CYCLE_START, 0);
}

clocktime_t FlexRayController::timeAtMacrotick(int macrotick) const
{
    int macroPerCycle = cycle->macroPerCycle;
    int microPerCycle = 40 * macroPerCycle + appliedRate;
    int offsetStart = node->offsetCorrectionStart;
    int ticks;
    if ((cycleCount % 2 == 0) || macrotick <= offsetStart)
        ticks = FlexRayClockCorrection::elapsedMicroticks(macrotick, macroPerCycle, microPerCycle);
    else {
        int elapsed = FlexRayClockCorrection::elapsedMicroticks(offsetStart, macroPerCycle, microPerCycle);
        ticks = elapsed + FlexRayClockCorrection::elapsedMicroticks(macrotick - offsetStart, macroPerCycle - offsetStart,
                microPerCycle - elapsed + offsetTerm.value);
    }
    return cycleStart + ClockTime(25 * ticks, SIMTIME_NS);
}

void FlexRayController::scheduleBoundary(Boundary boundary, int macrotick)
{
    boundaryTimer->setKind(boundary);
    clock->scheduleClockEventAt(timeAtMacrotick(macrotick), boundaryTimer);
}

void FlexRayController::handleBoundary()
{
    switch (boundaryTimer->getKind()) {
        case CYCLE_START:
            beginCycleMeasurements();
            EV_DETAIL << "Starting cycle " << cycleCount << " at local clock time " << cycleStart << endl;
            emit(cycleStartedSignal, static_cast<long>(cycleCount));
            staticSlot = 1;
            beginStaticSlot();
            break;
        case STATIC_ACTION:
            for (int channel = 0; channel < 2; channel++)
                transmitFrame(channel, false);
            scheduleBoundary(STATIC_END, staticSlot * cycle->staticSlot);
            break;
        case STATIC_END:
            endStaticSlot();
            if (staticSlot < cycle->staticSlots) {
                staticSlot++;
                beginStaticSlot();
            }
            else {
                staticSlot = 0;
                if (cycle->minislots)
                    scheduleBoundary(DYNAMIC_START, cycle->getDynamicStart());
                else
                    scheduleBoundary(SYMBOL_WINDOW_START, cycle->getSymbolWindowStart());
            }
            break;
        case DYNAMIC_START:
            startDynamicSegment();
            scheduleBoundary(SYMBOL_WINDOW_START, cycle->getSymbolWindowStart());
            break;
        case SYMBOL_WINDOW_START:
            endDynamicSegment();
            emit(symbolWindowStartedSignal, static_cast<long>(cycleCount));
            scheduleBoundary(NETWORK_IDLE_START, cycle->getNetworkIdleStart());
            break;
        case NETWORK_IDLE_START:
            emit(networkIdleStartedSignal, static_cast<long>(cycleCount));
            calculateClockCorrection();
            scheduleBoundary(CYCLE_END, cycle->macroPerCycle);
            break;
        case CYCLE_END:
            advanceCycle();
            break;
        default:
            throw cRuntimeError("Unknown FlexRay controller boundary");
    }
}

void FlexRayController::beginStaticSlot()
{
    staticSlotStart = simTime();
    emit(staticSlotStartedSignal, static_cast<long>(staticSlot));
    for (int channel = 0; channel < 2; channel++)
        assembleFrame(channel, staticSlot);
    scheduleBoundary(STATIC_ACTION, (staticSlot - 1) * cycle->staticSlot + cycle->actionPoint);
}

void FlexRayController::endStaticSlot()
{
    measureStaticSlot();
    for (int channel = 0; channel < 2; channel++) {
        auto& slot = slots[channel];
        if (slot.elementOpen) {
            EV_DETAIL << "Rejecting frame spanning the end of static slot " << staticSlot << " in cycle "
                      << cycleCount << " on channel " << "AB"[channel] << endl;
            emit(frameRejectedSignal, "spanning frame");
            slot.waitForIdle = true;
        }
        if (slot.incoming != nullptr)
            deliverFrame(channel, *slot.incoming);
        commitTransmission(slot);
        slot = Slot{nullptr, 0, nullptr, nullptr, CLOCKTIME_ZERO, false, slot.waitForIdle};
    }
}

void FlexRayController::assembleFrame(int channel, int slotId)
{
    if (!driverAwake[channel])
        return;
    if (state != NORMAL_ACTIVE && !(sendingStartupFrames() && slotId == node->keySlotId))
        return;
    const auto channelId = static_cast<FlexRayChannel>(channel);
    auto it = buffers.lower_bound(FlexRayBufferKey{slotId, channelId, 0, 0});
    for (; it != buffers.end() && it->first.slotId == slotId && it->first.channel == channelId; ++it) {
        if (it->first.matchesCycle(cycleCount))
            break;
    }
    if (it == buffers.end() || it->first.slotId != slotId || it->first.channel != channelId)
        return;
    auto& buffer = it->second;
    if (slotId > cycle->staticSlots && !buffer.valid)
        return;

    // PS10 §§5.3.2 and 9.3.2.7: assemble from the value available at slot start.
    auto& slot = slots[channel];
    slot.selected = &buffer;
    slot.version = buffer.version;
    slot.snapshotValid = buffer.valid;
    if (buffer.valid) {
        FlexRayBufferEvent event;
        event.kind = FlexRayBufferEvent::Kind::SNAPSHOT_SELECTED;
        event.key = buffer.configuration->key;
        event.version = slot.version;
        emit(bufferEventSignal, &event);
    }
    auto header = makeShared<FlexRayHeader>();
    header->setFrameId(slotId);
    header->setCycleCount(cycleCount);
    header->setNonNull(buffer.valid);
    header->setStartup(slotId == node->keySlotId);
    header->setSync(slotId == node->keySlotId);
    header->setPayloadWords(buffer.configuration->payloadWords);
    header->setHeaderCrc(buffer.configuration->headerCrc);
    slot.outgoing = std::make_unique<Packet>("flexRayFrame", header);
    const auto length = B(2 * header->getPayloadWords());
    if (buffer.valid && buffer.payload != nullptr && length > B(0))
        slot.outgoing->insertAtBack(buffer.payload->peek(b(0), std::min(b(length), buffer.payload->getChunkLength())));
    auto padding = b(length + B(5)) - slot.outgoing->getDataLength();
    if (padding > b(0))
        slot.outgoing->insertAtBack(makeShared<ByteCountChunk>(B(padding), 0));
    auto trailer = makeShared<FlexRayTrailer>();
    trailer->setFrameCrc(computeFlexRayFrameCrc(slot.outgoing->peekAllAsBytes()->getBytes(), channelId));
    slot.outgoing->insertAtBack(trailer);
    slot.outgoing->addTag<PacketProtocolTag>()->setProtocol(&flexrayProtocol);
    emit(frameAssembledSignal, slot.outgoing.get());
}

void FlexRayController::transmitFrame(int channel, bool dynamic, clocktime_t stopTime)
{
    auto& slot = slots[channel];
    if (slot.outgoing != nullptr) {
        auto command = new FlexRayPhyCommand(FlexRayPhyCommand::FRAME);
        command->tssBits = cycle->tssBits;
        command->ignoreAfterTx = node->ignoreAfterTx;
        command->dynamic = dynamic;
        command->stopTime = stopTime;
        command->encapsulate(slot.outgoing.release());
        send(command, "phyOut", channel);
    }
}

void FlexRayController::handlePhyEvent(int channel, FlexRayPhyEvent& event)
{
    if (event.event == FlexRayPhyEvent::START || event.event == FlexRayPhyEvent::IDLE) {
        channelBusy[channel] = event.event == FlexRayPhyEvent::START;
        channelFrameThreshold[channel] = false;
    }
    else if (event.event == FlexRayPhyEvent::THRESHOLD)
        channelFrameThreshold[channel] = true;
    handleWakeupEvent(channel, event);
    handleStartupEvent(channel, event);
    if (dynamicSegment) {
        handleDynamicEvent(channel, event);
        return;
    }
    auto& slot = slots[channel];
    switch (event.event) {
        case FlexRayPhyEvent::IDLE:
            slot.waitForIdle = false;
            slot.elementOpen = false;
            break;
        case FlexRayPhyEvent::REFERENCE:
            if (staticSlot != 0 && !slot.waitForIdle)
                slot.elementOpen = true;
            break;
        case FlexRayPhyEvent::DECODED:
            slot.elementOpen = false;
            if (staticSlot != 0 && !slot.waitForIdle)
                receiveFrame(channel, event);
            break;
        case FlexRayPhyEvent::ERROR:
            slot.elementOpen = false;
            if (staticSlot != 0 && !slot.waitForIdle)
                emit(frameRejectedSignal, event.reason);
            break;
        case FlexRayPhyEvent::FRAME_SENT:
            slot.frameSent = true;
            emit(frameSentSignal, event.getEncapsulatedPacket());
            break;
        default:
            break;
    }
}

void FlexRayController::receiveFrame(int channel, FlexRayPhyEvent& event)
{
    std::unique_ptr<Packet> packet(check_and_cast<Packet *>(event.decapsulate()));
    auto& slot = slots[channel];
    const auto& header = packet->peekAtFront<FlexRayHeader>(B(5));
    auto trailer = packet->peekAtBack<FlexRayTrailer>(B(3));
    auto bytes = packet->peekDataAsBytes()->getBytes();
    bytes.resize(bytes.size() - 3);
    int slotId = dynamicSegment ? dynamicChannels[channel].id : staticSlot;
    simtime_t slotStart = dynamicSegment ? dynamicChannels[channel].start : staticSlotStart;
    bool invalidContent = header->getFrameId() != slotId || header->getCycleCount() != cycleCount;
    if (dynamicSegment)
        invalidContent |= header->getSync() || header->getStartup() || !header->getNonNull();
    else
        invalidContent |= header->getPayloadWords() != cycle->staticPayloadWords ||
            (header->getStartup() && !header->getSync()) || (!header->getNonNull() && header->getPayloadPreamble());
    // PS10 §§4.5 and 6.3.4.2.1: framing, CRC and slot semantics are separate checks.
    const char *rejectionReason = nullptr;
    if (event.start < slotStart)
        rejectionReason = "spanning frame";
    else if (header->getHeaderCrc() != computeFlexRayHeaderCrc(*header))
        rejectionReason = "header CRC";
    else if (trailer->getFrameCrc() != computeFlexRayFrameCrc(bytes, static_cast<FlexRayChannel>(channel)))
        rejectionReason = "frame CRC";
    else if (invalidContent) {
        slot.contentError = true;
        rejectionReason = dynamicSegment ? "dynamic slot content" : "static slot content";
    }
    if (rejectionReason != nullptr) {
        EV_DETAIL << "Rejecting frame " << header->getFrameId() << " (cycle " << unsigned(header->getCycleCount())
                  << ") on channel " << "AB"[channel] << " in slot " << slotId << ", local cycle "
                  << cycleCount << ": " << rejectionReason << endl;
        emit(frameRejectedSignal, rejectionReason);
    }
    else if (slot.incoming == nullptr) {
        slot.reference = event.reference;
        slot.incoming = std::move(packet);
    }
}

void FlexRayController::deliverFrame(int channel, Packet& frame)
{
    if ((state != NORMAL_ACTIVE && state != NORMAL_PASSIVE) || !gate("hostOut")->isPathOK())
        return;
    auto header = frame.popAtFront<FlexRayHeader>(B(5));
    if (!header->getNonNull())
        return;
    frame.popAtBack<FlexRayTrailer>(B(3));
    auto packet = new Packet("flexRayPayload");
    if (frame.getDataLength() > b(0))
        packet->insertAtBack(frame.peekData());
    auto indication = packet->addTag<FlexRayInd>();
    indication->setSlotId(header->getFrameId());
    indication->setCycleCount(header->getCycleCount());
    indication->setChannel(channel);
    auto dispatch = packet->addTag<DispatchProtocolReq>();
    dispatch->setProtocol(&flexrayProtocol);
    dispatch->setServicePrimitive(SP_INDICATION);
    EV_INFO << "Delivering payload from frame " << header->getFrameId() << " in cycle "
            << unsigned(header->getCycleCount()) << " on channel " << "AB"[channel]
            << ", length " << packet->getDataLength() << endl;
    send(packet, "hostOut");
}

void FlexRayController::commitTransmission(Slot& slot)
{
    if (slot.snapshotValid && slot.selected != nullptr) {
        FlexRayBufferEvent resolved;
        resolved.kind = FlexRayBufferEvent::Kind::SNAPSHOT_RESOLVED;
        resolved.key = slot.selected->configuration->key;
        resolved.version = slot.version;
        resolved.frameSent = slot.frameSent;
        emit(bufferEventSignal, &resolved);
    }
    if (slot.frameSent && slot.selected != nullptr && slot.selected->configuration->singleShot &&
        slot.selected->version == slot.version && slot.selected->valid) {
        uint64_t clearedVersion = slot.selected->version;
        slot.selected->payload = nullptr;
        slot.selected->valid = false;
        FlexRayBufferEvent cleared;
        cleared.kind = FlexRayBufferEvent::Kind::BUFFER_CLEARED;
        cleared.key = slot.selected->configuration->key;
        cleared.previousValidVersion = clearedVersion;
        cleared.reason = "singleShotConsumed";
        emit(bufferEventSignal, &cleared);
    }
}

} // namespace inet::flexray
