// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONSOURCE_H
#define __INET_MARINEOBSERVATIONSOURCE_H

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/maritime/MarineObservationBatch.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/applications/maritime/MarineBearerSelection.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Generates a finite stream of timestamped UDP observations. A source identifier and sequence
 * distinguish records even when their payloads coincide.
 */
class INET_API MarineObservationSource : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    UdpSocket socket;
    cMessage *sendTimer = nullptr;
    Ptr<const BytesChunk> payload;
    L3Address destination;
    struct Bearer {
        int interfaceId = -1;
        L3Address destination;
    };
    IInterfaceTable *bearerInterfaces = nullptr;
    std::vector<marineobservation::AvailabilityInterval> opticalAvailability;
    Bearer acousticBearer, opticalBearer;
    marineobservation::BearerSelectionConfig selectionConfig;
    std::vector<marineobservation::BearerEstimate> bearerEstimates;
    std::optional<marineobservation::BearerId> previousBearer;
    simtime_t adaptiveRecordAge;
    uint64_t refused = 0;
    uint64_t acousticCopies = 0;
    int destinationPort = -1;
    uint32_t sourceId = 0;
    uint64_t nextSequence = 0;
    int64_t remaining = 0;
    simtime_t startTime;
    simtime_t sendInterval;
    struct Sample {
        simtime_t time;
        double value;
    };
    std::vector<Sample> samples;
    size_t sampleCursor = 0;
    uint64_t sampled = 0;
    uint64_t missed = 0;
    uint64_t suppressed = 0;
    uint64_t suppressedByCap = 0;
    bool traceWorkload = false;
    bool reportEverySample = false;
    bool hasReference = false;
    double threshold = 0;
    double minimumSample = 0;
    double maximumSample = 0;
    double lastGeneratedValue = 0;
    simtime_t lastGeneratedTime;
    simtime_t maxSilence;
    cMessage *batchTimer = nullptr;
    std::vector<MarineObservationBatch::Item> pendingBatch;
    size_t maxBatchItems = 0;
    size_t maxBatchBytes = 0;
    simtime_t maxBatchWait;
    uint64_t discardedBatchItems = 0;

    void loadSampleTrace(const std::string& path, size_t maxRows);
    void scheduleNextSample();
    void processSample();
    void appendBatchSample(uint64_t sampleSequence, const Sample& sample);
    void flushBatch();
    void discardBatch();
    void sendObservation(const Ptr<const BytesChunk>& observationPayload);
    void sendObservation(const Ptr<const BytesChunk>& observationPayload, simtime_t generatedAt);
    void sendObservation(const Ptr<const BytesChunk>& observationPayload, simtime_t generatedAt, simtime_t policyTime);
    void configureBearers(const L3Address& acousticSource);
    bool isEligible(const Bearer& bearer, int datagramBytes) const;
    const Bearer *chooseBearer(int datagramBytes, simtime_t policyTime) const;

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
    virtual ~MarineObservationSource();
    uint64_t getGeneratedCount() const { return nextSequence; }
};

} // namespace inet

#endif
