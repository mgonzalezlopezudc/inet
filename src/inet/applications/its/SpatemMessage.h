//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SPATEMMESSAGE_H
#define __INET_SPATEMMESSAGE_H

#include "inet/applications/its/ItsInfrastructureMessages.h"

namespace inet::its {

/**
 * ETSI TS 103 301 / SAE J2735 MovementPhaseState values for a signalized movement.
 */
enum class MovementPhase : uint8_t {
    Unavailable = 0,               ///< Phase state is unknown or unavailable.
    Dark = 1,                      ///< Signal head is unlit / dark.
    StopThenProceed = 2,           ///< Flashing red (stop, then proceed when clear).
    StopAndRemain = 3,             ///< Solid red (stop and remain stopped).
    PreMovement = 4,               ///< Red-amber pre-movement warning.
    PermissiveMovementAllowed = 5, ///< Permissive green (yield to conflicting traffic).
    ProtectedMovementAllowed = 6,  ///< Protected green (right-of-way granted).
    PermissiveClearance = 7,       ///< Amber clearance following permissive green.
    ProtectedClearance = 8,        ///< Amber clearance following protected green.
    CautionConflictingTraffic = 9  ///< Flashing amber caution.
};

/**
 * Current phase and optional minimum-end-time mark for one SPATEM signal group.
 */
struct SignalMovement
{
    uint8_t group = 0;                              ///< SignalGroupID [1, 255].
    MovementPhase phase = MovementPhase::Unavailable; ///< Current signal movement phase.
    std::optional<uint16_t> minEndTime;             ///< Optional DSRC TimeMark in 0.1 s within the hour [0, 36001].

    /**
     * Returns the SignalGroupID.
     *
     * @return Signal group identifier in [1, 255].
     */
    uint8_t getGroup() const { return group; }

    /**
     * Returns the numeric MovementPhase code.
     *
     * @return MovementPhase enumeration value cast to uint8_t.
     */
    uint8_t getPhase() const { return static_cast<uint8_t>(phase); }

    /**
     * Returns the DSRC minEndTime mark, or -1 if absent.
     *
     * @return Minimum end-time mark in 0.1 s units, or -1 when not present.
     */
    int getMinEndTime() const { return minEndTime ? *minEndTime : -1; }
};

/**
 * Signal Phase and Timing Extended Message (SPATEM) representation and UPER codec.
 */
struct INET_API Spatem
{
    static constexpr int port = 2004;     ///< Well-known BTP destination port for SPATEM.
    uint32_t stationId = 0;               ///< Originating RSU ITS station ID.
    IntersectionReference intersection;   ///< Intersection reference identifier.
    uint8_t geometryRevision = 0;         ///< Active intersection geometry revision matching MAPEM.
    uint16_t status = 0;                  ///< 16-bit IntersectionStatusObject bitfield.
    uint32_t minuteOfYear = 0;            ///< Publication minute within the year [0, 527039].
    uint16_t millisecondOfMinute = 0;     ///< Millisecond offset within @c minuteOfYear [0, 59999].
    std::vector<SignalMovement> movements; ///< Signal group movement states.

    /**
     * Sets minuteOfYear and millisecondOfMinute from elapsed milliseconds since the year start.
     *
     * @param elapsedMilliseconds Elapsed milliseconds in the simulated year.
     */
    void setPublicationTime(int64_t elapsedMilliseconds);

    /**
     * Reconstructs the publication timestamp in elapsed milliseconds from minuteOfYear and millisecondOfMinute.
     *
     * @return Elapsed publication time in milliseconds since the year start.
     */
    int64_t getPublicationTime() const;

    /**
     * Converts an absolute millisecond timestamp into a DSRC TimeMark (0.1 s modulo 1 hour).
     *
     * @param earliestEndMilliseconds Absolute end time in milliseconds.
     * @return DSRC TimeMark in [0, 35999].
     */
    static uint16_t endTimeMark(int64_t earliestEndMilliseconds);

    /**
     * Computes a DSRC TimeMark relative to this SPATEM's publication time, clamping at 36000 after one hour.
     *
     * @param earliestEndMilliseconds Absolute end time in milliseconds (must not precede publication).
     * @return DSRC TimeMark in [0, 36000].
     */
    uint16_t getEndTimeMark(int64_t earliestEndMilliseconds) const;

    /**
     * Resolves a movement's DSRC minEndTime mark into an absolute millisecond timestamp.
     *
     * @param movement SignalMovement whose minEndTime is resolved relative to publication time.
     * @return Absolute end time in milliseconds, or std::nullopt if absent or >= 36000.
     */
    std::optional<int64_t> getMinEndTime(const SignalMovement& movement) const;

    /**
     * Encodes this SPATEM into UPER wire bytes.
     *
     * @return UPER-encoded SPATEM PDU bytes.
     */
    std::vector<uint8_t> encode() const;

    /**
     * Decodes a SPATEM from UPER wire bytes.
     *
     * @param bytes UPER-encoded SPATEM PDU bytes.
     * @return Decoded Spatem structure.
     */
    static Spatem decode(const std::vector<uint8_t>& bytes);
};

} // namespace inet::its

#endif
