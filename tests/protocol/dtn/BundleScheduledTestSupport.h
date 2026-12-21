//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_TEST_BUNDLESCHEDULEDTESTSUPPORT_H
#define __INET_TEST_BUNDLESCHEDULEDTESTSUPPORT_H

#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/BundleRequest_m.h"
#include "inet/applications/dtn/BundleUdpCla.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

using namespace inet;
using namespace inet::dtn;

namespace BundleScheduledTest {

inline std::vector<uint8_t> hex(std::string_view text)
{
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::stoul(std::string(text.substr(i, 2)), nullptr, 16));
    return bytes;
}

inline const auto initialWire = hex("9f8907040282028203018202820100820100821903e800192ee044d35b4d2"
                                    "2860101000250000102030405060708090a0b0c0d0e0f44cb6b0867ff");

struct Offer
{
    int64_t tick;
    uint64_t creation;
    uint64_t sequence;
};

struct Injection
{
    int64_t tick;
    std::vector<uint8_t> wire;
    const char *address;
    int port;
    short priority = 0;
};

struct Submission
{
    int64_t tick;
    const char *contact;
    int64_t finish;
    int64_t arrival;
    std::vector<uint8_t> wire;
    int frameBytes;
};

struct Reception
{
    int64_t tick;
    std::vector<uint8_t> wire;
};

struct Delivery
{
    int64_t tick;
    uint64_t creation;
    const char *source = "ipn:1.0";
};

struct NodePlan
{
    std::vector<Offer> offers;
    std::vector<Injection> injections;
    std::vector<Submission> submissions;
    std::vector<Reception> receptions;
    std::vector<Delivery> deliveries;
    std::optional<int64_t> reportReceivedAt;
};

NodePlan makeNodePlan(int scenario, int role);

// Inject at the convergence-layer input when selecting the BPA event's exact
// scheduling priority matters. The ordinary tuple filter and wire admission
// still run. All outbound traffic uses the ordinary UDP socket.
class BundleScheduledFixtureCla : public BundleUdpCla
{
  protected:
    void handleMessageWhenUp(cMessage *message) override
    {
        if (message->arrivedOn("fixtureIn"))
            socketDataArrived(nullptr, check_and_cast<Packet *>(message));
        else
            BundleUdpCla::handleMessageWhenUp(message);
    }
};

class BundleScheduledFixtureProbe : public cSimpleModule, public cListener
{
    NodePlan plan;
    cMessage *action = nullptr;
    int scenario = 0;
    int role = 0;
    size_t offered = 0;
    size_t injected = 0;
    size_t accepted = 0;
    size_t submitted = 0;
    size_t received = 0;
    size_t transmitted = 0;
    size_t delivered = 0;
    bool registered = false;
    bool reportReceived = false;

    void scheduleAction()
    {
        int64_t tick = std::numeric_limits<int64_t>::max();
        if (offered < plan.offers.size())
            tick = plan.offers[offered].tick;
        if (injected < plan.injections.size())
            tick = std::min(tick, plan.injections[injected].tick);
        if (tick != std::numeric_limits<int64_t>::max())
            scheduleAt(SimTime::fromRaw(tick), action);
    }

    void submit()
    {
        const auto request = new BundleRequest("observation");
        request->setProducerId("observation");
        request->setDestination("ipn:3.1");
        request->setRequestId(++offered);
        request->setLifetimeMs(12000);
        request->setAduArraySize(16);
        for (size_t i = 0; i < 16; ++i)
            request->setAdu(i, i);
        send(request, "requestOut");
    }

    void inject()
    {
        const auto& input = plan.injections[injected++];
        const auto packet = new Packet("fixture bundle", makeShared<BytesChunk>(input.wire));
        packet->addTag<L3AddressInd>()->setSrcAddress(L3AddressResolver().resolve(input.address));
        packet->addTag<L4PortInd>()->setSrcPort(input.port);
        packet->setSchedulingPriority(input.priority);
        send(packet, "rawOut");
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    void initialize() override
    {
        scenario = par("scenario");
        role = par("role");
        plan = makeNodePlan(scenario, role);
        auto app = getParentModule();
        auto cla = app->getSubmodule("cla");
        if (cla != nullptr) {
            cla->subscribe("bundleSubmitted", this);
            cla->subscribe("bundleReceived", this);
        }
        auto host = app->getParentModule();
        for (int i = 0; i < host->getSubmoduleVectorSize("ppp"); ++i)
            host->getSubmodule("ppp", i)->getSubmodule("ppp")->subscribe(packetSentToLowerSignal, this);
        action = new cMessage("fixture action");
        if (role == 2) {
            auto registration = new BundleRegistration("register destination");
            registration->setEndpoint("ipn:3.1");
            registration->setActive(true);
            send(registration, "registrationOut");
        }
        scheduleAction();
    }

    void handleMessage(cMessage *message) override
    {
        if (message == action) {
            const auto tick = simTime().raw();
            while (offered < plan.offers.size() && plan.offers[offered].tick == tick)
                submit();
            while (injected < plan.injections.size() && plan.injections[injected].tick == tick)
                inject();
            scheduleAction();
            return;
        }
        const std::unique_ptr<cMessage> owner(message);
        if (const auto result = dynamic_cast<const BundleRequestResult *>(message)) {
            if (accepted >= plan.offers.size())
                throw cRuntimeError("Unexpected producer result");
            const auto& expected = plan.offers[accepted++];
            if (result->getOutcome() != BUNDLE_ACCEPTED || result->getRequestId() != accepted ||
                result->getCreationMs() != expected.creation || result->getSequence() != expected.sequence ||
                std::string_view(result->getSource()) != "ipn:1.0")
                throw cRuntimeError("Incorrect producer result");
        }
        else if (const auto result = dynamic_cast<const BundleRegistrationResult *>(message)) {
            if (role != 2 || registered || !result->getAccepted())
                throw cRuntimeError("Destination registration failed");
            registered = true;
        }
        else if (const auto delivery = dynamic_cast<const BundleDelivery *>(message)) {
            if (delivered >= plan.deliveries.size())
                throw cRuntimeError("Unexpected destination delivery");
            const auto& expected = plan.deliveries[delivered++];
            if (simTime().raw() != expected.tick || delivery->getCreationMs() != expected.creation ||
                delivery->getSequence() != 0 || std::string_view(delivery->getDestination()) != "ipn:3.1" ||
                std::string_view(delivery->getSource()) != expected.source || delivery->getAduArraySize() != 16)
                throw cRuntimeError("Incorrect destination delivery");
            for (size_t i = 0; i < 16; ++i)
                if (delivery->getAdu(i) != i)
                    throw cRuntimeError("Scheduled forwarding changed the ADU");
        }
        else if (const auto report = dynamic_cast<const BundleDispositionReportIndication *>(message)) {
            if (reportReceived || plan.reportReceivedAt != simTime().raw() || !report->getLifetimeExpired() ||
                report->getReasonCode() != 1 || report->getHasStatusTime() || report->getSubjectIsFragment() ||
                std::string_view(report->getReporter()) != "ipn:2.0" ||
                std::string_view(report->getSubjectSource()) != "ipn:1.0" ||
                report->getSubjectCreationMs() != 1000 || report->getSubjectSequence() != 0)
                throw cRuntimeError("Incorrect expiry report");
            reportReceived = true;
        }
        else
            throw cRuntimeError("Unexpected probe message");
    }

    void receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *details) override
    {
        const auto packet = check_and_cast<const Packet *>(object);
        if (signal == packetSentToLowerSignal) {
            if (transmitted >= plan.submissions.size())
                throw cRuntimeError("Unexpected PPP transmission");
            const auto& expected = plan.submissions[transmitted++];
            if (simTime().raw() != expected.tick || packet->getByteLength() != expected.frameBytes)
                throw cRuntimeError("PPP departure at %s with %lld bytes, expected %s and %d bytes",
                                    simTime().str().c_str(), static_cast<long long>(packet->getByteLength()),
                                    SimTime::fromRaw(expected.tick).str().c_str(), expected.frameBytes);
        }
        else if (signal == cComponent::registerSignal("bundleSubmitted")) {
            if (submitted >= plan.submissions.size())
                throw cRuntimeError("Unexpected scheduled submission");
            const auto& expected = plan.submissions[submitted++];
            // Submission retains the bundle, but consumes its one scheduled UDP attempt.
            const auto agent = check_and_cast<BundleProtocolAgent *>(getParentModule()->getSubmodule("agent"));
            const auto nowMs = agent->par("epochOffsetMs").intValue() + simTime().inUnit(SIMTIME_MS);
            const auto identity = BundleIdentity::fromDecoded(BundleEncoding::decode(expected.wire, nowMs));
            if (!agent->getForwardingExpiry(identity) || agent->getScheduledSnapshot(identity))
                throw cRuntimeError("Expected a retained bundle ineligible for another scheduled submission");
            const auto forecast = check_and_cast<const BundleScheduledSubmission *>(details);
            const auto fragmentation = packet->findTag<FragmentationReq>();
            if (simTime().raw() != expected.tick || packet->peekDataAsBytes()->getBytes() != expected.wire ||
                forecast->contactId != expected.contact || forecast->start.raw() != expected.tick ||
                forecast->finish.raw() != expected.finish || forecast->arrival.raw() != expected.arrival ||
                !fragmentation || !fragmentation->getDontFragment())
                throw cRuntimeError("Incorrect schedule or wire on %s at %s, expected %s at %s",
                                    forecast->contactId.c_str(), simTime().str().c_str(),
                                    expected.contact, SimTime::fromRaw(expected.tick).str().c_str());
        }
        else {
            if (received >= plan.receptions.size())
                throw cRuntimeError("Unexpected CLA reception");
            const auto& expected = plan.receptions[received++];
            if (simTime().raw() != expected.tick || packet->peekDataAsBytes()->getBytes() != expected.wire)
                throw cRuntimeError("Incorrect received wire or CLA arrival at %s, expected %s",
                                    simTime().str().c_str(), SimTime::fromRaw(expected.tick).str().c_str());
        }
    }

    void finish() override
    {
        if (offered != plan.offers.size() || accepted != offered || injected != plan.injections.size() ||
            submitted != plan.submissions.size() || transmitted != submitted ||
            received != plan.receptions.size() || delivered != plan.deliveries.size() ||
            reportReceived != plan.reportReceivedAt.has_value() || registered != (role == 2))
            throw cRuntimeError("Incorrect totals for scheduled scenario %d, node %d", scenario, role);
        if (role == 2)
            EV_INFO << "Scheduled checks passed for scenario " << scenario << endl;
    }

  public:
    ~BundleScheduledFixtureProbe() override
    {
        unsubscribeAll();
        cancelAndDelete(action);
    }
};

Define_Module(BundleScheduledFixtureCla);
Define_Module(BundleScheduledFixtureProbe);

} // namespace BundleScheduledTest

#endif
