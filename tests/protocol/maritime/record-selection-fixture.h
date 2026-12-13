//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <iostream>
#include <map>

#include "inet/applications/maritime/MarineObservationSource.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/vdes/ter/VdeServiceRequest_m.h"

using namespace inet;
using namespace inet::units::values;
using namespace inet::vdes::ter;

class RecordSelectionSource : public MarineObservationSource
{
  protected:
    void handleMessageWhenUp(cMessage *message) override
    {
        if (message == sendTimer) {
            std::vector<uint8_t> bytes(par("bodyBytes").intValue(), uint8_t(sourceId));
            sendObservation(makeShared<BytesChunk>(std::move(bytes)), par("createdAt"));
        }
        else
            MarineObservationSource::handleMessageWhenUp(message);
    }
};

class RecordSelectionProbe : public cSimpleModule, public cListener
{
    using Send = std::pair<simtime_t, uint32_t>;
    using Wire = std::vector<uint8_t>;

    std::map<uint32_t, Wire> offers;
    std::vector<uint32_t> admission;
    std::vector<Send> submitted;
    std::vector<Send> terRequests;
    std::vector<uint32_t> deliveries;
    std::vector<simtime_t> expiries;
    std::vector<std::pair<simtime_t, VdeServiceResult>> completions;
    uint64_t terRequestId = 0;

    using cListener::finish;
    using cListener::receiveSignal;

    void initialize() override
    {
        const auto network = getParentModule();
        const auto source = network->getSubmodule("sensor");
        for (int i = 0; i < 3; i++)
            source->getSubmodule("app", i)->subscribe(packetSentSignal, this);
        const auto gateway = network->getSubmodule("gateway")->getSubmodule("app", 0);
        const auto mode = par("mode").intValue();
        if (mode < 9) {
            const auto bodyA = source->getSubmodule("app", 0)->par("bodyBytes").intValue();
            const auto bodyB = source->getSubmodule("app", 1)->par("bodyBytes").intValue();
            const auto small = 23 + std::min(bodyA, bodyB);
            const auto large = 23 + std::max(bodyA, bodyB);
            const auto udpBudget = gateway->par("egressIpv4Mtu").intValue() - 28;
            if (!(small <= udpBudget && udpBudget < large && large <= 217))
                throw cRuntimeError("Fixture sizes do not discriminate UDP from TER");
        }
        gateway->subscribe(packetReceivedSignal, this);
        gateway->subscribe(packetSentSignal, this);
        gateway->subscribe("expiredInQueue", this);
        gateway->subscribe("vdeCompletionResult", this);
        network->getSubmodule("shore")->getSubmodule("app", 0)->subscribe(packetReceivedSignal, this);
    }

    void handleMessage(cMessage *message) override
    {
        if (message->arrivedOn("commandIn")) {
            const auto request = check_and_cast<const VdeServiceRequest *>(message);
            if (request->getOperation() == VDE_SEND) {
                if (terRequestId != 0 || request->getDestinationId() != 244000001 ||
                    request->getMode() != VDE_SHORT_ACKNOWLEDGED)
                    throw cRuntimeError("Unexpected TER service request");
                Wire bytes;
                for (size_t i = 0; i < request->getPayloadArraySize(); i++)
                    bytes.push_back(request->getPayload(i));
                const auto offer = std::find_if(offers.begin(), offers.end(), [&bytes](const auto& entry) {
                    return entry.second == bytes;
                });
                if (offer == offers.end() || submitted.empty() || submitted.back() != Send(simTime(), offer->first))
                    throw cRuntimeError("TER request did not carry the selected record at the service tick");
                const auto source = getParentModule()->getSubmodule("sensor")->getSubmodule("app", offer->first - 42);
                const simtime_t createdAt = source->par("createdAt");
                if (request->getExpiry() != createdAt + SimTime(10))
                    throw cRuntimeError("TER request did not preserve the selected record's deadline");
                terRequests.emplace_back(simTime(), offer->first);
                terRequestId = request->getRequestId();
            }
            send(message, "commandOut");
        }
        else {
            if (const auto indication = dynamic_cast<const VdeServiceIndication *>(message);
                indication && indication->getOperation() == VDE_SEND &&
                (terRequestId == 0 || indication->getRequestId() != terRequestId))
                throw cRuntimeError("TER indication identifies the wrong request");
            send(message, "indicationOut");
        }
    }

    void receiveSignal(cComponent *component, simsignal_t signal, cObject *object, cObject *) override
    {
        const auto packet = check_and_cast<const Packet *>(object);
        const auto bytes = packet->peekDataAsBytes()->getBytes();
        const auto header = packet->peekAtFront<MarineObservationHeader>();
        const auto id = header->getSourceId();
        const std::string host = component->getParentModule()->getName();
        if (header->getSequence() != 0 || header->getVersion() != 1)
            throw cRuntimeError("Unexpected observation identity");
        if (host == "sensor") {
            const auto creation = MarineObservationCodec::encodeTimestamp(component->par("createdAt"));
            const auto payload = component->par("bodyBytes").intValue();
            if (!creation || header->getCreationTimeNs() != *creation || header->getPayloadLength() != payload ||
                bytes.size() != size_t(23 + payload) || !offers.emplace(id, bytes).second)
                throw cRuntimeError("Unexpected or duplicate offered wire record");
        }
        else {
            if (offers.at(id) != bytes)
                throw cRuntimeError("Observation bytes changed in transit");
            if (host == "shore")
                deliveries.push_back(id);
            else if (signal == packetSentSignal)
                submitted.emplace_back(simTime(), id);
            else
                admission.push_back(id);
        }
    }

    void receiveSignal(cComponent *, simsignal_t signal, intval_t value, cObject *) override
    {
        if (signal == registerSignal("vdeCompletionResult"))
            completions.emplace_back(simTime(), static_cast<VdeServiceResult>(value));
        else if (value == 1)
            expiries.push_back(simTime());
        else
            throw cRuntimeError("Unexpected queue expiry event");
    }

    void finish() override
    {
        const auto mode = par("mode").intValue();
        std::vector<uint32_t> expectedAdmissions;
        std::vector<Send> expectedSubmissions, expectedTer;
        std::vector<uint32_t> expectedUdp;
        std::vector<simtime_t> expectedExpiries;
        switch (mode) {
            case 0:
            case 9:
                expectedAdmissions = {42, 43};
                expectedSubmissions = {{13, 43}, {14, 42}};
                expectedTer = {{13, 43}};
                expectedUdp = {42};
                break;
            case 1:
                expectedAdmissions = {42, 43};
                expectedSubmissions = {{15, 42}};
                expectedUdp = {42};
                expectedExpiries = {15};
                break;
            case 2:
            case 3:
                expectedAdmissions = {42, 43, 44};
                expectedSubmissions = mode == 2 ? std::vector<Send>{{13, 43}, {14, 42}, {15, 44}} :
                    std::vector<Send>{{13, 43}, {14, 44}, {15, 42}};
                expectedTer = {{13, 43}};
                expectedUdp = mode == 2 ? std::vector<uint32_t>{42, 44} : std::vector<uint32_t>{44, 42};
                break;
            case 4:
            case 5:
            case 7:
                expectedAdmissions = {42, 43};
                expectedSubmissions = {{13, 42}, {14, 43}};
                expectedTer = {{14, 43}};
                expectedUdp = {42};
                break;
            case 6:
                expectedAdmissions = {42, 43};
                expectedSubmissions = {{13, 42}};
                expectedUdp = {42};
                expectedExpiries = {13};
                break;
            case 8:
                expectedAdmissions = {42, 43};
                expectedSubmissions = {{13, 42}, {14, 43}};
                expectedTer = {{13, 42}};
                expectedUdp = {43};
                break;
            case 10:
                expectedAdmissions = {42};
                expectedSubmissions = {{13, 42}};
                expectedTer = {{13, 42}};
                break;
            case 11:
            case 13:
            case 14:
                expectedAdmissions = {42};
                expectedSubmissions = {{13, 42}};
                expectedUdp = {42};
                break;
            case 12:
                expectedAdmissions = {42};
                expectedExpiries = {20};
                break;
            default:
                throw cRuntimeError("Initialization unexpectedly accepted the disabled gateway mode");
        }
        if (offers.size() != expectedAdmissions.size() || admission != expectedAdmissions ||
            submitted != expectedSubmissions || terRequests != expectedTer || expiries != expectedExpiries ||
            completions.size() != expectedTer.size())
            throw cRuntimeError("Mode %lld saw %zu offers, %zu admissions, %zu submissions, %zu TER requests, %zu completions, and %zu expiries",
                    static_cast<long long>(mode), offers.size(), admission.size(), submitted.size(), terRequests.size(),
                    completions.size(), expiries.size());
        if (!expectedTer.empty()) {
            const auto id = expectedTer.front().second;
            const auto [time, result] = completions.front();
            const auto deadline = mode == 5 || mode == 0 || mode == 2 || mode == 3 || mode == 8 || mode == 9 ? SimTime(15) :
                (mode == 7 ? SimTime(21) : SimTime(20));
            const auto expectedResult = mode == 7 || mode == 10 ? VDE_SUCCESS : VDE_EXPIRED;
            if (result != expectedResult || time <= expectedTer.front().first || time > deadline ||
                (expectedResult == VDE_EXPIRED && time != deadline))
                throw cRuntimeError("Unexpected terminal TER result %d at %s", result, time.str().c_str());
            if (mode == 4 || expectedResult == VDE_SUCCESS) {
                const auto ter = std::find(deliveries.begin(), deliveries.end(), id);
                if (ter == deliveries.end())
                    throw cRuntimeError("Missing shore record following TER transfer");
                deliveries.erase(ter);
            }
        }
        if (deliveries != expectedUdp)
            throw cRuntimeError("Unexpected UDP shore delivery order, loss or duplicate");
        std::cout << "Record selection verified for mode " << mode << std::endl;
    }

  public:
    ~RecordSelectionProbe() override { unsubscribeAll(); }
};

Define_Module(RecordSelectionSource);
Define_Module(RecordSelectionProbe);
