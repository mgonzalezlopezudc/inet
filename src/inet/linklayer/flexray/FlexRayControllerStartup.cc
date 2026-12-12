//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

#include "inet/clock/common/ClockEvent_m.h"

namespace inet::flexray {

bool FlexRayController::startupInProgress() const
{
    return state >= COLDSTART_LISTEN && state <= INTEGRATION_CONSISTENCY_CHECK;
}

bool FlexRayController::sendingStartupFrames() const
{
    return state == COLDSTART_COLLISION_RESOLUTION || state == COLDSTART_CONSISTENCY_CHECK || state == COLDSTART_JOIN;
}

bool FlexRayController::canLeadColdstart() const
{
    return !coldstartInhibited && node->keySlotId != 0 && coldstartAttempts > 1;
}

void FlexRayController::enterStartupListen()
{
    cancelSchedule();
    clearStartupTimers();
    startupCandidates = {};
    startupIdentities.clear();
    startupReference = {};
    startupChannel = -1;
    startupGrid = false;
    startupConfirmed = false;
    startupSourceId = 0;
    if (canLeadColdstart()) {
        setState(COLDSTART_LISTEN);
        if (!channelBusy[0] && !channelBusy[1])
            clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), startupTimer);
        clock->scheduleClockEventAfter(ClockTime(25LL * node->listenTimeout * cycle->listenNoise, SIMTIME_NS), startupAuxTimer);
    }
    else
        setState(INTEGRATION_LISTEN);
}

void FlexRayController::clearStartupTimers()
{
    if (startupTimer->isScheduled())
        clock->cancelClockEvent(startupTimer);
    if (startupAuxTimer->isScheduled())
        clock->cancelClockEvent(startupAuxTimer);
}

void FlexRayController::beginColdstartAttempt(bool sendCas)
{
    clearStartupTimers();
    ASSERT(coldstartAttempts > 0);
    coldstartAttempts--;
    EV_INFO << "Beginning coldstart attempt with " << coldstartAttempts << " attempts remaining" << endl;
    emit(coldstartAttemptsSignal, static_cast<long>(coldstartAttempts));
    startupCycles = 0;
    setState(COLDSTART_COLLISION_RESOLUTION);
    if (sendCas) {
        for (int channel = 0; channel < 2; channel++) {
            if (driverAwake[channel] && !channelBusy[channel]) {
                auto command = new FlexRayPhyCommand(FlexRayPhyCommand::LOW);
                command->lowBits = cycle->tssBits + 30;
                command->ignoreAfterTx = node->ignoreAfterTx;
                send(command, "phyOut", channel);
                EV_DETAIL << "Sent collision avoidance symbol on channel " << "AB"[channel] << endl;
                emit(casSentSignal, static_cast<long>(channel));
            }
        }
        // PS10 Figure 8-25 starts the leader one static slot before cycle 0.
        running = true;
        synchronize = true;
        cycleStart = clock->getClockTime() + ClockTime(cycle->staticSlot, SIMTIME_US);
        cycleCount = 0;
        scheduleBoundary(CYCLE_START, 0);
    }
}

void FlexRayController::handleStartupTimer(bool auxiliary)
{
    if (state == COLDSTART_LISTEN) {
        // PS10 Figure 7-15 requires an idle attached channel after the noise timeout.
        bool idleA = !channelBusy[0];
        bool idleB = !channelBusy[1];
        bool mayStart = auxiliary ? (node->channels[0] && idleA) || (node->channels[1] && idleB) : idleA && idleB;
        if (mayStart)
            beginColdstartAttempt(true);
    }
    else if (state == INITIALIZE_SCHEDULE) {
        if (auxiliary) {
            // The selected channel's microtick offset timer establishes the MTG
            // before validation of the remaining frame bytes can complete.
            const auto& candidate = startupCandidates[startupChannel];
            int macro = (candidate.frameId - 1) * cycle->staticSlot + node->macroInitialOffset[startupChannel];
            cycleStart = clock->getClockTime() - ClockTime(macro, SIMTIME_US);
            cycleCount = candidate.evenCycle + 1;
            appliedRate = (startupReference[startupChannel] - candidate.reference).raw() / ClockTime(25, SIMTIME_NS).raw() -
                40 * cycle->macroPerCycle;
            startupGrid = true;
            emit(startupGridSignal, static_cast<long>(startupChannel));
            if (startupConfirmed)
                confirmStartupGrid();
        }
        else
            abortStartup("startup frame pair timed out");
    }
}

void FlexRayController::handleStartupEvent(int channel, FlexRayPhyEvent& event)
{
    if (!startupInProgress())
        return;
    bool headerOrCas = event.event == FlexRayPhyEvent::HEADER || event.event == FlexRayPhyEvent::CAS;
    if (headerOrCas && (state == COLDSTART_COLLISION_RESOLUTION || state == COLDSTART_GAP)) {
        abortStartup("received a frame header or collision avoidance symbol during coldstart");
        return;
    }
    if (state == COLDSTART_LISTEN) {
        if (event.event == FlexRayPhyEvent::START && startupTimer->isScheduled())
            clock->cancelClockEvent(startupTimer);
        if (event.event == FlexRayPhyEvent::IDLE) {
            // While listening, an unscheduled noise timer means the timeout already expired.
            if (!startupAuxTimer->isScheduled()) {
                beginColdstartAttempt(true);
                return;
            }
            if (!channelBusy[0] && !channelBusy[1] && !startupTimer->isScheduled())
                clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), startupTimer);
        }
        if (headerOrCas) {
            if (startupAuxTimer->isScheduled())
                clock->cancelClockEvent(startupAuxTimer);
            clock->scheduleClockEventAfter(ClockTime(25LL * node->listenTimeout * cycle->listenNoise, SIMTIME_NS), startupAuxTimer);
        }
    }
    if (state != COLDSTART_LISTEN && state != INTEGRATION_LISTEN && state != INITIALIZE_SCHEDULE)
        return;

    if (event.event == FlexRayPhyEvent::REFERENCE) {
        if (startupChannel != channel)
            startupReference[channel] = event.reference;
        if (state != INITIALIZE_SCHEDULE || startupChannel != -1)
            return;
        const auto& candidate = startupCandidates[channel];
        if (candidate.frameId == 0)
            return;
        auto expected = candidate.reference + ClockTime(cycle->macroPerCycle, SIMTIME_US);
        auto window = ClockTime(node->rateCorrectionOut * 25, SIMTIME_NS);
        if (event.reference < expected - window || event.reference > expected + window)
            return;
        startupChannel = channel;
        startupReference[channel] = event.reference;
        emit(startupChannelSignal, static_cast<long>(channel));
        auto initialOffset = ClockTime(25 * node->microInitialOffset[channel], SIMTIME_NS);
        clock->scheduleClockEventAt(std::max(clock->getClockTime(), event.reference + initialOffset), startupAuxTimer);
    }
    else if (event.event == FlexRayPhyEvent::DECODED)
        receiveStartupFrame(channel, event);
}

void FlexRayController::receiveStartupFrame(int channel, FlexRayPhyEvent& event)
{
    if (event.reference == CLOCKTIME_ZERO || startupReference[channel] != event.reference)
        return;
    auto packet = check_and_cast<const Packet *>(event.getEncapsulatedPacket());
    auto header = packet->peekAtFront<FlexRayHeader>(B(5));
    auto trailer = packet->peekAtBack<FlexRayTrailer>(B(3));
    if (header->getFrameId() == 0 || header->getFrameId() > cycle->staticSlots ||
        header->getCycleCount() > cycle->cycleCountMax || header->getPayloadWords() != cycle->staticPayloadWords ||
        !header->getStartup() || !header->getSync() || (!header->getNonNull() && header->getPayloadPreamble()) ||
        header->getHeaderCrc() != computeFlexRayHeaderCrc(*header))
        return;
    auto bytes = packet->peekDataAsBytes()->getBytes();
    bytes.resize(bytes.size() - 3);
    if (trailer->getFrameCrc() != computeFlexRayFrameCrc(bytes, static_cast<FlexRayChannel>(channel)))
        return;

    auto& candidate = startupCandidates[channel];
    if (header->getCycleCount() % 2 == 0 && startupChannel == -1 && candidate.frameId == 0) {
        candidate = {header->getFrameId(), header->getCycleCount(), event.reference};
        if (state != INITIALIZE_SCHEDULE) {
            clearStartupTimers();
            setState(INITIALIZE_SCHEDULE);
        }
        // The selected frame can finish after its latest potential start.
        auto deadline = event.reference + ClockTime(cycle->macroPerCycle + cycle->staticSlot, SIMTIME_US);
        if (!startupTimer->isScheduled() || startupTimer->getArrivalClockTime() < deadline) {
            if (startupTimer->isScheduled())
                clock->cancelClockEvent(startupTimer);
            clock->scheduleClockEventAt(deadline, startupTimer);
        }
    }
    else if (startupChannel == channel && header->getFrameId() == candidate.frameId &&
            header->getCycleCount() == candidate.evenCycle + 1) {
        startupConfirmed = true;
        if (startupGrid)
            confirmStartupGrid();
    }
}

void FlexRayController::confirmStartupGrid()
{
    clearStartupTimers();
    startupSourceId = startupCandidates[startupChannel].frameId;
    EV_INFO << "Confirmed startup schedule from frame " << startupSourceId
            << " on channel " << "AB"[startupChannel] << endl;
    synchronize = true;
    running = true;
    startupCycles = 0;
    consecutiveStartupPairs = 0;
    setState(node->keySlotId != 0 ? INTEGRATION_COLDSTART_CHECK : INTEGRATION_CONSISTENCY_CHECK);
    cycleStart = timeAtMacrotick(cycle->macroPerCycle);
    cycleCount = (cycleCount + 1) % (cycle->cycleCountMax + 1);
    scheduleBoundary(CYCLE_START, 0);
}

void FlexRayController::abortStartup(const char *reason)
{
    EV_INFO << "Aborting startup in " << getStateName(state) << " in cycle " << cycleCount << ": " << reason << endl;
    emit(startupAbortedSignal, static_cast<long>(state));
    enterStartupListen();
}

bool FlexRayController::startupCycleEnd()
{
    if (!startupInProgress())
        return true;
    bool odd = cycleCount % 2 != 0;
    int observed = 0;
    bool reference = false;
    for (const auto& [id, channels] : startupIdentities) {
        if (odd ? (channels[0] & channels[1]) != 0 : channels[0] != 0) {
            observed++;
            reference |= id == startupSourceId;
        }
    }
    bool correctionValid = offsetTerm.status != FlexRayClockCorrection::EXCEEDS_BOUNDS &&
        (!odd || (offsetTerm.status == FlexRayClockCorrection::VALID && rateTerm.status == FlexRayClockCorrection::VALID));
    switch (state) {
        case COLDSTART_COLLISION_RESOLUTION:
            if (++startupCycles == 4)
                setState(COLDSTART_CONSISTENCY_CHECK);
            break;
        case COLDSTART_CONSISTENCY_CHECK:
            if (!odd && observed == 0 && coldstartAttempts > 0)
                setState(COLDSTART_GAP);
            else if (observed == 0 || !correctionValid)
                abortStartup(observed == 0 ? "no other startup frame observed" : "invalid clock correction");
            else if (odd)
                setState(NORMAL_ACTIVE);
            break;
        case COLDSTART_GAP:
            beginColdstartAttempt(false);
            break;
        case INTEGRATION_COLDSTART_CHECK:
            if (!correctionValid || (observed < 2 && !reference))
                abortStartup(!correctionValid ? "invalid clock correction" : "insufficient startup frames");
            else if (odd) {
                startupCycles = 0;
                setState(COLDSTART_JOIN);
            }
            break;
        case COLDSTART_JOIN:
            if (!correctionValid || observed == 0)
                abortStartup(!correctionValid ? "invalid clock correction" : "no other startup frame observed");
            else if (++startupCycles == 3)
                setState(NORMAL_ACTIVE);
            break;
        case INTEGRATION_CONSISTENCY_CHECK:
            if (!correctionValid || (observed < 2 && (startupCycles != 0 || !reference)))
                abortStartup(!correctionValid ? "invalid clock correction" : "insufficient startup frames");
            else if (odd) {
                startupCycles++;
                consecutiveStartupPairs = observed >= 2 ? consecutiveStartupPairs + 1 : 0;
                if (consecutiveStartupPairs == 2)
                    setState(NORMAL_ACTIVE);
            }
            break;
        default:
            break;
    }
    return running;
}

} // namespace inet::flexray
