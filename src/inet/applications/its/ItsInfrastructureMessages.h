//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSINFRASTRUCTUREMESSAGES_H
#define __INET_ITSINFRASTRUCTUREMESSAGES_H

#include <optional>

#include "inet/applications/its/Uper.h"

namespace inet::its {

/**
 * Globally unique SAE J2735 / ETSI MAPEM & SPATEM intersection identifier.
 */
struct INET_API IntersectionReference
{
    std::optional<uint16_t> region; ///< Optional road regulator ID.
    uint16_t id = 0;                ///< Intersection ID within the region.

    /**
     * Returns the intersection ID.
     *
     * @return Intersection identifier within the region.
     */
    uint16_t getId() const { return id; }

    /**
     * Returns the regional road regulator ID, or -1 if absent.
     *
     * @return Regional regulator identifier, or -1 if not set.
     */
    int getRegion() const { return region ? *region : -1; }

    /**
     * Compares two intersection references for equality of region and ID.
     *
     * @param other Reference to compare against.
     * @return True if both region and id match.
     */
    bool operator==(const IntersectionReference& other) const { return region == other.region && id == other.id; }

    /**
     * Encodes this IntersectionReference into a UPER bit stream.
     *
     * @param writer Destination UPER writer.
     */
    void encode(UperWriter& writer) const;

    /**
     * Decodes an IntersectionReference from a UPER bit stream.
     *
     * @param reader Source UPER reader.
     * @return Decoded IntersectionReference.
     */
    static IntersectionReference decode(UperReader& reader);
};

/**
 * 2D Cartesian node offset (cm) relative to the intersection reference point.
 */
struct LaneNodeOffset
{
    int16_t east = 0;  ///< Eastward offset in cm.
    int16_t north = 0; ///< Northward offset in cm.
};

/**
 * Mapping from an ingress lane to an allowed egress lane and controlling signal group.
 */
struct LaneConnection
{
    uint8_t egressLane = 0;  ///< Target egress lane ID.
    uint8_t signalGroup = 0; ///< Controlling SignalGroupID.
};

/**
 * Vehicle lane geometry and outgoing connections within a MAPEM intersection description.
 */
struct IntersectionLane
{
    uint8_t id = 0;                        ///< Lane ID in [1, 254].
    bool ingress = false;                  ///< True for ingress approach lanes, false for egress lanes.
    std::vector<LaneNodeOffset> nodes;     ///< Centerline geometry node offsets.
    std::vector<LaneConnection> connections; ///< Permitted lane-to-lane movements (ingress lanes only).

    /**
     * Returns the lane identifier.
     *
     * @return Lane ID in [1, 254].
     */
    uint8_t getId() const { return id; }

    /**
     * Returns true if this is an ingress lane.
     *
     * @return True for an ingress lane, false for an egress lane.
     */
    bool getIngress() const { return ingress; }

    /**
     * Returns the number of geometry nodes in this lane.
     *
     * @return Number of centerline node offsets.
     */
    size_t getNodesArraySize() const { return nodes.size(); }

    /**
     * Returns the geometry node offset at the given index.
     *
     * @param index Zero-based node index.
     * @return Reference to the LaneNodeOffset element.
     */
    const LaneNodeOffset& getNodes(size_t index) const { return nodes.at(index); }

    /**
     * Returns the number of outgoing connections configured on this lane.
     *
     * @return Number of permitted lane-to-lane connections.
     */
    size_t getConnectionsArraySize() const { return connections.size(); }

    /**
     * Returns the lane connection at the given index.
     *
     * @param index Zero-based connection index.
     * @return Reference to the LaneConnection element.
     */
    const LaneConnection& getConnections(size_t index) const { return connections.at(index); }
};

/**
 * Map Data Extended Message (MAPEM) intersection topology representation and UPER codec.
 */
struct INET_API Mapem
{
    static constexpr int port = 2003; ///< Well-known BTP destination port for MAPEM.
    uint32_t stationId = 0;           ///< Originating RSU ITS station ID.
    uint8_t issueRevision = 0;        ///< MAPEM message issue revision counter.
    IntersectionReference intersection; ///< Intersection reference identifier.
    uint8_t geometryRevision = 0;     ///< Intersection geometry revision counter (matched against SPATEM).
    int32_t latitude = 0;             ///< Reference point latitude in 1e-7 degrees.
    int32_t longitude = 0;            ///< Reference point longitude in 1e-7 degrees.
    std::vector<IntersectionLane> lanes; ///< Configured ingress and egress vehicle lanes.

    /**
     * Encodes this MAPEM into UPER wire bytes.
     *
     * @return UPER-encoded MAPEM PDU bytes.
     */
    std::vector<uint8_t> encode() const;

    /**
     * Decodes a MAPEM from UPER wire bytes.
     *
     * @param bytes UPER-encoded MAPEM PDU bytes.
     * @return Decoded Mapem structure.
     */
    static Mapem decode(const std::vector<uint8_t>& bytes);
};

/**
 * Signal details wrapper carrying a borrowed decoded infrastructure message for synchronous observers.
 *
 * @tparam Message Decoded infrastructure message type (e.g., Mapem or Spatem).
 */
template<typename Message>
class InfrastructureMessageIndication : public cObject
{
  public:
    const Message& message; ///< Borrowed reference to the decoded message valid during signal emission.

    /**
     * Constructs an indication wrapper around a decoded message.
     *
     * @param message Borrowed reference to the decoded message.
     */
    explicit InfrastructureMessageIndication(const Message& message) : message(message) {}
};

} // namespace inet::its

#endif
