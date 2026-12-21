//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleUdpCla.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string_view>

#include "inet/applications/dtn/BundleContactTime.h"
#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet::dtn {

Define_Module(BundleUdpCla);

namespace {

using bundlecontact::parseSeconds;
using bundlecontact::parseUnsigned;

constexpr size_t IPV4_UDP_HEADER_BYTES = 28;
constexpr size_t MIN_IPV4_MTU = 68;
constexpr size_t MAX_IPV4_MTU = 65535;
constexpr size_t CREDIT_HEADER_BYTES = 24;
constexpr uint8_t CREDIT_OFFER = 1;
constexpr uint8_t CREDIT_ACK = 2;

simsignal_t bundleSubmittedSignal = cComponent::registerSignal("bundleSubmitted");
simsignal_t bundleReceivedSignal = cComponent::registerSignal("bundleReceived");

uint64_t readNetworkUnsigned(const std::vector<uint8_t>& wire, size_t offset, size_t width)
{
    uint64_t value = 0;
    for (size_t i = 0; i < width; ++i)
        value = (value << 8) | wire[offset + i];
    return value;
}

void appendNetworkUnsigned(std::vector<uint8_t>& wire, uint64_t value, size_t width)
{
    for (size_t i = width; i > 0; --i)
        wire.push_back(static_cast<uint8_t>(value >> (8 * (i - 1))));
}

std::vector<uint8_t> creditHeader(uint8_t kind, uint16_t credits, uint64_t sequence, simtime_t expires, size_t payload)
{
    std::vector<uint8_t> result;
    result.reserve(CREDIT_HEADER_BYTES + payload);
    result.push_back(1);
    result.push_back(kind);
    appendNetworkUnsigned(result, credits, 2);
    appendNetworkUnsigned(result, sequence, 8);
    appendNetworkUnsigned(result, expires.raw(), 8);
    appendNetworkUnsigned(result, payload, 4);
    return result;
}

L3Address resolveIpv4(const char *text)
{
    const auto address = L3AddressResolver().resolve(text, L3AddressResolver::ADDR_IPv4);
    if (address.getType() != L3Address::IPv4 || address.isUnspecified() || address.isMulticast() || address.isBroadcast())
        throw cRuntimeError("Expected unicast IPv4 address: %s", text);
    return address;
}

} // namespace

BundleUdpCla::~BundleUdpCla()
{
    cancelAndDelete(contactTimer);
}

void BundleUdpCla::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        agent = check_and_cast<BundleProtocolAgent *>(getModuleByPath(par("agentModule").stringValue()));
        contactTimer = new cMessage("bundle contact");
        contactTimer->setSchedulingPriority(2);
    }
}

intval_t BundleUdpCla::getConfiguredSprayCopies() const
{
    return par("sprayCopies").intValue();
}

bool BundleUdpCla::isBlindReplicationConfigured() const
{
    return par("blindReplication").boolValue();
}

bool BundleUdpCla::isScheduledRoutingConfigured() const
{
    return par("scheduledRouting").boolValue();
}

void BundleUdpCla::loadConfiguration()
{
    deleteOnNoKnownRoute = agent->par("deleteOnNoKnownRoute");
    deleteOnNoTimelyContact = agent->par("deleteOnNoTimelyContact");
    const auto port = par("localPort").intValue();
    const auto bytes = par("maxBundleBytes").intValue();
    pacing = parseSeconds(par("pacingSeconds").stringValue());
    if (port <= 0 || port > 65535 || bytes <= 0 || bytes > BundleEncoding::MAX_BUNDLE_BYTES || pacing <= SIMTIME_ZERO)
        throw cRuntimeError("Invalid UDP convergence-layer configuration");
    localPort = port;
    maxBundleBytes = bytes;
    blindReplication = isBlindReplicationConfigured();
    spray = getConfiguredSprayCopies() != 0;
    const bool requestedScheduled = isScheduledRoutingConfigured();
    if (started && requestedScheduled != scheduledRouting)
        throw cRuntimeError("Cannot change scheduled routing on restart");
    scheduledRouting = requestedScheduled;
    const auto peerFields = cStringTokenizer(par("peers").stringValue()).asVector();
    const auto routeFields = cStringTokenizer(par("routes").stringValue()).asVector();
    const auto contactFields = cStringTokenizer(par("contacts").stringValue()).asVector();
    if (peerFields.size() % 3 || routeFields.size() % 2 || contactFields.size() % 3)
        throw cRuntimeError("Incomplete peer, route or contact configuration");
    peers.clear();
    for (size_t i = 0; i < peerFields.size(); i += 3) {
        const auto address = resolveIpv4(peerFields[i].c_str());
        const auto peerPort = parseUnsigned(peerFields[i + 1], "peer port");
        const auto mtu = parseUnsigned(peerFields[i + 2], "path MTU");
        if (peerPort == 0 || peerPort > 65535 || mtu < MIN_IPV4_MTU || mtu > MAX_IPV4_MTU)
            throw cRuntimeError("Invalid peer port or IPv4 path MTU");
        if (std::any_of(peers.begin(), peers.end(), [&](const Peer& peer) { return peer.address == address && peer.port == peerPort; }))
            throw cRuntimeError("Duplicate UDP peer tuple");
        peers.push_back({address, static_cast<int>(peerPort), static_cast<size_t>(mtu), {}});
    }
    const std::string planFile = par("contactPlanFile").stdstringValue();
    const std::string configuredNodes = par("scheduledPeerNodes").stdstringValue();
    if (!scheduledRouting && (!planFile.empty() || !configuredNodes.empty()))
        throw cRuntimeError("Contact plan inputs require scheduled routing");
    if (scheduledRouting) {
        const auto nodes = cStringTokenizer(configuredNodes.c_str()).asVector();
        const auto own = BundleContactRouting::nodeForEndpoint(agent->par("sourceEid").stdstringValue());
        const char *agentCla = agent->par("udpClaModule").stringValue();
        if (planFile.empty() || par("contactPlanVersion").intValue() != 1 || !own ||
            nodes.size() != peers.size() || !*agentCla || agent->getModuleByPath(agentCla) != this ||
            blindReplication || spray || !routeFields.empty() || !contactFields.empty() ||
            *par("sprayPeerNodes").stringValue() || deleteOnNoKnownRoute || deleteOnNoTimelyContact ||
            agent->par("maxDataBundleResidence").intValue() != 0 ||
            agent->par("attachPreviousNode").boolValue() || agent->par("forwardHopCount").boolValue() ||
            agent->par("forwardFragments").boolValue() || agent->par("bpsecWaypoint").boolValue() ||
            agent->par("acceptBpsecWaypointHopCount").boolValue() || *agent->par("securityModule").stringValue() ||
            agent->par("fragmentPayloadBytes").intValue() != 0 || agent->par("refragmentPayloadBytes").intValue() != 0 ||
            agent->par("maxReassemblyBytes").intValue() != 0)
            throw cRuntimeError("Invalid scheduled UDP routing configuration");
        std::set<std::string> configured;
        for (size_t i = 0; i < nodes.size(); ++i) {
            if (!BundleContactRouting::isCanonicalNode(nodes[i]) || nodes[i] == *own || !configured.insert(nodes[i]).second)
                throw cRuntimeError("Invalid scheduled UDP peer node");
            peers[i].node = nodes[i];
        }
        if (!scheduledPlanLoaded) {
            std::ifstream input(planFile, std::ios::binary);
            if (!input)
                throw cRuntimeError("Cannot open scheduled contact plan");
            std::string text;
            char buffer[4096];
            while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
                text.append(buffer, input.gcount());
                if (text.size() > 4195328)
                    throw cRuntimeError("Scheduled contact plan exceeds size limit");
            }
            if (!input.eof())
                throw cRuntimeError("Cannot read scheduled contact plan");
            scheduledPlan = BundleContactRouting::parsePlan(text);
            savedPlanFile = planFile;
            savedPeerConfiguration = par("peers").stdstringValue();
            savedNodeConfiguration = configuredNodes;
            scheduledLocalNode = *own;
            scheduledPlanLoaded = true;
        }
        else if (savedPlanFile != planFile || savedPeerConfiguration != par("peers").stdstringValue() ||
                 savedNodeConfiguration != configuredNodes || scheduledLocalNode != *own)
            throw cRuntimeError("Scheduled contact configuration changed on restart");
        bool localPresent = false;
        std::set<std::string> neighbors;
        for (const auto& contact : scheduledPlan) {
            if (contact.from == *own) {
                localPresent = true;
                neighbors.insert(contact.to);
            }
            if (contact.to == *own) {
                localPresent = true;
                neighbors.insert(contact.from);
            }
        }
        if (!localPresent || !std::includes(configured.begin(), configured.end(), neighbors.begin(), neighbors.end()) ||
            !gate("socketOut")->isPathOK())
            throw cRuntimeError("Scheduled contact plan and local peer bindings disagree");
    }
    if (spray) {
        const auto capacity = par("sprayLedgerCapacity").intValue();
        const auto attempts = par("sprayAttempts").intValue();
        const auto nodes = cStringTokenizer(par("sprayPeerNodes").stringValue()).asVector();
        if (blindReplication || !routeFields.empty() || capacity <= 0 || attempts <= 0 ||
            nodes.size() != peers.size() || agent->par("udpClaModule").stdstringValue().empty() ||
            agent->getModuleByPath(agent->par("udpClaModule").stringValue()) != this)
            throw cRuntimeError("Spray-and-Wait needs dedicated peer bindings, an owning agent and bounded ledgers");
        sprayCapacity = capacity;
        sprayAttempts = attempts;
        const auto ownNode = BundleEncoding::normalizeEndpoint(agent->par("sourceEid").stringValue(), true);
        for (size_t i = 0; i < nodes.size(); ++i) {
            const auto node = BundleEncoding::normalizeEndpoint(nodes[i], true);
            if (!node || !ownNode || BundleEncoding::isSameNode(*node, *ownNode) ||
                std::any_of(peers.begin(), peers.begin() + i, [&](const Peer& peer) {
                    return BundleEncoding::isSameNode(peer.node, *node);
                }))
                throw cRuntimeError("Invalid or repeated Spray-and-Wait peer node: %s", nodes[i].c_str());
            peers[i].node = *node;
        }
    }
    routes.clear();
    for (size_t i = 0; i < routeFields.size(); i += 2) {
        const auto peerIndex = parseUnsigned(routeFields[i + 1], "route peer index");
        auto destination = BundleEncoding::normalizeEndpoint(routeFields[i], false);
        if (!destination && !spray)
            destination = BundleEncoding::normalizeAdministrativeEndpoint(routeFields[i]);
        if (peerIndex >= peers.size() || !destination || !routes.emplace(*destination, peerIndex).second)
            throw cRuntimeError("Invalid or duplicate bundle route");
    }
    contacts.clear();
    for (size_t i = 0; i < contactFields.size(); i += 3) {
        const auto peerIndex = parseUnsigned(contactFields[i], "contact peer index");
        const auto open = parseSeconds(contactFields[i + 1]);
        const auto close = parseSeconds(contactFields[i + 2]);
        if (peerIndex >= peers.size() || open >= close)
            throw cRuntimeError("Invalid contact window");
        for (const auto& other : contacts) {
            if (other.peerIndex == peerIndex && other.open < close && open < other.close)
                throw cRuntimeError("Overlapping contact windows for one peer");
        }
        contacts.push_back({static_cast<size_t>(peerIndex), open, close});
    }
    waypointNextPeer.reset();
    if (agent->par("bpsecWaypoint").boolValue()) {
        const auto destination = BundleEncoding::normalizeEndpoint(agent->par("bpsecWaypointDestination").stringValue(), false);
        if (!destination || peers.size() != 2 || routes.size() != 1 || routes.begin()->first != *destination ||
            std::any_of(contacts.begin(), contacts.end(), [&](const Contact& contact) {
                return contact.peerIndex != routes.begin()->second;
            }))
            throw cRuntimeError("A BPSec waypoint needs one upstream peer and one routed outgoing peer");
        waypointNextPeer = routes.begin()->second;
    }
}

void BundleUdpCla::handleStartOperation(LifecycleOperation *)
{
    if (gate("bundleOut")->getPathEndGate() != agent->gate("bundleIn"))
        throw cRuntimeError("Bundle ingress gate does not lead to the configured agent");
    loadConfiguration();
    if (spray && started)
        throw cRuntimeError("Spray-and-Wait CLA has volatile admissions and cannot restart");
    started = true;
    socket = std::make_unique<UdpSocket>();
    socket->setOutputGate(gate("socketOut"));
    socket->setCallback(this);
    const char *address = par("localAddress").stringValue();
    socket->bind(*address ? resolveIpv4(address) : L3Address(), localPort);
    scheduleContact();
}

void BundleUdpCla::clearContactState()
{
    cancelEvent(contactTimer);
    submissions.clear();
    refusals.clear();
    offers.clear();
    admissions.clear();
    if (!scheduledRouting)
        nextAllowed = SIMTIME_ZERO;
}

void BundleUdpCla::handleStopOperation(LifecycleOperation *)
{
    clearContactState();
    socket->close();
    socket.reset();
}

void BundleUdpCla::handleCrashOperation(LifecycleOperation *operation)
{
    clearContactState();
    if (operation->getRootModule() == this)
        socket->destroy();
    socket.reset();
}

void BundleUdpCla::forwardingRecordsChanged()
{
    Enter_Method_Silent();
    if (socket)
        scheduleContact();
}

std::vector<simtime_t> BundleUdpCla::forecastArrivals(const std::string& destination, const std::vector<simtime_t>& ready,
                                                     simtime_t delay, simtime_t expiry) const
{
    auto route = routes.find(destination);
    if (!isUp() || scheduledRouting || spray || blindReplication || delay < SIMTIME_ZERO ||
        route == routes.end() || contacts.size() != 1 || contacts.front().peerIndex != route->second)
        throw cRuntimeError("A batch forecast requires one active static route and one contact per hop");
    const auto& contact = contacts.front();
    std::vector<simtime_t> arrivals;
    if (!nextAllowed || expiry <= delay)
        return arrivals;
    auto next = std::max({simTime(), *nextAllowed, contact.open});
    for (auto release : ready) {
        auto start = std::max(next, release);
        if (start >= contact.close || start >= expiry - delay)
            break;
        arrivals.push_back(start + delay);
        if (pacing > SimTime::getMaxTime() - start)
            break;
        next = start + pacing;
    }
    return arrivals;
}

bool BundleUdpCla::hasTimelyContact(size_t peerIndex, simtime_t expiry) const
{
    if (!nextAllowed)
        return false;
    const auto earliest = std::max(*nextAllowed, simTime());
    return std::any_of(contacts.begin(), contacts.end(), [&](const Contact& contact) {
        return contact.peerIndex == peerIndex && std::max(earliest, contact.open) < std::min(expiry, contact.close);
    });
}

std::optional<BundleUdpCla::Candidate> BundleUdpCla::findCandidate()
{
    const auto& records = agent->getForwardingRecords();
    for (auto offer = offers.begin(); offer != offers.end();) {
        if (!records.count(offer->first.first))
            offer = offers.erase(offer);
        else
            ++offer;
    }
    for (auto *markers : {&submissions, &refusals}) {
        for (auto marker = markers->begin(); marker != markers->end();) {
            if (records.find(marker->first) == records.end())
                marker = markers->erase(marker);
            else
                ++marker;
        }
    }
    std::optional<Candidate> best;
    const auto order = [&](const Candidate& item) {
        return std::tuple(item.readyTime, item.admissionTime, item.identity, !item.direct, contacts[item.contactIndex].peerIndex);
    };
    for (const auto& [identity, record] : records) {
        auto route = routes.find(record.destination);
        if (!spray && !blindReplication && route == routes.end()) {
            if (deleteOnNoKnownRoute && record.routingDeletionExpiry)
                return Candidate{identity, record.admissionTime, 0, simTime(), false, BundleStatusReason::NO_KNOWN_ROUTE};
            continue;
        }
        // A UDP submission leaves the transfer outcome unknown. A local size or age refusal has a different cause.
        if (deleteOnNoTimelyContact && record.routingDeletionExpiry && !record.udpAttempted && route != routes.end() &&
            !hasTimelyContact(route->second, *record.routingDeletionExpiry))
            return Candidate{identity, record.admissionTime, 0, simTime(), false, BundleStatusReason::NO_TIMELY_CONTACT};
        if (!nextAllowed)
            continue;
        const auto earliest = std::max(*nextAllowed, simTime());
        for (size_t i = 0; i < contacts.size(); ++i) {
            const auto& contact = contacts[i];
            const auto readyTime = std::max(earliest, contact.open);
            if (readyTime >= contact.close || refusals.count({identity, i}))
                continue;
            const bool direct = spray && BundleEncoding::isSameNode(record.destination, peers[contact.peerIndex].node);
            if (spray) {
                if (readyTime >= record.creditExpiry)
                    continue;
                const auto offer = offers.find({identity, contact.peerIndex});
                if (offer == offers.end() ? (offers.size() >= sprayCapacity || record.credits < (direct ? 1 : 2)) :
                                           (offer->second.acknowledged || offer->second.attempts >= sprayAttempts))
                    continue;
            }
            else if ((!blindReplication && contact.peerIndex != route->second) || submissions.count({identity, i}))
                continue;
            Candidate candidate{identity, record.admissionTime, i, readyTime, direct};
            if (!best || order(candidate) < order(*best))
                best = std::move(candidate);
        }
    }
    return best;
}

std::optional<BundleUdpCla::ScheduledCandidate> BundleUdpCla::findScheduledCandidate()
{
    if (!socket || !nextAllowed)
        return std::nullopt;
    for (const auto& contact : scheduledPlan)
        if (contact.close <= simTime())
            scheduledCursors.erase(contact.id);
    const auto& records = agent->getForwardingRecords();
    std::optional<ScheduledCandidate> best;
    for (const auto& [identity, record] : records) {
        const auto snapshot = agent->getScheduledSnapshot(identity);
        if (!snapshot || snapshot->wireBytes > maxBundleBytes)
            continue;
        std::set<std::string> firstContacts;
        for (const auto& contact : scheduledPlan) {
            if (contact.from != scheduledLocalNode)
                continue;
            const auto peer = std::find_if(peers.begin(), peers.end(), [&](const Peer& item) { return item.node == contact.to; });
            if (peer != peers.end() && BundleContactRouting::fitsPeer(snapshot->wireBytes, maxBundleBytes, peer->pathMtu))
                firstContacts.insert(contact.id);
        }
        const auto route = BundleContactRouting::route(scheduledPlan, scheduledLocalNode, snapshot->destination,
            simTime(), snapshot->expiry, snapshot->wireBytes + IPV4_UDP_HEADER_BYTES,
            scheduledCursors, nextAllowed, firstContacts);
        if (!route)
            continue;
        const auto contact = std::find_if(scheduledPlan.begin(), scheduledPlan.end(), [&](const auto& item) {
            return item.id == route->firstContactId;
        });
        ASSERT(contact != scheduledPlan.end());
        const auto peer = std::find_if(peers.begin(), peers.end(), [&](const Peer& item) { return item.node == contact->to; });
        ASSERT(peer != peers.end());
        ScheduledCandidate candidate{identity, record.admissionTime, static_cast<size_t>(peer - peers.begin()),
                                     snapshot->wireBytes, *route};
        if (!best || std::tie(candidate.route.start, candidate.admissionTime, candidate.identity) <
                     std::tie(best->route.start, best->admissionTime, best->identity))
            best = std::move(candidate);
    }
    return best;
}

void BundleUdpCla::scheduleContact()
{
    // A temporary BPA outage must not erase the CLA's per-contact
    // submission markers, or restart could replay an entire open contact.
    if (agent->isStoreOffline()) {
        cancelEvent(contactTimer);
        return;
    }
    if (scheduledRouting) {
        const auto candidate = findScheduledCandidate();
        if (candidate) {
            if (!contactTimer->isScheduled() || contactTimer->getArrivalTime() != candidate->route.start)
                rescheduleAt(candidate->route.start, contactTimer);
        }
        else
            cancelEvent(contactTimer);
        return;
    }
    if (auto candidate = findCandidate()) {
        if (!contactTimer->isScheduled() || contactTimer->getArrivalTime() != candidate->readyTime)
            rescheduleAt(candidate->readyTime, contactTimer);
    }
    else
        cancelEvent(contactTimer);
}

void BundleUdpCla::serviceContact()
{
    if (scheduledRouting) {
        serviceScheduledContact();
        return;
    }
    while (auto candidate = findCandidate()) {
        if (candidate->readyTime > simTime())
            break;
        if (candidate->routingFailure) {
            agent->deleteRoutingFailure(candidate->identity, *candidate->routingFailure);
            continue;
        }
        const auto& peer = peers[contacts[candidate->contactIndex].peerIndex];
        if (deleteOnNoTimelyContact)
            agent->markUdpAttempt(candidate->identity);
        const auto data = agent->prepareForwardingData(candidate->identity);
        const auto limit = std::min(maxBundleBytes, peer.pathMtu - IPV4_UDP_HEADER_BYTES);
        const Marker marker{candidate->identity, candidate->contactIndex};
        if (!data) {
            refusals.insert(marker);
            ++refusedAge;
            agent->recordUdpDisposition(false);
            continue;
        }
        const auto wireBytes = data->getByteArraySize() + (spray ? CREDIT_HEADER_BYTES : 0);
        if (wireBytes > limit) {
            refusals.insert(marker);
            ++refusedSize;
            agent->recordUdpDisposition(false);
            continue;
        }
        submittedBytes += wireBytes;
        if (spray)
            submitCreditOffer(*candidate, data);
        else {
            auto packet = new Packet("bundle", data);
            sendDatagram(packet, peer, true);
            submissions.insert(marker);
        }
        ++submitted;
        agent->recordUdpDisposition(true);
        if (pacing > SimTime::getMaxTime() - simTime())
            nextAllowed.reset();
        else
            nextAllowed = simTime() + pacing;
        break;
    }
    scheduleContact();
}

void BundleUdpCla::serviceScheduledContact()
{
    const auto candidate = findScheduledCandidate();
    if (!candidate || candidate->route.start != simTime()) {
        scheduleContact();
        return;
    }
    const auto data = agent->prepareForwardingData(candidate->identity);
    if (!data || data->getByteArraySize() != candidate->wireBytes)
        throw cRuntimeError("Scheduled forwarding wire changed during preparation");
    const auto peer = peers.at(candidate->peerIndex);
    if (!BundleContactRouting::fitsPeer(candidate->wireBytes, maxBundleBytes, peer.pathMtu))
        throw cRuntimeError("Scheduled forwarding size changed during service");
    auto packet = new Packet("bundle", data);
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    std::unique_ptr<Packet> observation(hasListeners(bundleSubmittedSignal) ? packet->dup() : nullptr);
    socket->sendTo(packet, peer.address, peer.port);
    agent->markUdpAttempt(candidate->identity);
    scheduledCursors[candidate->route.firstContactId] = candidate->route.finish;
    if (pacing > SimTime::getMaxTime() - simTime())
        nextAllowed.reset();
    else
        nextAllowed = simTime() + pacing;
    ++submitted;
    submittedBytes += candidate->wireBytes;
    agent->recordUdpDisposition(true);
    scheduleContact();
    if (observation) {
        BundleScheduledSubmission details(candidate->route);
        emit(bundleSubmittedSignal, observation.get(), &details);
    }
}

void BundleUdpCla::sendDatagram(Packet *packet, const Peer& peer, bool submittedBundle)
{
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    if (submittedBundle)
        emit(bundleSubmittedSignal, packet);
    socket->sendTo(packet, peer.address, peer.port);
}

void BundleUdpCla::submitCreditOffer(const Candidate& candidate, const Ptr<const BytesChunk>& data)
{
    const auto peerIndex = contacts[candidate.contactIndex].peerIndex;
    const Marker key{candidate.identity, peerIndex};
    auto it = offers.find(key);
    if (it == offers.end()) {
        if (nextOfferSequence == UINT64_MAX)
            throw cRuntimeError("Spray-and-Wait offer sequence exhausted");
        const auto& record = agent->getForwardingRecords().at(candidate.identity);
        const auto credits = static_cast<uint16_t>(candidate.direct ? 1 : record.credits / 2);
        it = offers.emplace(key, Offer{nextOfferSequence++, credits, record.creditExpiry}).first;
        agent->debitCredits(candidate.identity, credits);
        debited += credits;
    }
    auto& offer = it->second;
    ++offer.attempts;
    auto wire = creditHeader(CREDIT_OFFER, offer.credits, offer.sequence, offer.expires, data->getByteArraySize());
    wire.insert(wire.end(), data->getBytes().begin(), data->getBytes().end());
    auto packet = new Packet("bundle credit offer", makeShared<BytesChunk>(wire));
    sendDatagram(packet, peers[peerIndex], true);
}

void BundleUdpCla::receiveCreditDatagram(size_t peer, const std::vector<uint8_t>& wire)
{
    if (wire.size() < CREDIT_HEADER_BYTES || wire[0] != 1) {
        ++refusedOffers;
        return;
    }
    const auto kind = wire[1];
    const auto credits = static_cast<uint16_t>(readNetworkUnsigned(wire, 2, 2));
    const auto sequence = readNetworkUnsigned(wire, 4, 8);
    const auto rawExpiry = readNetworkUnsigned(wire, 12, 8);
    const auto payload = readNetworkUnsigned(wire, 20, 4);
    if (!credits || !sequence || rawExpiry <= static_cast<uint64_t>(simTime().raw()) ||
        rawExpiry > static_cast<uint64_t>(SimTime::getMaxTime().raw()) || payload != wire.size() - CREDIT_HEADER_BYTES) {
        ++refusedOffers;
        return;
    }
    const auto expires = SimTime::fromRaw(rawExpiry);
    if (kind == CREDIT_ACK && payload == 0) {
        for (auto& [key, offer] : offers) {
            if (key.second == peer && offer.sequence == sequence && offer.credits == credits &&
                offer.expires == expires && !offer.acknowledged) {
                offer.acknowledged = true;
                ++offerAcknowledgments;
                scheduleContact();
                return;
            }
        }
        return;
    }
    if (kind != CREDIT_OFFER || payload == 0) {
        ++refusedOffers;
        return;
    }
    for (auto it = admissions.begin(); it != admissions.end();) {
        if (it->second.expires <= simTime())
            it = admissions.erase(it);
        else
            ++it;
    }
    const auto key = std::make_pair(peer, sequence);
    const auto previous = admissions.find(key);
    if (previous != admissions.end()) {
        if (previous->second.envelope != wire) {
            ++refusedOffers;
            return;
        }
        ++offerReplays;
    }
    else {
        if (admissions.size() >= sprayCapacity) {
            ++refusedOffers;
            return;
        }
        const auto entry = admissions.emplace(key, Admission{expires, wire}).first;
        const auto effective = agent->admitCreditOffer({wire.begin() + CREDIT_HEADER_BYTES, wire.end()}, credits, expires);
        if (!effective) {
            admissions.erase(entry);
            ++refusedOffers;
            return;
        }
        entry->second.expires = *effective;
        granted += credits;
    }
    auto acknowledgment = creditHeader(CREDIT_ACK, credits, sequence, expires, 0);
    sendDatagram(new Packet("bundle credit acceptance", makeShared<BytesChunk>(acknowledgment)), peers[peer]);
}

void BundleUdpCla::handleMessageWhenUp(cMessage *msg)
{
    if (msg == contactTimer)
        serviceContact();
    else if (socket && socket->belongsToSocket(msg))
        socket->processMessage(msg);
    else
        delete msg;
}

void BundleUdpCla::handleMessageWhenDown(cMessage *msg)
{
    delete msg;
}

void BundleUdpCla::socketDataArrived(UdpSocket *, Packet *packet)
{
    std::unique_ptr<Packet> owner(packet);
    const auto address = packet->findTag<L3AddressInd>();
    const auto port = packet->findTag<L4PortInd>();
    const auto peer = std::find_if(peers.begin(), peers.end(), [&](const Peer& item) {
        return address && port && address->getSrcAddress() == item.address && port->getSrcPort() == item.port;
    });
    if (peer == peers.end() || (waypointNextPeer && &*peer == &peers[*waypointNextPeer])) {
        ++refusedTuple;
        return;
    }
    if (packet->getDataLength().get<b>() % 8 || packet->getByteLength() > maxBundleBytes) {
        ++refusedIngressSize;
        return;
    }
    ++received;
    emit(bundleReceivedSignal, packet);
    if (spray) {
        if (packet->hasBitError()) {
            ++refusedOffers;
            return;
        }
        Ptr<const BytesChunk> data;
        try {
            data = packet->peekDataAsBytes();
        }
        catch (const cRuntimeError&) {
            ++refusedOffers;
            return;
        }
        receiveCreditDatagram(peer - peers.begin(), data->getBytes());
    }
    else
        send(owner.release(), "bundleOut");
}

void BundleUdpCla::socketErrorArrived(UdpSocket *, Indication *indication)
{
    ++socketErrors;
    delete indication;
}

void BundleUdpCla::finish()
{
    recordScalar("submitted", submitted);
    recordScalar("submittedBytes", submittedBytes);
    recordScalar("refusedSize", refusedSize);
    if (refusedAge != 0)
        recordScalar("refusedAge", refusedAge);
    recordScalar("refusedTuple", refusedTuple);
    recordScalar("refusedIngressSize", refusedIngressSize);
    recordScalar("received", received);
    recordScalar("socketErrors", socketErrors);
    if (scheduledRouting)
        recordScalar("submissionMarkers", agent->countUdpAttemptedRecords());
    else
        recordScalar("submissionMarkers", submissions.size());
    recordScalar("refusalMarkers", refusals.size());
    if (spray) {
        recordScalar("creditsDebited", debited);
        recordScalar("creditsGranted", granted);
        recordScalar("offerReplays", offerReplays);
        recordScalar("offerAcknowledgments", offerAcknowledgments);
        recordScalar("refusedOffers", refusedOffers);
    }
}

} // namespace inet::dtn
