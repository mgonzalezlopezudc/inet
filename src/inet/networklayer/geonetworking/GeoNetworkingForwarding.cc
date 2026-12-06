//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworking.h"

#include <algorithm>
#include <cmath>

#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

namespace {

constexpr unsigned int storeCarryForwardFlag = 0x80;
constexpr size_t duplicateListLength = 8; // ETSI TS 103 836-4-1 V2.2.1, Annex B.

GeoCoord geographicPosition(int32_t latitude, int32_t longitude)
{
    return GeoCoord(deg(latitude * 1e-7), deg(longitude * 1e-7), m(0));
}

double horizontalDistance(const Coord& a, const Coord& b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

} // namespace

bool GeoNetworking::isValidArea(const GeoNetworkingCircularArea& area) const
{
    // ETSI TS 103 836-4-1 V2.2.1, Annex B.3. Apply the same bound at source and relay.
    return area.radius > 0 && std::abs(int64_t(area.latitude)) <= 900000000 && std::abs(int64_t(area.longitude)) <= 1800000000 &&
        M_PI * double(area.radius) * area.radius <= maxAreaKm2 * 1e6;
}

bool GeoNetworking::isInsideArea(int32_t latitude, int32_t longitude, const GeoNetworkingCircularArea& area) const
{
    const auto center = position->toScene(geographicPosition(area.latitude, area.longitude));
    const auto target = position->toScene(geographicPosition(latitude, longitude));
    return horizontalDistance(center, target) <= area.radius;
}

MacAddress GeoNetworking::selectNextHop(const GeoNetworkingCircularArea& area, bool storeCarryForward) const
{
    const auto center = position->toScene(geographicPosition(area.latitude, area.longitude));
    const auto local = position->sample().scenePosition;
    auto distance = horizontalDistance(center, local);
    const bool inside = distance <= area.radius;
    MacAddress nextHop;
    bool neighborExists = false;
    for (const auto& [neighbor, entry] : locationEntries) {
        if (!hasNeighbor(neighbor))
            continue;
        neighborExists = true;
        if (!inside) {
            const auto candidate = position->toScene(geographicPosition(entry.position.latitude, entry.position.longitude));
            const auto candidateDistance = horizontalDistance(center, candidate);
            if (candidateDistance < distance) {
                nextHop = neighbor;
                distance = candidateDistance;
            }
        }
    }
    // ETSI TS 103 836-4-1 V2.2.1, 10.3.11 and Annexes D, E.2 and F.2.
    // SIMPLE uses broadcast in the area. GREEDY requires strictly positive progress.
    if ((inside && neighborExists) || (nextHop.isUnspecified() && !storeCarryForward))
        return MacAddress::BROADCAST_ADDRESS;
    return nextHop;
}

void GeoNetworking::recordReceivedData(const MacAddress& sender, B length)
{
    auto& entry = locationEntries[sender];
    if (entry.position.address.isUnspecified())
        entry.locationExpiry = simTime() + locationLifetime;
    if (entry.lastReception >= SIMTIME_ZERO) {
        // ETSI TS 103 836-4-1 V2.2.1, Annex B.2 with the Annex B default weight.
        const auto elapsed = std::max(SimTime::fromRaw(1), simTime() - entry.lastReception);
        const auto instantaneous = length.get<B>() / elapsed.dbl();
        entry.meanPacketDataRate = 0.9 * entry.meanPacketDataRate + 0.1 * instantaneous;
    }
    entry.lastReception = simTime();
}

bool GeoNetworking::exceedsPacketDataRate(const MacAddress& sender) const
{
    const auto it = locationEntries.find(sender);
    return it != locationEntries.end() && it->second.locationExpiry > simTime() && it->second.meanPacketDataRate > maxPacketDataRate;
}

void GeoNetworking::receiveGeoBroadcast(Packet *packet, const Ptr<const GeoNetworkingBasicHeader>& basic,
        const Ptr<const GeoNetworkingCommonHeader>& common, const MacAddress& sender, B length)
{
    if (common->getHeaderSubtype() != 0 || sender.isUnspecified() || sender.isMulticast() ||
        packet->getDataLength() < B(44) + B(common->getPayloadLength()))
    {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    const auto gbc = packet->popAtFront<GeoNetworkingGbcHeader>(B(44), Chunk::PF_ALLOW_INCORRECT);
    const auto& source = gbc->getSourcePosition();
    const auto& area = gbc->getArea();
    if (!gbc->isCorrect() || source.address.isUnspecified() || source.address.isMulticast()) {
        dropReceivedPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    if (source.address == address) {
        dropReceivedPacket(packet, DUPLICATE_DETECTED);
        return;
    }
    if (!isValidArea(area) || gbc->getDistanceB() != 0 || gbc->getAngle() != 0) {
        dropReceivedPacket(packet, FORWARDING_DISABLED);
        return;
    }
    removeExpiredLocations();
    auto& entry = locationEntries[source.address];
    // ETSI TS 103 836-4-1 V2.2.1, 10.3.11.3 and Annex A.2. The duplicate
    // list belongs to the source entry, irrespective of the link-layer sender.
    auto& sequences = entry.recentSequenceNumbers;
    if (std::find(sequences.begin(), sequences.end(), gbc->getSequenceNumber()) != sequences.end()) {
        dropReceivedPacket(packet, DUPLICATE_DETECTED);
        return;
    }
    sequences.push_back(gbc->getSequenceNumber());
    if (sequences.size() > duplicateListLength)
        sequences.pop_front();
    if (entry.position.address.isUnspecified() || isNewerTimestamp(source.timestamp, entry.position.timestamp)) {
        entry.position = source;
        entry.locationExpiry = simTime() + locationLifetime;
    }
    recordReceivedData(source.address, length);
    if (sender != source.address)
        recordReceivedData(sender, length);
    packet->setBackOffset(packet->getFrontOffset() + B(common->getPayloadLength()));
    const auto local = getLocalPosition();
    const bool inside = isInsideArea(local.latitude, local.longitude, area);
    if (inside)
        deliver(packet->dup(), *common, decodeLifetime(basic->getLifetime()), source, &area, basic->getRemainingHopLimit());
    const auto senderPosition = findLocation(sender);
    if (!inside && senderPosition && senderPosition->accurate && isInsideArea(senderPosition->latitude, senderPosition->longitude, area)) {
        dropReceivedPacket(packet, FORWARDING_DISABLED);
        return;
    }
    if (basic->getRemainingHopLimit() <= 1) {
        dropReceivedPacket(packet, HOP_LIMIT_REACHED);
        return;
    }
    auto forwarded = makeShared<GeoNetworkingBasicHeader>(*basic);
    forwarded->setRemainingHopLimit(basic->getRemainingHopLimit() - 1);
    packet->trim();
    packet->insertAtFront(gbc);
    packet->insertAtFront(common);
    packet->insertAtFront(forwarded);
    forwardGeoBroadcast(packet, sender);
}

void GeoNetworking::forwardGeoBroadcast(Packet *packet, const MacAddress& sender)
{
    const auto basic = packet->peekAtFront<GeoNetworkingBasicHeader>();
    const auto common = packet->peekAt<GeoNetworkingCommonHeader>(B(4));
    const auto gbc = packet->peekAt<GeoNetworkingGbcHeader>(B(12));
    if (sender != address && (exceedsPacketDataRate(sender) || exceedsPacketDataRate(gbc->getSourcePosition().address))) {
        dropReceivedPacket(packet, CONGESTION);
        return;
    }
    const auto nextHop = selectNextHop(gbc->getArea(), (common->getTrafficClass() & storeCarryForwardFlag) != 0);
    if (nextHop.isUnspecified()) {
        const auto length = B(packet->getDataLength());
        if (length > maxBufferLength) {
            dropReceivedPacket(packet, QUEUE_OVERFLOW);
            return;
        }
        const auto expiration = simTime() + decodeLifetime(basic->getLifetime());
        auto earliestExpiration = expiration;
        if (bufferedLength > maxBufferLength - length) {
            // ETSI TS 103 836-4-1 V2.2.1, 8.6.3. Make room at the head and keep FIFO order.
            do {
                auto oldest = forwardingBuffer.front().packet;
                bufferedLength -= B(oldest->getDataLength());
                forwardingBuffer.pop_front();
                dropReceivedPacket(oldest, QUEUE_OVERFLOW);
            } while (bufferedLength > maxBufferLength - length);
            for (const auto& entry : forwardingBuffer)
                earliestExpiration = std::min(earliestExpiration, entry.expiration);
        }
        else if (bufferTimer->isScheduled())
            earliestExpiration = std::min(earliestExpiration, bufferTimer->getArrivalTime());
        forwardingBuffer.push_back({packet, expiration, sender});
        bufferedLength += length;
        EV_INFO << "Buffered GeoBroadcast treeId=" << packet->getTreeId() << " source=" << gbc->getSourcePosition().address
                << " sequenceNumber=" << gbc->getSequenceNumber() << " awaiting a next hop until " << expiration << " s\n";
        if (!bufferTimer->isScheduled() || earliestExpiration != bufferTimer->getArrivalTime())
            rescheduleAt(earliestExpiration, bufferTimer);
    }
    else {
        EV_INFO << (sender == address ? "Sending" : "Forwarding") << " GeoBroadcast treeId=" << packet->getTreeId()
                << " source=" << gbc->getSourcePosition().address << " sequenceNumber=" << gbc->getSequenceNumber()
                << " nextHop=" << nextHop << " remainingHopLimit=" << unsigned(basic->getRemainingHopLimit()) << "\n";
        // ETSI TS 103 836-4-1 V2.2.1, 10.3.6.1. Only a locally originated
        // packet advertises this router's position vector.
        if (sender == address)
            scheduleNextBeacon(false);
        transmit(packet, nextHop, common->getTrafficClass());
    }
}

void GeoNetworking::updateForwardingBuffer()
{
    auto earliestExpiration = SimTime::getMaxTime();
    for (auto it = forwardingBuffer.begin(); it != forwardingBuffer.end();) {
        auto packet = it->packet;
        const auto remainingLifetime = encodeLifetime(it->expiration - simTime());
        const auto gbc = packet->peekAt<GeoNetworkingGbcHeader>(B(12));
        if (remainingLifetime != 0 && selectNextHop(gbc->getArea(), true).isUnspecified()) {
            earliestExpiration = std::min(earliestExpiration, it->expiration);
            ++it;
            continue;
        }
        bufferedLength -= B(packet->getDataLength());
        const auto sender = it->sender;
        it = forwardingBuffer.erase(it);
        if (remainingLifetime == 0)
            dropReceivedPacket(packet, LIFETIME_EXPIRED);
        else {
            // ETSI TS 103 836-4-1 V2.2.1, 10.3.2. The hop count was already
            // set when this router accepted the packet for forwarding.
            auto basic = packet->removeAtFront<GeoNetworkingBasicHeader>();
            basic->setLifetime(remainingLifetime);
            packet->insertAtFront(basic);
            forwardGeoBroadcast(packet, sender);
        }
    }
    cancelEvent(bufferTimer);
    if (earliestExpiration != SimTime::getMaxTime())
        scheduleAt(earliestExpiration, bufferTimer);
}

} // namespace inet
