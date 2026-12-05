//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKING_H
#define __INET_GEONETWORKING_H

#include <map>

#include "inet/common/Protocol.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

class ProtocolGroup;

class ItsPosition;
class NetworkInterface;

class INET_API GeoNetworking : public SimpleModule
{
  public:
    static const Protocol protocol;
    static ProtocolGroup *getNextHeaderProtocolGroup();
    static constexpr int etherType = 0x8947;
    static uint8_t encodeLifetime(simtime_t lifetime);
    static simtime_t decodeLifetime(uint8_t lifetime);
    static bool isNewerTimestamp(uint32_t candidate, uint32_t previous);

  protected:
    struct LocationEntry
    {
        GeoNetworkingLongPositionVector position;
        simtime_t locationExpiry;
        simtime_t neighborExpiry;
    };

    ItsPosition *position = nullptr;
    NetworkInterface *networkInterface = nullptr;
    MacAddress address;
    uint16_t addressControl = 0;
    bool mobile = true;
    bool beaconEnabled = true;
    cMessage *beaconTimer = nullptr;
    simtime_t beaconInterval;
    simtime_t beaconJitter;
    simtime_t neighborLifetime;
    simtime_t locationLifetime;
    std::map<MacAddress, LocationEntry> locationEntries;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void handleParameterChange(const char *parameterName) override;
    virtual void processRequest(Packet *packet);
    virtual void processReceivedPacket(Packet *packet);

    void scheduleNextBeacon(bool initial);
    void sendBeacon();
    GeoNetworkingLongPositionVector getLocalPosition() const;
    void updateNeighbor(const GeoNetworkingLongPositionVector& source);
    void removeExpiredLocations();
    void addHeaders(Packet *packet, GeoNetworkingHeaderType type, GeoNetworkingNextHeader nextHeader,
            uint8_t trafficClass, uint8_t encodedLifetime);
    void transmit(Packet *packet, const MacAddress& destination, uint8_t trafficClass);
    void deliver(Packet *packet, const GeoNetworkingCommonHeader& common, simtime_t lifetime,
            const GeoNetworkingLongPositionVector& source);
    void dropReceivedPacket(Packet *packet, inet::PacketDropReason reason);

  public:
    virtual ~GeoNetworking();
    bool hasNeighbor(const MacAddress& neighbor) const;
    const GeoNetworkingLongPositionVector *findLocation(const MacAddress& node) const;
};

} // namespace inet

#endif
