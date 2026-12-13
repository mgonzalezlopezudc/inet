// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONSINK_H
#define __INET_MARINEOBSERVATIONSINK_H

#include <map>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/maritime/MarineObservationBatch.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Counts unique observations and duplicate arrivals by source and sequence. Measure end-to-end
 * delivery here, independently of gateway handoffs.
 */
class INET_API MarineObservationSink : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    UdpSocket socket;
    using Identity = std::pair<uint32_t, uint64_t>;
    std::map<Identity, Ptr<const BytesChunk>> firstRecords;
    int64_t unique = 0;
    int maxPayloadBytes = 0;
    int64_t uniquePayloadBytes = 0;
    int64_t received = 0;
    int64_t duplicates = 0;
    int64_t conflicts = 0;
    int64_t malformed = 0;
    bool accepting = false;
    bool numericPayload = false;
    size_t maxBatchItems = 0;
    size_t maxOuterRecords = 0;
    size_t maxBatchItemHistory = 0;
    simtime_t maxItemAge;
    std::map<Identity, simtime_t> batchExpiry;
    struct RetainedItem {
        MarineObservationBatch::Item item;
        simtime_t expiry;
    };
    std::map<Identity, RetainedItem> batchItems;
    uint64_t uniqueBatchItems = 0;
    uint64_t duplicateBatchItems = 0;
    uint64_t rejectedBatches = 0;

    void expireBatchHistory(simtime_t now);
    bool acceptBatch(const MarineObservationHeader& header, const Ptr<const BytesChunk>& bytes, simtime_t creationTime,
                     std::vector<MarineObservationBatch::Item>& acceptedItems);
    void emitBatchItem(uint32_t sourceId, const MarineObservationBatch::Item& item);
    void acceptObservation(Packet *packet);

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    virtual void socketClosed(UdpSocket *socket) override;
    virtual void finish() override;

  public:
    int64_t getReceivedCount() const { return received; }
};

} // namespace inet

#endif
