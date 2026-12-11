//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSINFRASTRUCTUREMESSAGES_H
#define __INET_ITSINFRASTRUCTUREMESSAGES_H

#include <optional>

#include "inet/applications/its/Uper.h"

namespace inet::its {

struct INET_API IntersectionReference
{
    std::optional<uint16_t> region;
    uint16_t id = 0;

    uint16_t getId() const { return id; }
    int getRegion() const { return region ? *region : -1; }
    bool operator==(const IntersectionReference& other) const { return region == other.region && id == other.id; }
    void encode(UperWriter& writer) const;
    static IntersectionReference decode(UperReader& reader);
};

struct LaneNodeOffset
{
    int16_t east = 0;
    int16_t north = 0;
};

struct LaneConnection
{
    uint8_t egressLane = 0;
    uint8_t signalGroup = 0;
};

struct IntersectionLane
{
    uint8_t id = 0;
    bool ingress = false;
    std::vector<LaneNodeOffset> nodes;
    std::vector<LaneConnection> connections;

    uint8_t getId() const { return id; }
    bool getIngress() const { return ingress; }
    size_t getNodesArraySize() const { return nodes.size(); }
    const LaneNodeOffset& getNodes(size_t index) const { return nodes.at(index); }
    size_t getConnectionsArraySize() const { return connections.size(); }
    const LaneConnection& getConnections(size_t index) const { return connections.at(index); }
};

struct INET_API Mapem
{
    static constexpr int port = 2003;
    uint32_t stationId = 0;
    uint8_t issueRevision = 0;
    IntersectionReference intersection;
    uint8_t geometryRevision = 0;
    int32_t latitude = 0;
    int32_t longitude = 0;
    std::vector<IntersectionLane> lanes;

    std::vector<uint8_t> encode() const;
    static Mapem decode(const std::vector<uint8_t>& bytes);
};

// Receive signals carry a borrowed indication for synchronous observers.
template<typename Message>
class InfrastructureMessageIndication : public cObject
{
  public:
    const Message& message;
    explicit InfrastructureMessageIndication(const Message& message) : message(message) {}
};

} // namespace inet::its

#endif
