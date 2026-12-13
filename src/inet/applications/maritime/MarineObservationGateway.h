// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONGATEWAY_H
#define __INET_MARINEOBSERVATIONGATEWAY_H

#include <array>
#include <deque>
#include <optional>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/common/packet/Packet.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

class INET_API MarineObservationGateway : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    struct QueuedRecord {
        Ptr<const Chunk> data;
        simtime_t enqueuedAt;
        std::optional<simtime_t> deadline;
    };

    enum Event {
        ACCEPTED, MALFORMED, OVERFLOW, EXPIRED_ON_ARRIVAL, EXPIRED_IN_QUEUE,
        DISCARDED_ON_STOP, DISCARDED_AFTER_STOP, SUBMITTED, LOCAL_DROP, NUM_EVENTS
    };

    static const char *const eventNames[NUM_EVENTS];
    std::array<simsignal_t, NUM_EVENTS> eventSignals = {};
    std::array<int64_t, NUM_EVENTS> counters = {};
    UdpSocket inputSocket;
    UdpSocket outputSocket;
    L3Address destination;
    int destinationPort = -1;
    cMessage *serviceTimer = nullptr;
    std::deque<QueuedRecord> queue;
    int64_t queuedBytes = 0;
    int64_t queueCapacity = 0;
    int64_t queueByteCapacity = 0;
    int maxPayloadBytes = 0;
    int egressIpv4Mtu = 0;
    int64_t udpOldestFirstInterval = 0;
    int64_t submissionsUntilOldestFirst = 0;
    int64_t admissionRefused = 0;
    simtime_t serviceInterval;
    simtime_t maxRecordAge;
    std::optional<simtime_t> nextEligible = SIMTIME_ZERO;
    std::vector<marineobservation::AvailabilityInterval> availability;
    bool accepting = false;
    bool waitingForInputClose = false;
    bool waitingForOutputClose = false;
    int64_t submissionsAttempted = 0;
    int64_t socketErrors = 0;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void finish() override;

    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    virtual void socketClosed(UdpSocket *socket) override;

    void recordEvent(Event event, int64_t count = 1);
    void expireDueRecords();
    void stopAdmission();
    bool fitsUdpEgress(int bytes) const;
    virtual bool fitsAnyEgress(int bytes) const;
    virtual std::optional<simtime_t> getNextServiceTime() const;
    void rescheduleService();
    virtual void submitHead();
    size_t selectQueuedRecord() const;
    QueuedRecord takeQueuedRecord(size_t index);
    void chargeSubmission();
    void submitUdpRecord(QueuedRecord record);
    QueuedRecord takeHeadForSubmission();
    void emitQueueLength();
    void emitQueueWait(const QueuedRecord& record);
    virtual bool canFinishStop() const;
    virtual int64_t getAdditionalAccountedRecords() const { return 0; }

  public:
    virtual ~MarineObservationGateway();
};

} // namespace inet

#endif
