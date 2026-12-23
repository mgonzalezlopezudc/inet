//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKING_H
#define __INET_GEONETWORKING_H

#include <deque>
#include <limits>
#include <map>
#include <optional>
#include <vector>

#include "inet/common/Protocol.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

class ItsPosition;
class NetworkInterface;
class ProtocolGroup;
namespace physicallayer { class FlatTransmitterBase; }

/**
 * ETSI GeoNetworking network-layer router supporting SHB, beacons, GeoBroadcast, and DCC congestion reporting.
 *
 * Implements ETSI TS 103 836-4-1 packet encapsulation, location-table maintenance,
 * greedy/store-carry-forward GeoBroadcast forwarding, and ETSI TS 103 836-4-2
 * one-hop/two-hop global channel busy ratio estimation.
 */
class INET_API GeoNetworking : public SimpleModule, public cListener
{
  public:
    /**
     * Congestion control report decoded from a neighbor's SHB media-dependent data field.
     */
    struct CongestionReport
    {
        int64_t updateTimestamp;  ///< Local ITS timestamp (ms) when the report was received.
        uint32_t sourceTimestamp; ///< Sender's GeoNetworking position timestamp (mod 2^32 ms).
        double rssiDbm;           ///< Received signal power in dBm (or NaN if unavailable).
        uint8_t eirpDbm;          ///< Sender transmit EIRP in dBm (clamped to [0, 31]).
        uint8_t localBusyRatio;   ///< Sender's local CBR encoded in units of 1/255.
        uint8_t oneHopBusyRatio;  ///< Sender's one-hop CBR encoded in units of 1/255.
        simtime_t expiry;         ///< Simulation time when this congestion report expires.
    };

    static const Protocol protocol; ///< Protocol descriptor for ETSI GeoNetworking.

    /**
     * Returns the ProtocolGroup mapping GeoNetworking next-header IDs to upper-layer protocols.
     *
     * Transport protocols register their GeoNetworking common-header IDs here.
     *
     * @return Shared GeoNetworking next-header ProtocolGroup instance.
     */
    static ProtocolGroup *getNextHeaderProtocolGroup();
    static const simsignal_t globalChannelBusyRatioSignal; ///< Emitted periodically with the estimated global channel busy ratio.
    static const simsignal_t geoBroadcastAreaMatchedSignal; ///< Destination membership, with the transport packet as details.
    static const simsignal_t receivedPacketDataRateSignal; ///< Smoothed per-source received byte rate in bytes per second.
    static const simsignal_t geoBroadcastForwardedSignal; ///< Emitted when a received GeoBroadcast is dispatched for forwarding.
    static constexpr int etherType = 0x8947; ///< IEEE EtherType assigned to GeoNetworking.
    static constexpr int maxSduBytes = 1398; ///< Maximum GeoNetworking SDU payload length in bytes.

    /**
     * Encodes a simulation-time lifetime into the 8-bit GeoNetworking Basic Header representation.
     *
     * @param lifetime Lifetime duration to encode.
     * @return Encoded 8-bit multiplier-and-base lifetime field.
     */
    static uint8_t encodeLifetime(simtime_t lifetime);

    /**
     * Decodes an 8-bit GeoNetworking Basic Header lifetime field into a simulation duration.
     *
     * @param lifetime Encoded 8-bit lifetime byte.
     * @return Decoded lifetime duration.
     */
    static simtime_t decodeLifetime(uint8_t lifetime);

    /**
     * Compares two modulo-2^32 ITS timestamps using ETSI TS 103 836-4-1 Annex C ordering.
     *
     * @param candidate Candidate timestamp to test.
     * @param previous Reference timestamp.
     * @return True if @p candidate is strictly newer than @p previous within half the epoch.
     */
    static bool isNewerTimestamp(uint32_t candidate, uint32_t previous);

    /**
     * Aggregates quantized neighbor CBR samples into a hop busy ratio per ETSI TS 103 836-4-2.
     *
     * @param values Vector of CBR values encoded in units of 1/255.
     * @return Selected busy ratio in [0, 1].
     */
    static double selectHopBusyRatio(const std::vector<uint8_t>& values);

  protected:
    /**
     * Location-table entry tracking a peer's latest position, neighbor validity, rate, and congestion report.
     */
    struct LocationEntry
    {
        GeoNetworkingLongPositionVector position; ///< Most recent long position vector for the peer.
        simtime_t locationExpiry;                 ///< Simulation time when the location entry expires.
        simtime_t neighborExpiry;                 ///< Simulation time when direct one-hop neighbor status expires.
        simtime_t lastReception = -1;             ///< Simulation time of the last received packet from this sender.
        double meanPacketDataRate = 0;            ///< Exponentially smoothed received byte rate from this sender.
        std::deque<uint16_t> recentSequenceNumbers; ///< Recently seen GeoBroadcast sequence numbers for duplicate detection.
        std::optional<CongestionReport> congestion; ///< Latest valid congestion report, if any.
    };

    /**
     * GeoBroadcast packet held in the forwarding buffer for store-carry-forward or contention forwarding.
     */
    struct BufferedBroadcast
    {
        Packet *packet;       ///< Buffered GeoNetworking packet awaiting forwarding or expiry.
        simtime_t expiration; ///< Simulation time when the buffered packet lifetime expires.
        MacAddress sender;    ///< Previous-hop MAC address from which the packet was received (or local address).
    };

    ItsPosition *position = nullptr; ///< Local ITS position and timestamp provider module.
    NetworkInterface *networkInterface = nullptr; ///< Bound network interface providing the local MAC address.
    MacAddress address; ///< Local interface MAC address used as the GeoNetworking MID.
    uint16_t addressControl = 0; ///< Encoded GeoNetworking address control field (station type and auto-address flags).
    bool mobile = true; ///< True if this ITS-S is mobile, false if stationary.
    bool beaconEnabled = true; ///< Whether periodic GeoNetworking beacon transmissions are enabled.
    cMessage *beaconTimer = nullptr; ///< Self-message scheduling the next periodic beacon.
    cMessage *bufferTimer = nullptr; ///< Self-message scheduling forwarding-buffer expiry and retry checks.
    cMessage *congestionTimer = nullptr; ///< Self-message triggering periodic global CBR updates.
    opp_component_ptr<cModule> busyRatioSource; ///< Module emitting the local channel busy ratio signal.
    const physicallayer::FlatTransmitterBase *transmitter = nullptr; ///< Radio transmitter queried for EIRP congestion reporting.
    double localBusyRatio = std::numeric_limits<double>::quiet_NaN(); ///< Most recently observed local CBR in [0, 1] or NaN.
    double previousLocalBusyRatio = std::numeric_limits<double>::quiet_NaN(); ///< Previous 100 ms local CBR sample used for global CBR calculation.
    double oneHopBusyRatio = 0; ///< Current aggregated one-hop CBR in [0, 1].
    bool congestionEnabled = false; ///< Whether SHB DCC congestion reporting and global CBR estimation are active.
    simtime_t beaconInterval; ///< Base interval between GeoNetworking beacons.
    simtime_t beaconJitter; ///< Maximum random jitter added to beacon scheduling.
    simtime_t neighborLifetime; ///< Direct one-hop neighbor validity duration after a beacon or SHB.
    simtime_t locationLifetime; ///< Location-table entry validity duration.
    std::map<MacAddress, LocationEntry> locationEntries; ///< Location table keyed by peer MAC address.
    std::deque<BufferedBroadcast> forwardingBuffer; ///< FIFO buffer of GeoBroadcast packets held for forwarding or expiry.
    B bufferedLength = B(0); ///< Total bytes currently stored in @c forwardingBuffer.
    B maxBufferLength = B(0); ///< Maximum permitted byte capacity of @c forwardingBuffer.
    double maxAreaKm2 = 0; ///< Maximum permitted GeoBroadcast destination area in square kilometers.
    double maxPacketDataRate = 0; ///< Maximum permitted smoothed incoming byte rate per sender.
    uint16_t nextSequenceNumber = 0; ///< Next sequence number assigned to originated GeoBroadcast packets.

    /**
     * Returns the number of initialization stages required by GeoNetworking.
     *
     * @return Total number of INET initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Initializes parameters, location/forwarding timers, protocol registration, and congestion subscriptions.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Dispatches self-timers (beacon, forwarding buffer, congestion) and upper/lower-layer packets.
     *
     * @param message Incoming timer or packet message.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Applies runtime updates to @c beaconEnabled and @c congestionEnabled parameters.
     *
     * @param parameterName Name of the changed parameter, or nullptr during initialization.
     */
    virtual void handleParameterChange(const char *parameterName) override;

    /**
     * Receives updated local channel busy ratio measurements from the configured source module.
     *
     * @param source Component emitting the signal.
     * @param signal Signal identifier.
     * @param value Local channel busy ratio in [0, 1] or NaN.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;

    /**
     * Processes an upper-layer packet request (SHB or GeoBroadcast) and submits or forwards it.
     *
     * @param packet Upper-layer packet tagged with GeoNetworkingReq.
     */
    virtual void processRequest(Packet *packet);

    /**
     * Validates, decapsulates, and routes or delivers a packet received from the link layer.
     *
     * @param packet Received link-layer packet.
     */
    virtual void processReceivedPacket(Packet *packet);

    /**
     * Schedules the next GeoNetworking beacon timer with configured jitter.
     *
     * @param initial True for startup scheduling (jitter only), false for subsequent intervals.
     */
    void scheduleNextBeacon(bool initial);

    /**
     * Constructs and broadcasts a GeoNetworking beacon packet carrying the local position vector.
     */
    void sendBeacon();

    /**
     * Samples the local position module and builds a GeoNetworking long position vector.
     *
     * @return Current local long position vector.
     */
    GeoNetworkingLongPositionVector getLocalPosition() const;

    /**
     * Updates the location table and direct-neighbor expiry for a directly heard sender.
     *
     * @param source Long position vector of the sending node.
     * @return True if the stored position vector was newly inserted or updated.
     */
    bool updateNeighbor(const GeoNetworkingLongPositionVector& source);

    /**
     * Enables or disables periodic DCC congestion reporting and global CBR estimation.
     *
     * @param enabled True to enable congestion reporting, false to disable and reset state.
     */
    void setCongestionEnabled(bool enabled);

    /**
     * Recomputes one-hop and global channel busy ratios from neighbor congestion reports and emits the signal.
     */
    void updateGlobalBusyRatio();

    /**
     * Encodes local busy ratio, one-hop busy ratio, and EIRP into the 32-bit SHB media-dependent field.
     *
     * @return Encoded congestion report word.
     */
    uint32_t encodeCongestionReport() const;

    /**
     * Decodes and stores a neighbor's congestion report from an incoming SHB packet.
     *
     * @param packet Received SHB packet carrying signal power tags.
     * @param source Sender's long position vector.
     * @param data 32-bit media-dependent congestion report field.
     */
    void storeCongestionReport(const Packet& packet, const GeoNetworkingLongPositionVector& source, uint32_t data);

    /**
     * Removes expired entries from the location table.
     */
    void removeExpiredLocations();

    /**
     * Prepends Basic, Common, and extended (Beacon/SHB/GBC) GeoNetworking headers to a packet.
     *
     * @param packet Payload packet to encapsulate.
     * @param type GeoNetworking header type.
     * @param nextHeader Upper-layer next-header identifier.
     * @param trafficClass Encoded traffic class byte.
     * @param encodedLifetime Encoded 8-bit packet lifetime.
     * @param area Destination geographic area for GeoBroadcast, or nullptr otherwise.
     * @param hopLimit Maximum hop limit.
     */
    void addHeaders(Packet *packet, GeoNetworkingHeaderType type, GeoNetworkingNextHeader nextHeader,
            uint8_t trafficClass, uint8_t encodedLifetime, const GeoNetworkingArea *area = nullptr, uint8_t hopLimit = 1);

    /**
     * Attaches MAC/priority/deadline tags and sends a GeoNetworking packet to the link layer.
     *
     * @param packet Encapsulated GeoNetworking packet.
     * @param destination Target MAC address (unicast next-hop or broadcast).
     * @param trafficClass GeoNetworking traffic class used to select EDCA user priority.
     */
    void transmit(Packet *packet, const MacAddress& destination, uint8_t trafficClass);

    /**
     * Attaches GeoNetworkingInd metadata and delivers a decapsulated payload to the upper layer.
     *
     * @param packet Decapsulated payload packet.
     * @param common Parsed GeoNetworking common header.
     * @param lifetime Remaining packet lifetime.
     * @param source Originating source long position vector.
     * @param area Destination area for GeoBroadcast packets, or nullptr for SHB.
     * @param hopLimit Remaining hop limit.
     */
    void deliver(Packet *packet, const GeoNetworkingCommonHeader& common, simtime_t lifetime,
            const GeoNetworkingLongPositionVector& source, const GeoNetworkingArea *area = nullptr, uint8_t hopLimit = 1);

    /**
     * Emits packetDroppedSignal with the given reason and deletes the packet.
     *
     * @param packet Dropped packet.
     * @param reason Drop reason code.
     */
    void dropReceivedPacket(Packet *packet, inet::PacketDropReason reason);

    /**
     * Validates destination area geometry and checks the maximum permitted area bound.
     *
     * @param area Destination area descriptor.
     * @return True if the area parameters and size are valid.
     */
    bool isValidArea(const GeoNetworkingArea& area) const;

    /**
     * Checks whether a geographic coordinate lies inside the specified GeoNetworking destination area.
     *
     * @param latitude Target latitude in 1e-7 degrees.
     * @param longitude Target longitude in 1e-7 degrees.
     * @param area Destination area descriptor.
     * @return True if the point is inside @p area.
     */
    bool isInsideArea(int32_t latitude, int32_t longitude, const GeoNetworkingArea& area) const;

    /**
     * Selects a greedy next-hop neighbor closer to the destination area center, if one exists.
     *
     * @param area Target GeoBroadcast area.
     * @param storeCarryForward Whether store-carry-forward buffering is enabled if no next hop is found.
     * @return Next-hop MAC address, broadcast address, or unspecified address when buffering.
     */
    MacAddress selectNextHop(const GeoNetworkingArea& area, bool storeCarryForward) const;

    /**
     * Updates the exponentially smoothed packet data rate for a sender upon packet reception.
     *
     * @param sender Sender MAC address.
     * @param length Received packet length.
     */
    void recordReceivedData(const MacAddress& sender, B length);

    /**
     * Checks whether a sender's smoothed data rate exceeds the configured maximum packet data rate.
     *
     * @param sender Sender MAC address.
     * @return True if the sender exceeds the configured rate limit.
     */
    bool exceedsPacketDataRate(const MacAddress& sender) const;

    /**
     * Handles an incoming GeoBroadcast packet, including duplicate detection, local delivery, and forwarding.
     *
     * @param packet Received packet after popping Basic and Common headers.
     * @param basic Parsed Basic header.
     * @param common Parsed Common header.
     * @param sender Immediate previous-hop MAC address.
     * @param length Total received frame length before popping headers.
     */
    void receiveGeoBroadcast(Packet *packet, const Ptr<const GeoNetworkingBasicHeader>& basic,
            const Ptr<const GeoNetworkingCommonHeader>& common, const MacAddress& sender, B length);

    /**
     * Forwards or buffers an outgoing or relayed GeoBroadcast packet.
     *
     * @param packet Encapsulated GeoBroadcast packet.
     * @param sender Previous-hop MAC address (or local address for originated packets).
     */
    void forwardGeoBroadcast(Packet *packet, const MacAddress& sender);

    /**
     * Purges expired buffered GeoBroadcast packets, retries forwarding, and reschedules the buffer timer.
     */
    void updateForwardingBuffer();

  public:
    /**
     * Cancels timers, unsubscribes from signals, and frees any buffered GeoBroadcast packets.
     */
    virtual ~GeoNetworking();

    /**
     * Returns whether the given MAC address is currently a valid direct one-hop neighbor.
     *
     * @param neighbor Peer MAC address.
     * @return True if both location and neighbor entries are unexpired.
     */
    bool hasNeighbor(const MacAddress& neighbor) const;

    /**
     * Looks up the unexpired long position vector for a node in the location table.
     *
     * @param node Peer MAC address.
     * @return Pointer to the stored long position vector, or nullptr if absent or expired.
     */
    const GeoNetworkingLongPositionVector *findLocation(const MacAddress& node) const;

    /**
     * Looks up the unexpired congestion report for a neighbor in the location table.
     *
     * @param node Peer MAC address.
     * @return Pointer to the stored CongestionReport, or nullptr if absent or expired.
     */
    const CongestionReport *findCongestionReport(const MacAddress& node) const;
};

} // namespace inet

#endif
