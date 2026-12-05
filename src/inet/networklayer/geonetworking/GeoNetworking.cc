//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworking.h"

#include <algorithm>
#include <cmath>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/linklayer/common/UserPriorityTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

namespace {

// ETSI TS 103 836-4-1 V2.2.1, Table 6 and Annex B.
constexpr int lifetimeBasesInMs[] = {50, 1000, 10000, 100000};
constexpr int maxSduBytes = 1398;
constexpr int maxLifetimeSeconds = 600;
constexpr int defaultLifetimeSeconds = 60;
constexpr unsigned int mobileFlag = 0x80;

}

Define_Module(GeoNetworking);

const Protocol GeoNetworking::protocol("geonetworking", "ETSI GeoNetworking", Protocol::NetworkLayer);

ProtocolGroup *GeoNetworking::getNextHeaderProtocolGroup()
{
    static int handle = cSimulationOrSharedDataManager::registerSharedVariableName("inet::GeoNetworking::nextHeader");
    static const ProtocolGroup::Protocols protocols = {{GEO_NETWORKING_IPV6, &Protocol::ipv6}};
    return &getSimulationOrSharedDataManager()->getSharedVariable<ProtocolGroup>(handle, "GeoNetworking next header", protocols);
}

GeoNetworking::~GeoNetworking()
{
    cancelAndDelete(beaconTimer);
}

uint8_t GeoNetworking::encodeLifetime(simtime_t lifetime)
{
    uint8_t encoded = 0;
    int64_t best = 0;
    const auto milliseconds = lifetime.inUnit(SIMTIME_MS);
    for (int base = 0; base < 4; ++base) {
        const auto multiplier = std::min(int64_t(63), milliseconds / lifetimeBasesInMs[base]);
        const auto represented = multiplier * lifetimeBasesInMs[base];
        if (represented > best) {
            encoded = multiplier * 4 + base;
            best = represented;
        }
    }
    return encoded;
}

simtime_t GeoNetworking::decodeLifetime(uint8_t lifetime)
{
    return SimTime((lifetime >> 2) * lifetimeBasesInMs[lifetime & 3], SIMTIME_MS);
}

bool GeoNetworking::isNewerTimestamp(uint32_t candidate, uint32_t previous)
{
    // ETSI TS 103 836-4-1 V2.2.1, Annex C. An exact half-period is unordered.
    const uint32_t distance = candidate - previous;
    return distance != 0 && distance < (uint32_t(1) << 31);
}

void GeoNetworking::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        networkInterface = getModuleFromPar<NetworkInterface>(par("interfaceModule"), this);
        const auto stationType = par("stationType").intValue();
        mobile = par("mobile");
        beaconInterval = par("beaconInterval");
        beaconJitter = par("beaconJitter");
        neighborLifetime = beaconInterval + beaconJitter;
        locationLifetime = par("locationLifetime");
        if (stationType < 0 || stationType > 31 || beaconInterval <= SIMTIME_ZERO || beaconJitter < SIMTIME_ZERO || locationLifetime <= SIMTIME_ZERO)
            throw cRuntimeError("Invalid GeoNetworking station type or timer configuration");
        // Auto-address configuration fixes the MID to the MAC address. The
        // manual-configuration and reserved bits are zero (8.2 and 10.2.1.2).
        addressControl = stationType << 10;
        beaconTimer = new cMessage("beacon");
        auto group = ProtocolGroup::getEthertypeProtocolGroup();
        if (const auto existing = group->findProtocol(etherType)) {
            if (existing != &protocol)
                throw cRuntimeError("GeoNetworking EtherType 0x8947 is already in use");
        }
        else
            group->addProtocol(etherType, &protocol);
    }
    else if (stage == INITSTAGE_NETWORK_LAYER) {
        address = networkInterface->getMacAddress();
        if (address.isUnspecified() || address.isMulticast())
            throw cRuntimeError("GeoNetworking requires a fixed individual interface address");
        registerProtocol(protocol, gate("lowerLayerOut"), gate("lowerLayerIn"));
    }
    else if (stage == INITSTAGE_LAST)
        handleParameterChange("beaconEnabled");
}

void GeoNetworking::handleParameterChange(const char *parameterName)
{
    if (beaconTimer && (!parameterName || !strcmp(parameterName, "beaconEnabled"))) {
        beaconEnabled = par("beaconEnabled");
        if (!beaconEnabled)
            cancelEvent(beaconTimer);
        else if (!beaconTimer->isScheduled())
            scheduleNextBeacon(true);
    }
}

void GeoNetworking::handleMessage(cMessage *message)
{
    if (message == beaconTimer)
        sendBeacon();
    else if (message->arrivedOn("upperLayerIn"))
        processRequest(check_and_cast<Packet *>(message));
    else if (message->arrivedOn("lowerLayerIn"))
        processReceivedPacket(check_and_cast<Packet *>(message));
    else
        throw cRuntimeError("Unexpected message at the GeoNetworking router");
}

GeoNetworkingLongPositionVector GeoNetworking::getLocalPosition() const
{
    const auto sample = position->sample();
    GeoNetworkingLongPositionVector vector;
    vector.addressControl = addressControl;
    vector.address = address;
    vector.timestamp = static_cast<uint32_t>(sample.timestamp);
    vector.latitude = std::lround(1e7 * sample.geographicPosition.latitude.get<deg>());
    vector.longitude = std::lround(1e7 * sample.geographicPosition.longitude.get<deg>());
    vector.accurate = true; // Position comes from the simulation mobility model.
    vector.speed = std::lround(std::min(163.83, sample.speed) * 100);
    vector.heading = std::lround(sample.heading * 10) % 3600;
    return vector;
}

void GeoNetworking::scheduleNextBeacon(bool initial)
{
    if (beaconEnabled) {
        // ETSI TS 103 836-4-1 V2.2.1, 10.2.3 and 10.3.6. Randomize
        // startup and each later interval using the router's assigned RNG.
        const auto jitter = beaconJitter > SIMTIME_ZERO ? SimTime(uniform(0, beaconJitter.dbl())) : SIMTIME_ZERO;
        rescheduleAfter((initial ? SIMTIME_ZERO : beaconInterval) + jitter, beaconTimer);
    }
}

void GeoNetworking::sendBeacon()
{
    removeExpiredLocations();
    auto packet = new Packet("GeoNetworkingBeacon");
    addHeaders(packet, GEO_NETWORKING_BEACON, GEO_NETWORKING_ANY, 0, encodeLifetime(SimTime(defaultLifetimeSeconds)));
    scheduleNextBeacon(false);
    transmit(packet, MacAddress::BROADCAST_ADDRESS, 0);
}

void GeoNetworking::processRequest(Packet *packet)
{
    const auto request = packet->findTag<GeoNetworkingReq>();
    const auto nextHeader = request ? request->getNextHeader() : GEO_NETWORKING_ANY;
    const auto trafficClass = request ? request->getTrafficClass() : 0;
    const auto lifetime = request ? request->getLifetime() : SimTime(defaultLifetimeSeconds);
    const auto encodedLifetime = encodeLifetime(std::min(lifetime, SimTime(maxLifetimeSeconds)));
    if (packet->getDataLength().get<b>() % 8 != 0)
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
    else if (packet->getDataLength() > B(maxSduBytes))
        dropReceivedPacket(packet, PACKET_TOO_BIG);
    else if (encodedLifetime == 0)
        dropReceivedPacket(packet, LIFETIME_EXPIRED);
    else if (trafficClass > 3 || nextHeader < GEO_NETWORKING_ANY || nextHeader > GEO_NETWORKING_IPV6)
        dropReceivedPacket(packet, NO_PROTOCOL_FOUND);
    else {
        addHeaders(packet, GEO_NETWORKING_TOPOLOGICAL_BROADCAST, nextHeader, trafficClass, encodedLifetime);
        // ETSI TS 103 836-4-1 V2.2.1, 10.3.10.2. SHB announces the position.
        scheduleNextBeacon(false);
        transmit(packet, MacAddress::BROADCAST_ADDRESS, trafficClass);
    }
}

void GeoNetworking::addHeaders(Packet *packet, GeoNetworkingHeaderType type, GeoNetworkingNextHeader nextHeader,
        uint8_t trafficClass, uint8_t encodedLifetime)
{
    auto payloadLength = packet->getDataLength().get<B>();
    if (type == GEO_NETWORKING_BEACON) {
        auto beacon = makeShared<GeoNetworkingBeaconHeader>();
        beacon->setSourcePosition(getLocalPosition());
        packet->insertAtFront(beacon);
    }
    else {
        auto shb = makeShared<GeoNetworkingShbHeader>();
        shb->setSourcePosition(getLocalPosition());
        packet->insertAtFront(shb);
    }
    auto common = makeShared<GeoNetworkingCommonHeader>();
    common->setNextHeader(nextHeader);
    common->setHeaderType(type);
    common->setTrafficClass(trafficClass);
    common->setFlags(mobile ? mobileFlag : 0);
    common->setPayloadLength(payloadLength);
    packet->insertAtFront(common);
    auto basic = makeShared<GeoNetworkingBasicHeader>();
    basic->setLifetime(encodedLifetime);
    packet->insertAtFront(basic);
}

void GeoNetworking::transmit(Packet *packet, const MacAddress& destination, uint8_t trafficClass)
{
    // ETSI TS 103 836-4-2 V2.1.1, 8, Table 4. Keep TC in the PDU and map to
    // the local EDCA TID only at access submission.
    constexpr int priorities[] = {7, 5, 3, 1};
    packet->removeTagIfPresent<GeoNetworkingReq>();
    packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&protocol);
    packet->addTagIfAbsent<MacAddressReq>()->setDestAddress(destination);
    packet->addTagIfAbsent<UserPriorityReq>()->setUserPriority(priorities[trafficClass & 0x3f]);
    send(packet, "lowerLayerOut");
}

void GeoNetworking::processReceivedPacket(Packet *packet)
{
    if (packet->hasBitError() || packet->getDataLength() < B(12)) {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    auto basic = packet->popAtFront<GeoNetworkingBasicHeader>(B(4), Chunk::PF_ALLOW_INCORRECT);
    auto common = packet->popAtFront<GeoNetworkingCommonHeader>(B(8), Chunk::PF_ALLOW_INCORRECT);
    const bool beacon = common->getHeaderType() == GEO_NETWORKING_BEACON;
    const bool shb = common->getHeaderType() == GEO_NETWORKING_TOPOLOGICAL_BROADCAST && common->getHeaderSubtype() == 0;
    const auto extendedLength = B(beacon ? 24 : 28);
    if (!basic->isCorrect() || !common->isCorrect() || basic->getVersion() != 1 || basic->getNextHeader() != 1 ||
        (!beacon && !shb) || (beacon && (common->getHeaderSubtype() != 0 || common->getPayloadLength() != 0)) ||
        basic->getRemainingHopLimit() != 1 || common->getMaximumHopLimit() != 1 || common->getNextHeader() > GEO_NETWORKING_IPV6 ||
        packet->getDataLength() < extendedLength + B(common->getPayloadLength()))
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    const auto lifetime = decodeLifetime(basic->getLifetime());
    if (lifetime <= SIMTIME_ZERO) {
        dropReceivedPacket(packet, LIFETIME_EXPIRED);
        return;
    }
    const auto source = beacon ? packet->popAtFront<GeoNetworkingBeaconHeader>(extendedLength)->getSourcePosition() :
        packet->popAtFront<GeoNetworkingShbHeader>(extendedLength)->getSourcePosition();
    const auto mac = packet->findTag<MacAddressInd>();
    if (source.address.isUnspecified() || source.address.isMulticast() || source.address == address ||
        (mac && mac->getSrcAddress() != source.address))
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    removeExpiredLocations();
    updateNeighbor(source);
    if (shb)
        deliver(packet, *common, lifetime, source);
    else
        delete packet;
}

void GeoNetworking::deliver(Packet *packet, const GeoNetworkingCommonHeader& common, simtime_t lifetime,
        const GeoNetworkingLongPositionVector& source)
{
    packet->setBackOffset(packet->getFrontOffset() + B(common.getPayloadLength()));
    auto indication = packet->addTagIfAbsent<GeoNetworkingInd>();
    indication->setNextHeader(static_cast<GeoNetworkingNextHeader>(common.getNextHeader()));
    indication->setTrafficClass(common.getTrafficClass());
    indication->setRemainingLifetime(lifetime);
    indication->setSourcePosition(source);
    packet->removeTagIfPresent<DispatchProtocolReq>();
    send(packet, "upperLayerOut");
}

void GeoNetworking::updateNeighbor(const GeoNetworkingLongPositionVector& source)
{
    const auto it = locationEntries.find(source.address);
    if (it == locationEntries.end() || isNewerTimestamp(source.timestamp, it->second.position.timestamp))
        locationEntries.insert_or_assign(source.address,
                LocationEntry{source, simTime() + locationLifetime, simTime() + neighborLifetime});
}

void GeoNetworking::removeExpiredLocations()
{
    for (auto it = locationEntries.begin(); it != locationEntries.end();) {
        if (it->second.locationExpiry <= simTime())
            it = locationEntries.erase(it);
        else
            ++it;
    }
}

bool GeoNetworking::hasNeighbor(const MacAddress& neighbor) const
{
    const auto it = locationEntries.find(neighbor);
    return it != locationEntries.end() && it->second.locationExpiry > simTime() && it->second.neighborExpiry > simTime();
}

const GeoNetworkingLongPositionVector *GeoNetworking::findLocation(const MacAddress& node) const
{
    const auto it = locationEntries.find(node);
    return it != locationEntries.end() && it->second.locationExpiry > simTime() ? &it->second.position : nullptr;
}

void GeoNetworking::dropReceivedPacket(Packet *packet, PacketDropReason reason)
{
    PacketDropDetails details;
    details.setReason(reason);
    emit(packetDroppedSignal, packet, &details);
    delete packet;
}

} // namespace inet
