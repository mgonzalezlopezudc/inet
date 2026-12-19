// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <vector>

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
#include "inet/physicallayer/wireless/common/radio/packetlevel/BandListening.h"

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
    int pilotCount = 0;
    int localPilotIndex = -1;
    double pilotBaseFrequencyHz = 0;
    double pilotSpacingHz = 0;
    double pilotBandwidthHz = 0;
    std::vector<bool> detectedPilots;

    virtual void initialize() override
    {
        if (SimTime::getScaleExp() != -9)
            throw cRuntimeError("The acoustic tone round profile uses nanosecond ticks");
        radio = check_and_cast<IRadio *>(getModuleByPath(par("radioModule").stringValue()));
        if (const char *path = par("dataRadioModule").stringValue(); *path)
            dataRadio = check_and_cast<IRadio *>(getModuleByPath(path));
        if (const char *path = par("resultModule").stringValue(); *path)
            resultGate = getModuleByPath(path)->gate("toneIn");
        pilotCount = par("pilotCount");
        localPilotIndex = par("localPilotIndex");
        pilotBaseFrequencyHz = par("pilotBaseFrequency").doubleValueInUnit("Hz");
        pilotSpacingHz = par("pilotSpacing").doubleValueInUnit("Hz");
        pilotBandwidthHz = par("pilotBandwidth").doubleValueInUnit("Hz");
        if (pilotCount < 0 || pilotCount > 64 ||
            (pilotCount > 0 && (pilotCount < 2 || localPilotIndex < 0 || localPilotIndex >= pilotCount ||
             pilotBaseFrequencyHz <= 0 || pilotSpacingHz <= 0 || pilotBandwidthHz <= 0 || pilotBandwidthHz >= pilotSpacingHz)))
            throw cRuntimeError("Invalid acoustic tone pilot bank configuration");
        detectedPilots.assign(pilotCount, false);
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
        std::fill(detectedPilots.begin(), detectedPilots.end(), false);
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
        if (pilotCount > 0) {
            for (int k = 0; k < pilotCount; ++k) {
                if (k == localPilotIndex || detectedPilots[k])
                    continue;
                BandListening listening(radio, simTime(), simTime() + SimTime::fromRaw(1), position, position,
                    Hz(pilotBaseFrequencyHz + k * pilotSpacingHz), Hz(pilotBandwidthHz));
                const std::unique_ptr<const IListeningDecision> decision(radio->getMedium()->listenOnMedium(radio, &listening));
                if (decision->isListeningPossible()) {
                    detectedPilots[k] = true;
                    busy = true;
                }
            }
            return;
        }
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
                    const int contenders = pilotCount > 0 ?
                        static_cast<int>(std::count(detectedPilots.begin(), detectedPilots.end(), true)) : 0;
                    result->setContenderCount(contenders);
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
