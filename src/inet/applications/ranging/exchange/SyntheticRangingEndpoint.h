//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SYNTHETICRANGINGENDPOINT_H
#define __INET_SYNTHETICRANGINGENDPOINT_H

#include <cstdint>
#include <string>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/clock/contract/IClock.h"

namespace inet {

class ClockEvent;
class Packet;

/**
 * @ingroup maritime_underwater
 *
 * Uses simulated round-trip timing between static endpoints to supply range observations to the
 * estimator.
 */
class INET_API SyntheticRangingEndpoint : public ApplicationBase, public cListener
{
  private:
    enum class Kind : uint8_t { REQUEST = 1, REPLY = 2 };
    struct Frame {
        Kind kind;
        uint16_t requester;
        uint16_t responder;
        uint64_t sequence;
        uint64_t turnaroundNs;
    };
    struct Anchor {
        uint16_t responderId;
        std::string referenceId;
        double clockRate;
        simtime_t lastAttempt = -1;
        simtime_t lastSuccessfulResponse = -1;
        simtime_t retryAfter;
        double informationGain = 0;
    };
    enum AnchorSelectionReason { ROUND_ROBIN = 0, REVISIT = 1, INFORMATION_GAIN = 2 };

    static const simsignal_t observationGroupSignal;
    bool initiator = false;
    uint16_t requesterId = 0;
    uint16_t responderId = 0;
    std::string frameId;
    std::string referenceId;
    double initiatorClockRate = 1;
    double responderClockRate = 1;
    double soundSpeed = 0;
    simtime_t responseTimeout;
    clocktime_t turnaround;
    IClock *clock = nullptr;
    cModule *radioModule = nullptr;
    cMessage *deadlineTimer = nullptr;
    ClockEvent *replyTimer = nullptr;
    cMessage *acquisitionTimer = nullptr;
    cMessage *uncertaintyExpiryTimer = nullptr;
    std::vector<Anchor> anchors;
    size_t anchorIndex = 0;
    simtime_t acquisitionStartTime;
    simtime_t interAnchorInterval;
    simtime_t relaxedAnchorInterval;
    simtime_t uncertaintyMaxAge;
    simtime_t lastAcquisitionCompletion;
    double uncertaintyLowThreshold = 0;
    double uncertaintyHighThreshold = 0;
    bool fastAcquisition = true;
    bool waitingForNextAnchor = false;
    bool recordRequests = false;
    bool informationSelection = false;
    bool selectionEstimateValid = false;
    simtime_t selectionEstimateTime;
    simtime_t anchorScoreMaxAge;
    simtime_t anchorRevisitInterval;
    simtime_t anchorFailureBackoff;
    AnchorSelectionReason anchorSelectionReason = ROUND_ROBIN;
    bool sequential = false;
    bool timestampAtMidpoint = false;
    bool calibrateResponderRate = false;
    bool allowRequestedTurnaround = false;
    bool calibrationSecond = false;
    uint64_t calibrationShortNs = 0;
    uint64_t calibrationLongNs = 0;
    double calibrationFirstTurnaround = 0;
    double calibrationFirstRoundTrip = 0;
    long calibrationSuccesses = 0;
    bool startedOnce = false;
    long acquisitionFailures = 0;
    int estimatorModuleId = -1;

    uint64_t nextSequence = 0;
    uint64_t pendingSequence = 0;
    uint64_t replySequence = 0;
    uint64_t encodedTurnaroundNs = 0;
    uint64_t clockGeneration = 0;
    uint64_t captureGeneration = 0;
    bool pending = false;
    bool requestEnded = false;
    bool replyPending = false;
    bool awaitingTransmission = false;
    Kind outgoingKind = Kind::REQUEST;
    int activeTransmission = -1;
    int receptionId = -1;
    simtime_t submissionTime;
    simtime_t requestStartTime;
    simtime_t deadline;
    simtime_t requestEndTime;
    simtime_t receptionStartTime;
    simtime_t completedReceptionStartTime;
    simtime_t completedReceptionEndTime;
    clocktime_t requestEndClock;
    clocktime_t requestReceptionEndClock;
    clocktime_t receptionStartClock;
    clocktime_t completedReceptionStartClock;
    clocktime_t completedReceptionEndClock;
    uint64_t receptionGeneration = 0;
    uint64_t completedReceptionGeneration = 0;
    long completedPacketId = -1;

    static std::vector<uint8_t> encodeFrame(const Frame& frame);
    static bool decodeFrame(const Packet& packet, Frame& frame);
    bool canTransmit() const;
    void submitFrame(const Frame& frame);
    void receivePacket(Packet *packet);
    void clearExchange();
    void publishObservation(bool valid, double valueM = 0);
    void invalidateRequest();
    void startRequest();
    void advanceAcquisition();
    void setFastAcquisition(bool fast);
    bool selectAnchor();

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual void initialize(int stage) override;
    virtual void finish() override;
    virtual void preDelete(cComponent *root) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, const SimTime& value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;

  public:
    virtual ~SyntheticRangingEndpoint();
    bool isSequentialAcquisition() const { return sequential; }
    const std::string& getFrameId() const { return frameId; }
    std::vector<std::string> getAnchorIds() const;
};

} // namespace inet

#endif
