//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

#include "inet/clock/common/ClockEvent_m.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/packet/chunk/ByteCountChunk.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

Define_Module(FlexRayController);

FlexRayController::~FlexRayController()
{
    if (clock && boundaryTimer != nullptr && boundaryTimer->isScheduled())
        clock->cancelClockEvent(boundaryTimer);
    cancelAndDelete(boundaryTimer);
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
        cycleStartedSignal = registerSignal("cycleStarted");
        staticSlotStartedSignal = registerSignal("staticSlotStarted");
        frameAssembledSignal = registerSignal("frameAssembled");
        frameRejectedSignal = registerSignal("frameRejected");
        hostWriteRejectedSignal = registerSignal("hostWriteRejected");
        frameSentSignal = registerSignal("frameSent");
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
    for (int channel = 0; channel < 2; channel++) {
        if (gate("phyOut", channel)->isConnected() != node->channels[channel])
            throw cRuntimeError("FlexRay node '%s' channel %c configuration does not match the PHY ports",
                    par("nodeName").stringValue(), 'A' + channel);
    }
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
    clock->cancelClockEvent(boundaryTimer);
    slots = {};
    for (auto& [key, buffer] : buffers) {
        buffer.payload = nullptr;
        buffer.valid = false;
    }
    running = false;
    staticSlot = 0;
}

void FlexRayController::handleMessageWhenUp(cMessage *message)
{
    if (message == boundaryTimer)
        handleBoundary();
    else if (message->arrivedOn("hostIn")) {
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
        updateBuffer(*packet);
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
        emit(hostWriteRejectedSignal, "missing or invalid FlexRayReq");
        return;
    }
    FlexRayBufferKey key{request->getSlotId(), static_cast<FlexRayChannel>(request->getChannel()),
        request->getCycleRepetition(), request->getCycleOffset()};
    auto it = buffers.find(key);
    if (it == buffers.end()) {
        emit(hostWriteRejectedSignal, "unconfigured transmit buffer");
        return;
    }
    auto& buffer = it->second;
    if (!request->getInvalidate() && (packet.getDataLength().get() % 16 != 0 ||
        (key.slotId > cycle->staticSlots && packet.getDataLength() != B(2 * buffer.configuration->payloadWords)))) {
        emit(hostWriteRejectedSignal, "wrong transmit payload length");
        return;
    }
    buffer.valid = !request->getInvalidate();
    buffer.payload = buffer.valid && packet.getDataLength() > b(0) ? packet.peekData() : nullptr;
    buffer.version++;
}

void FlexRayController::startAtEpoch(int count, clocktime_t epoch)
{
    Enter_Method("startAtEpoch");
    ASSERT(!running && 0 <= count && count <= cycle->cycleCountMax);
    running = true;
    cycleCount = count;
    cycleStart = epoch;
    scheduleBoundary(CYCLE_START, 0);
}

clocktime_t FlexRayController::timeAtMacrotick(int macrotick) const
{
    return cycleStart + ClockTime(macrotick, SIMTIME_US);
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
                cycleStart = timeAtMacrotick(cycle->macroPerCycle);
                cycleCount = (cycleCount + 1) % (cycle->cycleCountMax + 1);
                scheduleBoundary(CYCLE_START, 0);
            }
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
    for (int channel = 0; channel < 2; channel++) {
        auto& slot = slots[channel];
        if (slot.elementOpen) {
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

void FlexRayController::transmitFrame(int channel, bool dynamic)
{
    auto& slot = slots[channel];
    if (slot.outgoing != nullptr) {
        auto command = new FlexRayPhyCommand(FlexRayPhyCommand::FRAME);
        command->tssBits = cycle->tssBits;
        command->ignoreAfterTx = node->ignoreAfterTx;
        command->dynamic = dynamic;
        command->encapsulate(slot.outgoing.release());
        send(command, "phyOut", channel);
    }
}

void FlexRayController::handlePhyEvent(int channel, FlexRayPhyEvent& event)
{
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
    // PS10 §§4.5 and 6.3.4.2.1: framing, CRC and slot semantics are separate checks.
    if (event.start < staticSlotStart)
        emit(frameRejectedSignal, "spanning frame");
    else if (header->getHeaderCrc() != computeFlexRayHeaderCrc(*header))
        emit(frameRejectedSignal, "header CRC");
    else if (trailer->getFrameCrc() != computeFlexRayFrameCrc(bytes, static_cast<FlexRayChannel>(channel)))
        emit(frameRejectedSignal, "frame CRC");
    else if (header->getFrameId() != staticSlot || header->getCycleCount() != cycleCount ||
        header->getPayloadWords() != cycle->staticPayloadWords ||
        (header->getStartup() && !header->getSync()) || (!header->getNonNull() && header->getPayloadPreamble())) {
        slot.contentError = true;
        emit(frameRejectedSignal, "static slot content");
    }
    else if (slot.incoming == nullptr) {
        slot.reference = event.reference;
        slot.incoming = std::move(packet);
    }
}

void FlexRayController::deliverFrame(int channel, Packet& frame)
{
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
    send(packet, "hostOut");
}

void FlexRayController::commitTransmission(Slot& slot)
{
    if (slot.frameSent && slot.selected != nullptr && slot.selected->configuration->singleShot &&
        slot.selected->version == slot.version) {
        slot.selected->payload = nullptr;
        slot.selected->valid = false;
    }
}

} // namespace inet::flexray
