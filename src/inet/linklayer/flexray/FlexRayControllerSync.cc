//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

namespace inet::flexray {

void FlexRayController::setState(State next)
{
    if (state != next) {
        state = next;
        if (state == READY)
            coldstartInhibited = true;
        emit(stateSignal, static_cast<long>(state));
    }
}

void FlexRayController::beginCycleMeasurements()
{
    if (synchronize && cycleCount % 2 == 0) {
        int localSyncId = sendingStartupFrames() || state == NORMAL_ACTIVE || state == NORMAL_PASSIVE ? node->keySlotId : 0;
        correction.beginPair(cycle->syncFrameIdCountMax, localSyncId);
        startupIdentities.clear();
    }
}

void FlexRayController::measureStaticSlot()
{
    if (!synchronize)
        return;
    auto actionPoint = timeAtMacrotick((staticSlot - 1) * cycle->staticSlot + cycle->actionPoint);
    for (int channel = 0; channel < 2; channel++) {
        auto& reception = slots[channel];
        if (reception.incoming == nullptr || slots[1 - channel].contentError)
            continue;
        const auto& header = reception.incoming->peekAtFront<FlexRayHeader>(B(5));
        if (!header->getSync())
            continue;
        // PS10 §3.2.6 and Figure 8-14. Decode and delay corrections are in microticks.
        int deviation = (reception.reference - actionPoint).raw() / ClockTime(25, SIMTIME_NS).raw() -
            node->decodingCorrection - node->delayCompensation[channel];
        if (correction.measure(header->getFrameId(), channel, cycleCount, deviation)) {
            emit(syncMeasuredSignal, static_cast<long>(deviation));
            if (header->getStartup() && std::abs(deviation) <= node->acceptedStartupRange)
                startupIdentities[header->getFrameId()][cycleCount % 2] |= 1U << channel;
        }
        else
            emit(syncOverflowSignal, static_cast<long>(header->getFrameId()));
    }
}

void FlexRayController::calculateClockCorrection()
{
    if (!synchronize)
        return;
    offsetTerm = correction.getOffset(cycleCount, node->offsetCorrectionOut);
    emit(offsetCorrectionSignal, static_cast<long>(offsetTerm.value));
    emit(offsetStatusSignal, static_cast<long>(offsetTerm.status));
    if (cycleCount % 2 != 0) {
        rateTerm = correction.getRate(appliedRate, node->driftDamping, node->rateCorrectionOut);
        emit(rateCorrectionSignal, static_cast<long>(rateTerm.value));
        emit(rateStatusSignal, static_cast<long>(rateTerm.status));
    }
}

void FlexRayController::advanceCycle()
{
    auto nextStart = timeAtMacrotick(cycle->macroPerCycle);
    bool wasStarting = startupInProgress();
    if (wasStarting && !startupCycleEnd())
        return;
    if (synchronize && !wasStarting) {
        bool odd = cycleCount % 2 != 0;
        bool outOfBounds = offsetTerm.status == FlexRayClockCorrection::EXCEEDS_BOUNDS ||
            (odd && rateTerm.status == FlexRayClockCorrection::EXCEEDS_BOUNDS);
        if (odd) {
            bool missing = offsetTerm.status == FlexRayClockCorrection::MISSING_TERM ||
                rateTerm.status == FlexRayClockCorrection::MISSING_TERM;
            missingDoubleCycles = missing ? missingDoubleCycles + 1 : 0;
            appliedRate = rateTerm.value;
        }
        bool fatal = outOfBounds || missingDoubleCycles >= cycle->maxWithoutClockCorrectionFatal;
        if (fatal && node->allowHaltDueToClock) {
            setState(HALT);
            running = false;
            return;
        }
        if (fatal || missingDoubleCycles >= cycle->maxWithoutClockCorrectionPassive)
            setState(NORMAL_PASSIVE);
    }
    else if (synchronize && cycleCount % 2 != 0)
        appliedRate = rateTerm.value;
    offsetTerm = {};
    cycleStart = nextStart;
    cycleCount = (cycleCount + 1) % (cycle->cycleCountMax + 1);
    scheduleBoundary(CYCLE_START, 0);
}

int FlexRayController::getMacrotick() const
{
    auto now = clock->getClockTime();
    int lo = 0;
    int hi = cycle->macroPerCycle - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (timeAtMacrotick(mid) <= now)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

} // namespace inet::flexray
