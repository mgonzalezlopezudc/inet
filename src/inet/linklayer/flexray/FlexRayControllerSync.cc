//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

namespace inet::flexray {

const char *FlexRayController::getStateName(State state)
{
    switch (state) {
        case READY: return "READY";
        case NORMAL_ACTIVE: return "NORMAL_ACTIVE";
        case NORMAL_PASSIVE: return "NORMAL_PASSIVE";
        case HALT: return "HALT";
        case CONFIG: return "CONFIG";
        case WAKEUP_LISTEN: return "WAKEUP_LISTEN";
        case WAKEUP_SEND: return "WAKEUP_SEND";
        case WAKEUP_DETECT: return "WAKEUP_DETECT";
        case COLDSTART_LISTEN: return "COLDSTART_LISTEN";
        case COLDSTART_COLLISION_RESOLUTION: return "COLDSTART_COLLISION_RESOLUTION";
        case COLDSTART_CONSISTENCY_CHECK: return "COLDSTART_CONSISTENCY_CHECK";
        case COLDSTART_GAP: return "COLDSTART_GAP";
        case INTEGRATION_LISTEN: return "INTEGRATION_LISTEN";
        case INITIALIZE_SCHEDULE: return "INITIALIZE_SCHEDULE";
        case INTEGRATION_COLDSTART_CHECK: return "INTEGRATION_COLDSTART_CHECK";
        case COLDSTART_JOIN: return "COLDSTART_JOIN";
        case INTEGRATION_CONSISTENCY_CHECK: return "INTEGRATION_CONSISTENCY_CHECK";
    }
    return "UNKNOWN";
}

void FlexRayController::setState(State next)
{
    if (state != next) {
        EV_INFO << "Controller state " << getStateName(state) << " -> " << getStateName(next) << endl;
        state = next;
        if (state == READY)
            coldstartInhibited = true;
        emit(stateSignal, static_cast<long>(state));
    }
}

void FlexRayController::beginCycleMeasurements()
{
    if (synchronize) {
        bool includeLocal = node->keySlotId != 0 && (sendingStartupFrames() || state == NORMAL_ACTIVE);
        correction.beginCycle(cycle->syncFrameIdCountMax, node->keySlotId, cycleCount, includeLocal, node->channels);
        if (cycleCount % 2 == 0)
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
            EV_DEBUG << "Sync frame " << header->getFrameId() << " in cycle " << cycleCount
                     << " on channel " << "AB"[channel] << " arrived with deviation " << deviation << " microticks" << endl;
            FlexRaySyncMeasurement measurement(header->getFrameId(), channel, cycleCount);
            emit(syncMeasuredSignal, static_cast<long>(deviation), &measurement);
            if (header->getStartup()) {
                if (std::abs(deviation) <= node->acceptedStartupRange)
                    startupIdentities[header->getFrameId()][cycleCount % 2] |= 1U << channel;
                auto identity = startupIdentities.find(header->getFrameId());
                bool eligible = identity != startupIdentities.end() && (identity->second[cycleCount % 2] & (1U << channel));
                emit(startupIdentityEligibleSignal, static_cast<long>(eligible), &measurement);
            }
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
    EV_DETAIL << "Cycle " << cycleCount << " offset correction " << offsetTerm.value
              << " microticks (valid=" << (offsetTerm.status == FlexRayClockCorrection::VALID)
              << ", out of bounds=" << (offsetTerm.status == FlexRayClockCorrection::EXCEEDS_BOUNDS) << ")" << endl;
    emit(offsetCorrectionSignal, static_cast<long>(offsetTerm.value));
    emit(offsetStatusSignal, static_cast<long>(offsetTerm.status));
    if (cycleCount % 2 != 0) {
        rateTerm = correction.getRate(appliedRate, node->driftDamping, node->rateCorrectionOut);
        EV_DETAIL << "Cycle " << cycleCount << " rate correction " << rateTerm.value
                  << " microticks (valid=" << (rateTerm.status == FlexRayClockCorrection::VALID)
                  << ", out of bounds=" << (rateTerm.status == FlexRayClockCorrection::EXCEEDS_BOUNDS) << ")" << endl;
        emit(rateCorrectionSignal, static_cast<long>(rateTerm.value));
        emit(rateStatusSignal, static_cast<long>(rateTerm.status));
    }
}

int FlexRayController::countStartupPairs() const
{
    int pairs = 0;
    for (const auto& [id, channels] : startupIdentities) {
        if (id != node->keySlotId && (channels[0] & channels[1]) != 0)
            pairs++;
    }
    return pairs;
}

void FlexRayController::advanceCycle()
{
    auto nextStart = timeAtMacrotick(cycle->macroPerCycle);
    bool wasStarting = startupInProgress();
    if (wasStarting && !startupCycleEnd())
        return;
    if (synchronize && !wasStarting) {
        bool odd = cycleCount % 2 != 0;
        auto result = offsetTerm.status;
        if (odd && (rateTerm.status == FlexRayClockCorrection::EXCEEDS_BOUNDS ||
                (result == FlexRayClockCorrection::VALID && rateTerm.status == FlexRayClockCorrection::MISSING_TERM)))
            result = rateTerm.status;
        if (odd)
            appliedRate = rateTerm.value;
        if (state == NORMAL_ACTIVE) {
            if (result == FlexRayClockCorrection::EXCEEDS_BOUNDS) {
                EV_WARN << "Clock correction lost in cycle " << cycleCount
                        << ", correction out of bounds=1, consecutive double cycles with missing terms="
                        << missingDoubleCycles << endl;
                if (node->allowHaltDueToClock) {
                    setState(HALT);
                    running = false;
                    return;
                }
                passiveRecoveryPairs = 0;
                setState(NORMAL_PASSIVE);
            }
            else if (odd && result == FlexRayClockCorrection::VALID) {
                missingDoubleCycles = 0;
            }
            else if (odd && result == FlexRayClockCorrection::MISSING_TERM) {
                missingDoubleCycles++;
                if (missingDoubleCycles >= cycle->maxWithoutClockCorrectionPassive)
                    EV_WARN << "Clock correction lost in cycle " << cycleCount
                            << ", correction out of bounds=0, consecutive double cycles with missing terms="
                            << missingDoubleCycles << endl;
                bool fatal = missingDoubleCycles >= cycle->maxWithoutClockCorrectionFatal;
                if (fatal && node->allowHaltDueToClock) {
                    setState(HALT);
                    running = false;
                    return;
                }
                if (fatal || missingDoubleCycles >= cycle->maxWithoutClockCorrectionPassive) {
                    passiveRecoveryPairs = 0;
                    setState(NORMAL_PASSIVE);
                }
            }
        }
        else if (state == NORMAL_PASSIVE) {
            if (result == FlexRayClockCorrection::EXCEEDS_BOUNDS) {
                if (node->allowHaltDueToClock) {
                    setState(HALT);
                    running = false;
                    return;
                }
                passiveRecoveryPairs = 0;
            }
            else if (odd && result == FlexRayClockCorrection::MISSING_TERM) {
                passiveRecoveryPairs = 0;
                if (missingDoubleCycles < cycle->maxWithoutClockCorrectionFatal - 1) {
                    missingDoubleCycles++;
                }
                else if (node->allowHaltDueToClock) {
                    setState(HALT);
                    running = false;
                    return;
                }
                else {
                    missingDoubleCycles = std::max(0, cycle->maxWithoutClockCorrectionFatal - 1);
                }
            }
            else if (odd && result == FlexRayClockCorrection::VALID) {
                missingDoubleCycles = 0;
                if (node->allowPassiveToActive > 0) {
                    if (passiveRecoveryPairs < node->allowPassiveToActive - 1) {
                        passiveRecoveryPairs++;
                    }
                    else {
                        int required = node->keySlotId != 0 ? 1 : 2;
                        if (countStartupPairs() >= required)
                            setState(NORMAL_ACTIVE);
                    }
                }
            }
        }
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
