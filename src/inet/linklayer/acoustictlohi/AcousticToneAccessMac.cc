// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include "inet/linklayer/acoustic/AcousticSlottedAlohaMac.h"
#include "inet/physicallayer/wireless/acoustictone/AcousticToneRound_m.h"

namespace inet {

using namespace physicallayer;

/**
 * @ingroup maritime_acoustic
 *
 * Uses a synchronized tone contention phase and bounded random backoff before the data slot.
 */
class AcousticToneAccessMac : public AcousticSlottedAlohaMac
{
  protected:
    cGate *toneRequestGate = nullptr;
    simtime_t roundStart = -1;
    static const simsignal_t toneOutcomeSignal;
    static const simsignal_t detectedContendersSignal;
    static const simsignal_t backoffSlotsSignal;

    virtual void initialize(int stage) override
    {
        AcousticSlottedAlohaMac::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            if (guard < SimTime(205, SIMTIME_MS))
                throw cRuntimeError("Tone access needs a guard of at least 205 ms");
            toneRequestGate = getModuleByPath(par("tonePortModule").stringValue())->gate("roundIn");
        }
    }

    virtual void scheduleAccess() override
    {
        if (roundStart < SIMTIME_ZERO)
            AcousticSlottedAlohaMac::scheduleAccess();
    }

    virtual void handleSelfMessage(cMessage *message) override
    {
        if (message != accessTimer) {
            AcousticSlottedAlohaMac::handleSelfMessage(message);
            return;
        }
        lastSlot = scheduledSlot;
        scheduledSlot = -1;
        if (stopping || !currentTxFrame)
            return;
        auto request = new AcousticToneRoundRequest("tone contention");
        request->setTransmitTone(true);
        roundStart = simTime();
        sendDirect(request, toneRequestGate);
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (!message->arrivedOn("toneIn")) {
            AcousticSlottedAlohaMac::handleMessageWhenUp(message);
            return;
        }
        const std::unique_ptr<AcousticToneRoundResult> result(check_and_cast<AcousticToneRoundResult *>(message));
        if (roundStart < SIMTIME_ZERO || result->getStartTime() != roundStart)
            return;
        if (simTime() - roundStart != SimTime(105, SIMTIME_MS))
            throw cRuntimeError("Tone result arrived outside the contention phase boundary");
        roundStart = -1;
        if (stopping || !currentTxFrame)
            return;
        const auto outcome = result->getOutcome();
        const int contenders = result->getContenderCount();
        emit(toneOutcomeSignal, static_cast<intval_t>(outcome));
        emit(detectedContendersSignal, static_cast<intval_t>(contenders));
        if (outcome == ACOUSTIC_TONE_QUIET && radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER &&
            radio->getReceptionState() != IRadio::RECEPTION_STATE_RECEIVING) {
            transmitting = true;
            startTransmitting();
        }
        else {
            const int window = contenders > 0 ? std::clamp(2 * (contenders + 1), 2, 32) : 4;
            const auto backoff = intuniform(1, window);
            emit(backoffSlotsSignal, static_cast<intval_t>(backoff));
            lastSlot += backoff;
            scheduleAccess();
        }
    }

    virtual void handleMessageWhenDown(cMessage *message) override
    {
        if (message->arrivedOn("toneIn"))
            delete message;
        else
            AcousticSlottedAlohaMac::handleMessageWhenDown(message);
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override
    {
        roundStart = -1;
        AcousticSlottedAlohaMac::handleStopOperation(operation);
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        roundStart = -1;
        AcousticSlottedAlohaMac::handleCrashOperation(operation);
    }
};

Define_Module(AcousticToneAccessMac);

const simsignal_t AcousticToneAccessMac::toneOutcomeSignal = registerSignal("toneOutcome");
const simsignal_t AcousticToneAccessMac::detectedContendersSignal = registerSignal("detectedContenders");
const simsignal_t AcousticToneAccessMac::backoffSlotsSignal = registerSignal("backoffSlots");

} // namespace inet
