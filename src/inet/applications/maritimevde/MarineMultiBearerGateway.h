// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEMULTIBEARERGATEWAY_H
#define __INET_MARINEMULTIBEARERGATEWAY_H

#include "inet/applications/maritime/MarineObservationGateway.h"
#include "inet/applications/maritime/MarineBearerSelection.h"
#include "inet/linklayer/vdes/ter/VdeSocket.h"

namespace inet {

class INET_API MarineMultiBearerGateway : public MarineObservationGateway, public vdes::ter::VdeSocket::Callback
{
  private:
    enum class TerState { CLOSED, BINDING, BOUND, CLOSING };
    std::unique_ptr<vdes::ter::VdeSocket> terSocket;
    TerState terState = TerState::CLOSED;
    uint32_t shoreStationId = 0;
    bool preferVde = true;
    bool restartBlocked = false;
    std::vector<marineobservation::AvailabilityInterval> vdeAvailability;
    std::optional<uint64_t> outstanding;
    int64_t vdeSubmitted = 0;
    int64_t vdeCompletedSuccess = 0;
    int64_t vdeCompletedFailure = 0;
    int64_t vdeAborted = 0;
    int64_t vdeStaleIndication = 0;

    int64_t getTerAccountedRecords() const;
    void countStaleIndication();
    void closeTerWhenBound();

  protected:
    enum class ServiceDisposition { SUBMIT, DROP_DUPLICATE, WAIT, NO_WORK };
    struct ServiceDecision {
        std::optional<size_t> index;
        ServiceDisposition disposition = ServiceDisposition::NO_WORK;
        std::optional<marineobservation::BearerId> bearer;
        std::optional<simtime_t> next;
    };
    bool exactRecordSelection = false;
    marineobservation::BearerSelectionConfig selectionConfig;
    std::vector<marineobservation::BearerEstimate> bearerEstimates;
    std::optional<marineobservation::BearerId> previousBearer;
    ServiceDecision previewExactService(std::optional<simtime_t> sat = std::nullopt) const;
    void submitExactRecord(const ServiceDecision& decision);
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
};

} // namespace inet

#endif
