//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSFACILITIESTESTSUPPORT_H
#define __INET_ITSFACILITIESTESTSUPPORT_H

#include "ProtocolTest.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/static/StationaryMobility.h"

namespace inet::protocoltest {

class ItsFacilitiesTestMobility : public StationaryMobility
{
  public:
    simtime_t lastPositionRead = SIMTIME_ZERO;

    const Coord& getCurrentPosition() override
    {
        lastPositionRead = simTime();
        return StationaryMobility::getCurrentPosition();
    }

    void setX(double x)
    {
        lastPosition.x = x;
        emitMobilityStateChangedSignal();
    }
};

Define_Module(ItsFacilitiesTestMobility);

inline std::vector<uint8_t> bytesFromHex(const std::string& hex)
{
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < hex.size(); i += 2)
        bytes.push_back(std::stoul(hex.substr(i, 2), nullptr, 16));
    return bytes;
}

} // namespace inet::protocoltest

#endif
