// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSMAC_H
#define __INET_JANUSMAC_H

#include <optional>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals_m.h"
#include "inet/linklayer/janus/JanusBackgroundEstimator.h"
#include "inet/linklayer/janus/JanusHeader_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/queueing/common/PassivePacketSourceRef.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet::janus {

/**
 * @ingroup maritime_janus
 *
 * Controls half-duplex JANUS access. Channel power measurements and the background estimate drive
 * deferral, while decoded timing fields describe reservations and repeats.
 */
class INET_API JanusMac : public SimpleModule, public queueing::IActivePacketSink, public cListener
{
  public:
    enum SingleRepeatOutcome { REPEAT_SENT, REPEAT_EMERGENCY, REPEAT_UNAVAILABLE, REPEAT_BUSY, REPEAT_MISSING };

  protected:
    enum Phase { IDLE, ACQUIRING, INITIAL_OBSERVATION, WAITING_FOR_IDLE, CONTENTION, REPEAT_OBSERVATION, TRANSMITTING };
    struct OccupiedInterval {
        simtime_t begin;
        simtime_t end;
    };
    struct SingleRepeat {
        uint64_t id;
        uint64_t observation;
        int classUserId;
        int applicationType;
        simtime_t dispatchTime;
        std::optional<simtime_t> departure;
    };

    queueing::PassivePacketSourceRef provider;
    physicallayer::IRadio *radio = nullptr;
    cMessage *observationTimer = nullptr;
    cMessage *repeatTimer = nullptr;
    Packet *pendingPacket = nullptr;
    Phase phase = IDLE;
    int observedWindows = 0;
    int contentionCount = 1;
    bool slotBusy = false;
    std::optional<simtime_t> lastBusyEnd;
    std::vector<OccupiedInterval> occupiedIntervals;
    simtime_t windowDuration;
    simtime_t baselineDuration;
    double busyThreshold = 0;
    bool adaptiveBackground = false;
    bool singleRepeatService = false;
    uint64_t lastAnnouncementId = 0;
    std::optional<SingleRepeat> singleRepeat;
    bool finalRepeatWindowBusy = false;
    JanusBackgroundEstimator backgroundEstimator;

    static simsignal_t channelPowerSignal;
    static simsignal_t energyBusySignal;
    static simsignal_t accessBusySignal;
    static simsignal_t backgroundEstimateSignal;
    static simsignal_t singleRepeatOutcomeSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;

    void acquirePacket();
    void startOrdinaryAccess();
    void completeObservation();
    void handleRepeatTimer();
    bool handleEligibleEmergency();
    void finishRepeat(SingleRepeatOutcome outcome);
    Ptr<const JanusHeader> validateScheduleRequest(const Packet& packet) const;
    bool isMatchingFollowUp(const Packet& packet) const;
    void enterContention();
    void transmitPendingPacket();
    void handleReceivedPacket(Packet *packet);
    void discardPacket(Packet *packet, PacketDropReason reason);
    bool overlapsOccupancy(simtime_t begin, simtime_t end) const;
    bool canTransmit() const;
    void removeExpiredOccupancy();
    void recordOccupancy(const Packet& packet, const JanusHeader& header);

  public:
    virtual ~JanusMac();
    virtual queueing::IPassivePacketSource *getProvider(const cGate *gate) override;
    virtual void handleCanPullPacketChanged(const cGate *gate) override;
    virtual void handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful) override;
};

} // namespace inet::janus

#endif
