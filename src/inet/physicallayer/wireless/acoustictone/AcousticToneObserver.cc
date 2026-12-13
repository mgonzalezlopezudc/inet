// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/acoustictone/AcousticToneRound_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IAntenna.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IListening.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IListeningDecision.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReceiver.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Observes the dedicated tone band to supply a binary contention result to the access policy.
 */
class AcousticToneObserver : public cSimpleModule
{
    IRadio *radio = nullptr;
    const IRadio *dataRadio = nullptr;
    cGate *resultGate = nullptr;
    cMessage *sampleTimer = nullptr;
    simtime_t startedAt;
    int sample = 0;
    bool busy = false;
    bool incomplete = false;

    virtual void initialize() override
    {
        if (SimTime::getScaleExp() != -9)
            throw cRuntimeError("The acoustic tone round profile uses nanosecond ticks");
        radio = check_and_cast<IRadio *>(getModuleByPath(par("radioModule").stringValue()));
        if (const char *path = par("dataRadioModule").stringValue(); *path)
            dataRadio = check_and_cast<IRadio *>(getModuleByPath(path));
        if (const char *path = par("resultModule").stringValue(); *path)
            resultGate = getModuleByPath(path)->gate("toneIn");
        sampleTimer = new cMessage("acoustic tone sample");
        sampleTimer->setSchedulingPriority(1);
    }

    void startRound(const AcousticToneRoundRequest& request)
    {
        if (sampleTimer->isScheduled())
            throw cRuntimeError("Acoustic tone round already active");
        if (SimTime(105, SIMTIME_MS) > SimTime::getMaxTime() - simTime())
            throw cRuntimeError("Acoustic tone round exceeds simulation time range");
        startedAt = simTime();
        sample = 5;
        busy = incomplete = false;
        if (request.getTransmitTone()) {
            if (radio->getRadioMode() != IRadio::RADIO_MODE_TRANSCEIVER ||
                radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING ||
                (dataRadio && dataRadio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING))
                incomplete = true;
            else {
                auto pulse = new Packet("acoustic tone");
                pulse->addTag<PacketProtocolTag>()->setProtocol(&Protocol::unknown);
                send(pulse, "radioOut");
            }
        }
        scheduleAt(startedAt + SimTime(sample, SIMTIME_MS), sampleTimer);
    }

    void observe()
    {
        const auto mode = radio->getRadioMode();
        if ((mode != IRadio::RADIO_MODE_RECEIVER && mode != IRadio::RADIO_MODE_TRANSCEIVER) ||
            radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING ||
            (dataRadio && dataRadio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING)) {
            incomplete = true;
            return;
        }
        const auto position = radio->getAntenna()->getMobility()->getCurrentPosition();
        const std::unique_ptr<const IListening> listening(radio->getReceiver()->createListening(
            radio, simTime(), simTime() + SimTime::fromRaw(1), position, position));
        const std::unique_ptr<const IListeningDecision> decision(radio->getMedium()->listenOnMedium(radio, listening.get()));
        busy |= decision->isListeningPossible();
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message == sampleTimer) {
            if (sample == 105) {
                if (resultGate || gate("roundOut")->isPathOK()) {
                    auto result = new AcousticToneRoundResult("acoustic tone result");
                    result->setStartTime(startedAt);
                    result->setOutcome(busy ? ACOUSTIC_TONE_BUSY : incomplete ? ACOUSTIC_TONE_INCOMPLETE : ACOUSTIC_TONE_QUIET);
                    if (resultGate)
                        sendDirect(result, resultGate);
                    else
                        send(result, "roundOut");
                }
            }
            else {
                observe();
                scheduleAt(startedAt + SimTime(++sample, SIMTIME_MS), sampleTimer);
            }
        }
        else {
            const std::unique_ptr<cMessage> owner(message);
            if (message->arrivedOn("roundIn"))
                startRound(*check_and_cast<AcousticToneRoundRequest *>(message));
        }
    }

  public:
    virtual ~AcousticToneObserver() { cancelAndDelete(sampleTimer); }
};

Define_Module(AcousticToneObserver);

} // namespace inet::physicallayer
