//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SPATEMMESSAGE_H
#define __INET_SPATEMMESSAGE_H

#include "inet/applications/its/ItsInfrastructureMessages.h"

namespace inet::its {

enum class MovementPhase : uint8_t {
    Unavailable = 0,
    Dark = 1,
    StopThenProceed = 2,
    StopAndRemain = 3,
    PreMovement = 4,
    PermissiveMovementAllowed = 5,
    ProtectedMovementAllowed = 6,
    PermissiveClearance = 7,
    ProtectedClearance = 8,
    CautionConflictingTraffic = 9
};

struct SignalMovement
{
    uint8_t group = 0;
    MovementPhase phase = MovementPhase::Unavailable;
    std::optional<uint16_t> minEndTime;

    uint8_t getGroup() const { return group; }
    uint8_t getPhase() const { return static_cast<uint8_t>(phase); }
    int getMinEndTime() const { return minEndTime ? *minEndTime : -1; }
};

struct INET_API Spatem
{
    static constexpr int port = 2004;
    uint32_t stationId = 0;
    IntersectionReference intersection;
    uint8_t geometryRevision = 0;
    uint16_t status = 0;
    uint32_t minuteOfYear = 0;
    uint16_t millisecondOfMinute = 0;
    std::vector<SignalMovement> movements;

    void setPublicationTime(int64_t elapsedMilliseconds);
    int64_t getPublicationTime() const;
    static uint16_t endTimeMark(int64_t earliestEndMilliseconds);
    uint16_t getEndTimeMark(int64_t earliestEndMilliseconds) const;
    std::optional<int64_t> getMinEndTime(const SignalMovement& movement) const;
    std::vector<uint8_t> encode() const;
    static Spatem decode(const std::vector<uint8_t>& bytes);
};

} // namespace inet::its

#endif
