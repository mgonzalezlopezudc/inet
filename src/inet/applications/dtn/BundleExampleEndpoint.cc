//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <memory>
#include <optional>

#include "inet/applications/dtn/BundleErasureCode.h"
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
    BundleErasureCode::Bytes payload;
    BundleErasureCode decoder;
    std::string order;
    unsigned int acceptedMask = 0;
    unsigned int receivedMask = 0;
    unsigned int recoveryMask = 0;

    void submit(uint64_t requestId, const BundleErasureCode::Bytes& data)
    {
        auto request = new BundleRequest("sample observation");
        request->setProducerId("sample");
        request->setDestination(par("destination").stringValue());
        request->setRequestId(requestId);
        request->setLifetimeMs(par("lifetimeMs").intValue());
        request->setAduArraySize(data.size());
        for (size_t i = 0; i < data.size(); i++)
            request->setAdu(i, data[i]);
        send(request, "requestOut");
    }

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            role = par("role").stringValue();
            const auto text = par("codedPayload").stdstringValue();
            if (text.size() > UINT16_MAX)
                throw cRuntimeError("Example coded payload exceeds the 16-bit record length");
            payload.assign(text.begin(), text.end());
            order = par("symbolOrder").stdstringValue();
            if (!payload.empty() && role == "produce") {
                auto sorted = order;
                std::sort(sorted.begin(), sorted.end());
                if (sorted != "01" && sorted != "012")
                    throw cRuntimeError("symbolOrder must permute 01 or 012");
            }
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
                requestedAt = simTime();
                if (payload.empty())
                    submit(1, {0xaa});
                else {
                    auto symbols = BundleErasureCode::encode(payload);
                    for (char index : order)
                        submit(index - '0' + 1, symbols[index - '0']);
                }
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
                const auto id = result->getRequestId();
                if (role != "produce" || !requestedAt || id < 1 || id > (payload.empty() ? 1 : order.size()) ||
                    result->getOutcome() != BUNDLE_ACCEPTED || (acceptedMask & (1U << (id - 1))) ||
                    std::string(result->getSource()) != par("expectedSource").stringValue())
                    throw cRuntimeError("Example bundle request was not accepted as configured");
                acceptedMask |= 1U << (id - 1);
                if (id == 1) {
                    acceptedCreationMs = result->getCreationMs();
                    acceptedSequence = result->getSequence();
                }
            }
            else if (auto result = dynamic_cast<BundleRegistrationResult *>(msg)) {
                if (role != "consume" || !result->getAccepted())
                    throw cRuntimeError("Example consumer registration was refused");
            }
            else {
                auto delivery = check_and_cast<BundleDelivery *>(msg);
                if (role != "consume" || std::string(delivery->getSource()) != par("expectedSource").stringValue())
                    throw cRuntimeError("Unexpected example ADU delivery");
                if (payload.empty()) {
                    if (deliveredAt || delivery->getAduArraySize() != 1 || delivery->getAdu(0) != 0xaa)
                        throw cRuntimeError("Unexpected example ADU delivery");
                }
                else {
                    BundleErasureCode::Bytes symbol(delivery->getAduArraySize());
                    for (size_t i = 0; i < symbol.size(); i++)
                        symbol[i] = delivery->getAdu(i);
                    auto decoded = decoder.receive(symbol);
                    receivedMask |= 1U << symbol[1];
                    if (!decoded)
                        return;
                    if (deliveredAt || *decoded != payload)
                        throw cRuntimeError("Reconstructed observation does not match the example payload");
                    recoveryMask = receivedMask;
                }
                deliveredAt = simTime();
                deliveredCreationMs = delivery->getCreationMs();
                deliveredSequence = delivery->getSequence();
            }
        }
    }

    void finish() override
    {
        if (!payload.empty() && role == "produce")
            recordScalar("acceptedSymbolMask", acceptedMask);
        if (!payload.empty() && role == "consume") {
            recordScalar("receivedSymbolMask", receivedMask);
            recordScalar("recoverySymbolMask", recoveryMask);
            recordScalar("reconstructedBytes", deliveredAt ? payload.size() : 0);
        }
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
