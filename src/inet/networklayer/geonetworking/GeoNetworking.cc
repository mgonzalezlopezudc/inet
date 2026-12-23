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
#include "inet/linklayer/common/TransmissionDeadlineReq_m.h"
#include "inet/linklayer/common/UserPriorityTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"
#include "inet/physicallayer/wireless/common/antenna/IsotropicAntenna.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/FlatTransmitterBase.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet {

namespace {

// ETSI TS 103 836-4-1 V2.2.1, Table 6 and Annex B.
constexpr int lifetimeBasesInMs[] = {50, 1000, 10000, 100000};
constexpr int maxLifetimeSeconds = 600;
constexpr int defaultLifetimeSeconds = 60;
constexpr unsigned int mobileFlag = 0x80;
constexpr unsigned int storeCarryForwardFlag = 0x80;

}

Define_Module(GeoNetworking);

const Protocol GeoNetworking::protocol("geonetworking", "ETSI GeoNetworking", Protocol::NetworkLayer);
const simsignal_t GeoNetworking::globalChannelBusyRatioSignal = registerSignal("globalChannelBusyRatio");
const simsignal_t GeoNetworking::geoBroadcastAreaMatchedSignal = registerSignal("geoBroadcastAreaMatched");
const simsignal_t GeoNetworking::receivedPacketDataRateSignal = registerSignal("receivedPacketDataRate");
const simsignal_t GeoNetworking::geoBroadcastForwardedSignal = registerSignal("geoBroadcastForwarded");

ProtocolGroup *GeoNetworking::getNextHeaderProtocolGroup()
{
    static int handle = cSimulationOrSharedDataManager::registerSharedVariableName("inet::GeoNetworking::nextHeader");
    static const ProtocolGroup::Protocols protocols = {{GEO_NETWORKING_IPV6, &Protocol::ipv6}};
    return &getSimulationOrSharedDataManager()->getSharedVariable<ProtocolGroup>(handle, "GeoNetworking next header", protocols);
}

GeoNetworking::~GeoNetworking()
{
    cancelAndDelete(beaconTimer);
    cancelAndDelete(bufferTimer);
    cancelAndDelete(congestionTimer);
    if (busyRatioSource)
        busyRatioSource->unsubscribe("localChannelBusyRatio", this);
    for (const auto& entry : forwardingBuffer)
        delete entry.packet;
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
        maxAreaKm2 = par("maxAreaKm2");
        maxPacketDataRate = par("maxPacketDataRate");
        maxBufferLength = B(par("maxForwardingBufferBytes").intValue());
        if (stationType < 0 || stationType > 31 || beaconInterval <= SIMTIME_ZERO || beaconJitter < SIMTIME_ZERO || locationLifetime <= SIMTIME_ZERO)
            throw cRuntimeError("Invalid GeoNetworking station type or timer configuration");
        if (!(maxAreaKm2 > 0) || !(maxPacketDataRate > 0) || maxBufferLength <= B(0))
            throw cRuntimeError("Invalid GeoNetworking area, packet-rate, or forwarding-buffer limit");
        // Auto-address configuration fixes the MID to the MAC address. The
        // manual-configuration and reserved bits are zero (8.2 and 10.2.1.2).
        addressControl = stationType << 10;
        beaconTimer = new cMessage("beacon");
        bufferTimer = new cMessage("broadcastForwardingBuffer");
        congestionTimer = new cMessage("globalChannelBusyRatio");
        WATCH_EXPR("numLocationEntries", locationEntries.size());
        WATCH_EXPR("numNeighbors", std::count_if(locationEntries.begin(), locationEntries.end(),
                [this](const auto& entry) { return hasNeighbor(entry.first); }));
        WATCH_EXPR("numBufferedBroadcasts", forwardingBuffer.size());
        WATCH_EXPR("bufferedBytes", bufferedLength.get<B>());
        WATCH_EXPR("nextBeacon", beaconTimer->isScheduled() ? beaconTimer->getArrivalTime().str() : "unscheduled");
        WATCH_EXPR("localBusyRatio", localBusyRatio);
        WATCH_EXPR("oneHopBusyRatio", oneHopBusyRatio);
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
    else if (stage == INITSTAGE_LAST) {
        if (!par("localBusyRatioModule").stdstringValue().empty()) {
            busyRatioSource = getModuleFromPar<cModule>(par("localBusyRatioModule"), this);
            busyRatioSource->subscribe("localChannelBusyRatio", this);
        }
        if (!par("radioModule").stdstringValue().empty()) {
            const auto radio = getModuleFromPar<physicallayer::IRadio>(par("radioModule"), this);
            if (!dynamic_cast<const physicallayer::IsotropicAntenna *>(radio->getAntenna()))
                throw cRuntimeError("GeoNetworking congestion reporting requires an isotropic antenna");
            transmitter = check_and_cast<const physicallayer::FlatTransmitterBase *>(radio->getTransmitter());
        }
        handleParameterChange(nullptr);
    }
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
    if (congestionTimer && (!parameterName || !strcmp(parameterName, "congestionEnabled")))
        setCongestionEnabled(par("congestionEnabled"));
}

void GeoNetworking::handleMessage(cMessage *message)
{
    if (message == beaconTimer)
        sendBeacon();
    else if (message == bufferTimer)
        updateForwardingBuffer();
    else if (message == congestionTimer)
        updateGlobalBusyRatio();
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
    else if (request && request->getGeoBroadcast()) {
        const auto& area = request->getDestination();
        if (!isValidArea(area) || request->getHopLimit() == 0) {
            dropReceivedPacket(packet, FORWARDING_DISABLED);
            return;
        }
        const uint8_t encodedTrafficClass = trafficClass | (request->getStoreCarryForward() ? storeCarryForwardFlag : 0);
        addHeaders(packet, GEO_NETWORKING_GEOBROADCAST, nextHeader, encodedTrafficClass, encodedLifetime, &area, request->getHopLimit());
        forwardGeoBroadcast(packet, address);
    }
    else {
        addHeaders(packet, GEO_NETWORKING_TOPOLOGICAL_BROADCAST, nextHeader, trafficClass, encodedLifetime);
        // ETSI TS 103 836-4-1 V2.2.1, 10.3.10.2. SHB announces the position.
        scheduleNextBeacon(false);
        transmit(packet, MacAddress::BROADCAST_ADDRESS, trafficClass);
    }
}

void GeoNetworking::addHeaders(Packet *packet, GeoNetworkingHeaderType type, GeoNetworkingNextHeader nextHeader,
        uint8_t trafficClass, uint8_t encodedLifetime, const GeoNetworkingArea *area, uint8_t hopLimit)
{
    auto payloadLength = packet->getDataLength().get<B>();
    if (type == GEO_NETWORKING_BEACON) {
        auto beacon = makeShared<GeoNetworkingBeaconHeader>();
        beacon->setSourcePosition(getLocalPosition());
        packet->insertAtFront(beacon);
    }
    else if (type == GEO_NETWORKING_GEOBROADCAST) {
        auto gbc = makeShared<GeoNetworkingGbcHeader>();
        gbc->setSequenceNumber(nextSequenceNumber++);
        gbc->setSourcePosition(getLocalPosition());
        gbc->setLatitude(area->latitude);
        gbc->setLongitude(area->longitude);
        gbc->setDistanceA(area->distanceA);
        gbc->setDistanceB(area->distanceB);
        gbc->setAngle(area->angle);
        packet->insertAtFront(gbc);
    }
    else {
        auto shb = makeShared<GeoNetworkingShbHeader>();
        shb->setSourcePosition(getLocalPosition());
        if (congestionEnabled)
            shb->setMediaDependentData(encodeCongestionReport());
        packet->insertAtFront(shb);
    }
    auto common = makeShared<GeoNetworkingCommonHeader>();
    common->setNextHeader(nextHeader);
    common->setHeaderType(type);
    if (area)
        common->setHeaderSubtype(area->shape);
    common->setTrafficClass(trafficClass);
    common->setFlags(mobile ? mobileFlag : 0);
    common->setPayloadLength(payloadLength);
    common->setMaximumHopLimit(hopLimit);
    packet->insertAtFront(common);
    auto basic = makeShared<GeoNetworkingBasicHeader>();
    basic->setLifetime(encodedLifetime);
    basic->setRemainingHopLimit(hopLimit);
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
    // The Basic Header reflects any time already spent in the GeoNetworking buffer.
    const auto lifetime = decodeLifetime(packet->peekAtFront<GeoNetworkingBasicHeader>()->getLifetime());
    packet->addTagIfAbsent<TransmissionDeadlineReq>()->setDeadline(simTime() + lifetime);
    EV_DETAIL << "Submitted " << packet->getName() << " treeId=" << packet->getTreeId()
              << " to MAC destination=" << destination << " trafficClass=" << (trafficClass & 0x3f)
              << " expires at " << simTime() + lifetime << " s\n";
    send(packet, "lowerLayerOut");
}

void GeoNetworking::processReceivedPacket(Packet *packet)
{
    const B length = packet->getDataLength();
    if (packet->hasBitError() || packet->getDataLength() < B(12)) {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    auto basic = packet->popAtFront<GeoNetworkingBasicHeader>(B(4), Chunk::PF_ALLOW_INCORRECT);
    auto common = packet->popAtFront<GeoNetworkingCommonHeader>(B(8), Chunk::PF_ALLOW_INCORRECT);
    if (!basic->isCorrect() || !common->isCorrect() || basic->getVersion() != 1 || basic->getNextHeader() != 1 ||
        basic->getRemainingHopLimit() == 0 || basic->getRemainingHopLimit() > common->getMaximumHopLimit() ||
        common->getNextHeader() > GEO_NETWORKING_IPV6 || (common->getTrafficClass() & 0x3f) > 3)
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    if (decodeLifetime(basic->getLifetime()) <= SIMTIME_ZERO) {
        dropReceivedPacket(packet, LIFETIME_EXPIRED);
        return;
    }
    const auto mac = packet->findTag<MacAddressInd>();
    if (common->getHeaderType() == GEO_NETWORKING_GEOBROADCAST && mac) {
        receiveGeoBroadcast(packet, basic, common, mac->getSrcAddress(), length);
        return;
    }
    const bool beacon = common->getHeaderType() == GEO_NETWORKING_BEACON;
    const bool shb = common->getHeaderType() == GEO_NETWORKING_TOPOLOGICAL_BROADCAST && common->getHeaderSubtype() == 0;
    const auto extendedLength = B(beacon ? 24 : 28);
    if ((!beacon && !shb) || (beacon && (common->getHeaderSubtype() != 0 || common->getPayloadLength() != 0)) ||
        basic->getRemainingHopLimit() != 1 || common->getMaximumHopLimit() != 1 ||
        packet->getDataLength() < extendedLength + B(common->getPayloadLength()))
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    const auto lifetime = decodeLifetime(basic->getLifetime());
    const auto shbHeader = shb ? packet->popAtFront<GeoNetworkingShbHeader>(extendedLength) : nullptr;
    const auto source = beacon ? packet->popAtFront<GeoNetworkingBeaconHeader>(extendedLength)->getSourcePosition() : shbHeader->getSourcePosition();
    if (source.address.isUnspecified() || source.address.isMulticast() || source.address == address ||
        (mac && mac->getSrcAddress() != source.address))
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    removeExpiredLocations();
    const bool updated = updateNeighbor(source);
    if (congestionEnabled && updated && mac && shbHeader && shbHeader->getMediaDependentData() != 0)
        storeCongestionReport(*packet, source, shbHeader->getMediaDependentData());
    recordReceivedData(source.address, length);
    updateForwardingBuffer();
    if (shb)
        deliver(packet, *common, lifetime, source);
    else
        delete packet;
}

void GeoNetworking::deliver(Packet *packet, const GeoNetworkingCommonHeader& common, simtime_t lifetime,
        const GeoNetworkingLongPositionVector& source, const GeoNetworkingArea *area, uint8_t hopLimit)
{
    packet->setBackOffset(packet->getFrontOffset() + B(common.getPayloadLength()));
    auto indication = packet->addTagIfAbsent<GeoNetworkingInd>();
    indication->setNextHeader(static_cast<GeoNetworkingNextHeader>(common.getNextHeader()));
    indication->setTrafficClass(common.getTrafficClass());
    indication->setRemainingLifetime(lifetime);
    indication->setSourcePosition(source);
    if (area) {
        indication->setGeoBroadcast(true);
        indication->setDestination(*area);
        indication->setRemainingHopLimit(hopLimit);
    }
    packet->removeTagIfPresent<DispatchProtocolReq>();
    EV_DETAIL << "Delivered " << (area ? "GeoBroadcast" : "SHB") << " treeId=" << packet->getTreeId()
              << " source=" << source.address << " to upper layer\n";
    emit(packetSentToUpperSignal, packet);
    send(packet, "upperLayerOut");
}

bool GeoNetworking::updateNeighbor(const GeoNetworkingLongPositionVector& source)
{
    auto& entry = locationEntries[source.address];
    // ETSI TS 103 836-4-1 V2.2.1, 10.3.10.3. A direct announcement
    // establishes neighbor presence independently of position-vector freshness.
    entry.neighborExpiry = simTime() + neighborLifetime;
    if (entry.position.address.isUnspecified() || isNewerTimestamp(source.timestamp, entry.position.timestamp)) {
        entry.position = source;
        entry.locationExpiry = simTime() + locationLifetime;
        return true;
    }
    return false;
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
    return it != locationEntries.end() && it->second.locationExpiry > simTime() && !it->second.position.address.isUnspecified() ?
        &it->second.position : nullptr;
}

void GeoNetworking::dropReceivedPacket(Packet *packet, PacketDropReason reason)
{
    EV_DETAIL << "Dropped " << packet->getName() << " treeId=" << packet->getTreeId()
              << " reason=" << cEnum::get("inet::PacketDropReason")->getStringFor(reason) << "\n";
    PacketDropDetails details;
    details.setReason(reason);
    emit(packetDroppedSignal, packet, &details);
    delete packet;
}

} // namespace inet
