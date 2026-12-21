// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONGATEWAY_H
#define __INET_MARINEOBSERVATIONGATEWAY_H

#include <array>
#include <deque>
#include <map>
#include <optional>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/maritime/MarineObservationHeader_m.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Queues validated UDP observations for paced forwarding during configured availability windows.
 * Derived gateways share the queue and choose an egress at service time. A record can expire
 * while all egresses are unavailable, so its deadline can wake the gateway before service resumes.
 */
class INET_API MarineObservationGateway : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    struct QueuedRecord {
        Ptr<const BytesChunk> data;
        Ptr<const MarineObservationHeader> header;
        simtime_t enqueuedAt;
        std::optional<simtime_t> deadline;

        /** Advance relative to the caller's handoff or delivery history for this source. */
        uint64_t getFreshnessGainNs(const std::map<uint32_t, uint64_t>& history) const;
    };

  private:
    std::deque<QueuedRecord> queue;
    int64_t queuedBytes = 0;
    int64_t queueCapacity = 0;
    int64_t queueByteCapacity = 0;

  protected:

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
    /** Override to admit a record if at least one configured transport can carry its full size. */
    virtual bool fitsAnyEgress(int bytes) const;
    /** Return the earliest eligible service time across transports, or no value if none can serve. */
    virtual std::optional<simtime_t> getNextServiceTime() const;
    /** Wake at the earlier of the next service opportunity and the earliest queued deadline. */
    void rescheduleService();
    /** Choose and submit a queued record when service is due. Derived gateways select the bearer. */
    virtual void submitHead();
    const std::deque<QueuedRecord>& getQueuedRecords() const { return queue; }
    int64_t getQueuedBytes() const { return queuedBytes; }
    bool tryEnqueueRecord(QueuedRecord record);
    size_t selectQueuedRecord() const;
    QueuedRecord takeQueuedRecord(size_t index);
    void chargeSubmission();
    void advanceOldestFirstInterval();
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
