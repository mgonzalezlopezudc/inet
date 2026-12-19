// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEMULTIBEARERGATEWAY_H
#define __INET_MARINEMULTIBEARERGATEWAY_H

#include <map>

#include "inet/applications/maritime/MarineObservationGateway.h"
#include "inet/applications/maritime/MarineBearerSelection.h"
#include "inet/applications/maritimevde/MarineBearerEvent.h"
#include "inet/linklayer/vdes/ter/VdeSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Shares one paced observation queue between UDP and acknowledged terrestrial VDE. A VDE request
 * can remain outstanding after handoff, so its completion is tracked separately.
 */
class INET_API MarineMultiBearerGateway : public MarineObservationGateway, public vdes::ter::VdeSocket::Callback, public cListener
{
  private:
    struct Attempt {
        marineobservation::BearerId bearer;
        simtime_t start;
        simtime_t timeout;
        simtime_t deadline;
        Ptr<const BytesChunk> wire;
    };
    std::map<std::pair<uint32_t, uint64_t>, Attempt> attempts;
    cMessage *feedbackTimer = nullptr;
    std::vector<cModule *> feedbackSinks;
    int64_t timelyReceipts = 0;
    int64_t confirmationTimeouts = 0;
    int64_t ambiguousHandoffs = 0;
    int64_t ignoredReceipts = 0;
    int feedbackPort = 0;
    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    void trackHandoff(const QueuedRecord& record, marineobservation::BearerId bearer);
    void updateEstimate(Attempt& attempt, bool success);
    void expireFeedback();
    void resetFeedback();
    void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;

    // One socket and bounded duplicate history per gateway offering SAT.
    // The gateway remains the sole owner of its paced observation queue.
    class SatelliteService : public vdes::ter::VdeSocket::Callback
    {
        MarineMultiBearerGateway& owner;
        enum class SatBinding { CLOSED, BINDING, BOUND, CLOSING };
        using Identity = std::pair<uint32_t, uint64_t>;
        std::unique_ptr<vdes::ter::VdeSocket> satSocket;
        SatBinding satBinding = SatBinding::CLOSED;
        bool satRestartBlocked = false;
        std::optional<uint64_t> satOutstanding;
        std::optional<Identity> satOutstandingTrace;
        std::vector<marineobservation::AvailabilityInterval> satAvailability;
        std::map<Identity, simtime_t> satHistory;
        uint32_t destinationId = 0;
        size_t satHistoryCapacity = 0;
        int satRecordLimit = 0;
        int64_t satSubmitted = 0;
        int64_t satSuccess = 0;
        int64_t satFailure = 0;
        int64_t satAborted = 0;
        int64_t satDuplicate = 0;
        int64_t satStaleIndication = 0;
        std::map<vdes::ter::VdeServiceResult, int64_t> satResults;

        static Identity readIdentity(const QueuedRecord& record);
        virtual void socketBound(vdes::ter::VdeServiceResult result) override;
        virtual void socketClosed() override;
        virtual void sendCompleted(uint64_t request, vdes::ter::VdeServiceResult result) override;
        virtual void shortDataReceived(const vdes::ter::VdeTerShortData&) override {}

      public:
        explicit SatelliteService(MarineMultiBearerGateway& owner) : owner(owner) {}
        void initialize();
        void checkStart() const;
        void bind();
        void closeWhenBound();
        void crash();
        void processMessage(cMessage *message, bool up);
        void finish();
        bool isClosed() const { return satBinding == SatBinding::CLOSED; }
        bool fits(int bytes) const { return bytes <= satRecordLimit; }
        int64_t getAccountedRecords() const { return satSuccess + satFailure + satOutstanding.has_value(); }
        bool isDuplicate(const QueuedRecord& record) const;
        std::optional<simtime_t> getNextTime(const QueuedRecord& record) const;
        void discardDuplicate(size_t index);
        void submit(const QueuedRecord& record, uint8_t readyMask);
    };

    std::unique_ptr<SatelliteService> satellite;
    struct PendingTrace { uint32_t sourceId; uint64_t sequence; };
    enum class TerState { CLOSED, BINDING, BOUND, CLOSING };
    std::unique_ptr<vdes::ter::VdeSocket> terSocket;
    TerState terState = TerState::CLOSED;
    uint32_t shoreStationId = 0;
    bool preferVde = true;
    bool restartBlocked = false;
    std::vector<marineobservation::AvailabilityInterval> vdeAvailability;
    std::optional<uint64_t> outstanding;
    std::optional<PendingTrace> outstandingTrace;
    int64_t vdeSubmitted = 0;
    int64_t vdeCompletedSuccess = 0;
    int64_t vdeCompletedFailure = 0;
    int64_t vdeAborted = 0;
    int64_t vdeStaleIndication = 0;

    int64_t getTerAccountedRecords() const;
    void countStaleIndication();
    void closeTerWhenBound();

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    void enableSatelliteService() { satellite = std::make_unique<SatelliteService>(*this); }
    enum class ServiceDisposition { SUBMIT, DROP_DUPLICATE, WAIT, NO_WORK };
    struct ServiceDecision {
        std::optional<size_t> index;
        ServiceDisposition disposition = ServiceDisposition::NO_WORK;
        std::optional<marineobservation::BearerId> bearer;
        std::optional<simtime_t> next;
        uint8_t readyMask = 0; // UDP=1, TER=2, SAT=4, DTN=8
    };
    bool exactRecordSelection = false;
    marineobservation::BearerSelectionConfig selectionConfig;
    std::vector<marineobservation::BearerEstimate> bearerEstimates;
    std::vector<marineobservation::BearerEstimate> initialEstimates;
    std::optional<marineobservation::BearerId> previousBearer;
    ServiceDecision previewExactService(size_t index, std::optional<simtime_t> dtn = std::nullopt, bool preferDtn = false) const;
    void submitExactRecord(const ServiceDecision& decision);
    void submitLegacyHead(uint8_t extraReadyMask = 0);
    void emitBearerHandoff(const QueuedRecord& record, marineobservation::BearerId bearer,
            std::optional<uint64_t> requestId, uint8_t readyMask);
    void emitBearerCompletion(marineobservation::BearerId bearer, uint32_t sourceId,
            uint64_t sequence, uint64_t requestId, int result);
    std::optional<simtime_t> getNextUdpTime(int bytes) const;
    std::optional<simtime_t> getNextTerTime(int bytes) const;
    virtual void initialize(int stage) override;
    virtual bool fitsAnyEgress(int bytes) const override;
    virtual std::optional<simtime_t> getNextServiceTime() const override;
    virtual void submitHead() override;
    virtual bool canFinishStop() const override;
    virtual int64_t getAdditionalAccountedRecords() const override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void socketBound(vdes::ter::VdeServiceResult result) override;
    virtual void socketClosed() override;
    virtual void shortDataReceived(const vdes::ter::VdeTerShortData&) override {}
    virtual void sendCompleted(uint64_t requestId, vdes::ter::VdeServiceResult result) override;
    virtual void finish() override;

  public:
    ~MarineMultiBearerGateway() override;
};

} // namespace inet

#endif
