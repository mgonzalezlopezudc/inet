//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <memory>
#include <optional>

#include "inet/applications/dtn/BundleRequest_m.h"
#include "inet/common/SimpleModule.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Exercises local bundle registration, submission and delivery for simulation scenarios.
 */
class BundleExampleEndpoint : public SimpleModule
{
  private:
    cMessage *action = nullptr;
    std::string role;
    std::optional<simtime_t> requestedAt;
    std::optional<simtime_t> deliveredAt;
    uint64_t acceptedCreationMs = 0;
    uint64_t acceptedSequence = 0;
    uint64_t deliveredCreationMs = 0;
    uint64_t deliveredSequence = 0;

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            role = par("role").stringValue();
            if (par("lifetimeMs").intValue() < 0)
                throw cRuntimeError("Example bundle lifetime cannot be negative");
            if (SimTime::getScaleExp() != -9)
                throw cRuntimeError("Bundle example requires nanosecond simulation ticks");
            action = new cMessage("activate example endpoint");
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER) {
            if (role == "produce")
                scheduleAt(par("startTime"), action);
            else if (role == "consume")
                scheduleAt(simTime(), action);
        }
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == action) {
            if (role == "produce") {
                auto request = new BundleRequest("sample observation");
                request->setProducerId("sample");
                request->setDestination(par("destination").stringValue());
                request->setRequestId(1);
                request->setLifetimeMs(par("lifetimeMs").intValue());
                request->setAduArraySize(1);
                request->setAdu(0, 0xaa);
                requestedAt = simTime();
                send(request, "requestOut");
            }
            else {
                auto registration = new BundleRegistration("example consumer");
                registration->setEndpoint(par("destination").stringValue());
                registration->setActive(true);
                send(registration, "registrationOut");
            }
        }
        else {
            const std::unique_ptr<cMessage> owner(msg);
            if (auto result = dynamic_cast<BundleRequestResult *>(msg)) {
                if (role != "produce" || !requestedAt || result->getRequestId() != 1 ||
                    result->getOutcome() != BUNDLE_ACCEPTED || acceptedCreationMs != 0 ||
                    std::string(result->getSource()) != par("expectedSource").stringValue())
                    throw cRuntimeError("Example bundle request was not accepted as configured");
                acceptedCreationMs = result->getCreationMs();
                acceptedSequence = result->getSequence();
            }
            else if (auto result = dynamic_cast<BundleRegistrationResult *>(msg)) {
                if (role != "consume" || !result->getAccepted())
                    throw cRuntimeError("Example consumer registration was refused");
            }
            else {
                auto delivery = check_and_cast<BundleDelivery *>(msg);
                if (role != "consume" || deliveredAt ||
                    std::string(delivery->getSource()) != par("expectedSource").stringValue() ||
                    delivery->getAduArraySize() != 1 || delivery->getAdu(0) != 0xaa)
                    throw cRuntimeError("Unexpected example ADU delivery");
                deliveredAt = simTime();
                deliveredCreationMs = delivery->getCreationMs();
                deliveredSequence = delivery->getSequence();
            }
        }
    }

    void finish() override
    {
        if (requestedAt) {
            recordScalar("requestId", 1);
            recordScalar("requestedAtNs", requestedAt->raw());
        }
        if (acceptedCreationMs != 0) {
            recordScalar("acceptedCreationMs", acceptedCreationMs);
            recordScalar("acceptedSequence", acceptedSequence);
        }
        if (deliveredAt) {
            recordScalar("deliveredAtNs", deliveredAt->raw());
            recordScalar("deliveredCreationMs", deliveredCreationMs);
            recordScalar("deliveredSequence", deliveredSequence);
        }
    }

  public:
    ~BundleExampleEndpoint() override { cancelAndDelete(action); }
};

Define_Module(BundleExampleEndpoint);

} // namespace inet::dtn
