//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCLOCKCORRECTION_H
#define __INET_FLEXRAYCLOCKCORRECTION_H

#include <array>
#include <map>
#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

/**
 * Computes FlexRay distributed clock offset and rate correction terms.
 *
 * All deviations and correction terms are expressed in integral oscillator microticks.
 */
class INET_API FlexRayClockCorrection
{
  public:
    /**
     * Validity status of a computed offset or rate correction term.
     */
    enum Status {
        /// Correction term was computed from sufficient measurements and lies within limits.
        VALID = 0,
        /// Insufficient sync frame measurements were available to compute a term.
        MISSING_TERM = 1,
        /// Computed term exceeded the configured bound and was clamped.
        EXCEEDS_BOUNDS = 2
    };

    /**
     * Computed clock correction value paired with its validity status.
     */
    struct Term {
        /// Correction value in integral oscillator microticks.
        int value = 0;
        /// Validity status of @ref value.
        Status status = VALID;
    };

  protected:
    /// Per-channel optional deviation samples for a single cycle parity (`[channel A, channel B]`).
    using CycleSamples = std::array<std::optional<int>, 2>;
    /// Recorded sync frame deviations indexed by frame ID, then even/odd cycle parity (`[0..1]`).
    std::map<int, std::array<CycleSamples, 2>> measurements;
    /// Maximum number of distinct sync frame IDs tracked per double cycle (`gSyncFrameIDCountMax`).
    int capacity = 0;
    /// Local key slot ID when included in sync measurements, or `0` if excluded.
    int localId = 0;
    /// True if the local node's key slot is included in the current cycle's measurements.
    bool localIncluded = false;

    /**
     * Clamps @p value to `[-limit, limit]` and reports whether clamping occurred.
     * @param value Raw computed correction value in microticks.
     * @param limit Non-negative magnitude limit in microticks.
     * @return Bounded @ref Term with status @ref VALID or @ref EXCEEDS_BOUNDS.
     */
    static Term bounded(int value, int limit);

  public:
    /**
     * Prepares measurement storage for a communication cycle.
     *
     * Clears stored double-cycle measurements on even cycles and optionally
     * inserts zero-deviation local key-slot entries for attached channels.
     *
     * @param capacity Maximum number of distinct sync frame IDs accepted (`gSyncFrameIDCountMax`).
     * @param configuredLocalId Local node key slot ID (`pKeySlotID`), or `0` if none.
     * @param cycleCount Current FlexRay cycle counter.
     * @param includeLocal True if the local key slot participates in synchronization this cycle.
     * @param channels Attached channel flags (`[A, B]`).
     */
    void beginCycle(int capacity, int configuredLocalId, int cycleCount, bool includeLocal, std::array<bool, 2> channels);

    /**
     * Records a measured sync frame arrival deviation for the current double cycle.
     *
     * @param id Sync frame slot identifier.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param cycle FlexRay cycle counter in which the frame arrived.
     * @param deviation Measured arrival deviation in microticks.
     * @return True if recorded (or already owned by the local key slot); false if @ref capacity was reached.
     */
    bool measure(int id, int channel, int cycle, int deviation);

    /**
     * Computes the bounded offset correction term for the specified cycle.
     *
     * @param cycle FlexRay cycle counter whose measurements are evaluated.
     * @param limit Maximum allowed offset correction magnitude (`pOffsetCorrectionOut`).
     * @return Offset correction @ref Term, or `{0, MISSING_TERM}` if too few remote sync IDs were observed.
     */
    Term getOffset(int cycle, int limit) const;

    /**
     * Computes the damped and bounded rate correction term across an even/odd cycle pair.
     *
     * @param previousRate Previously applied rate correction in microticks.
     * @param damping Cluster drift damping threshold (`pClusterDriftDamping`).
     * @param limit Maximum allowed rate correction magnitude (`pRateCorrectionOut`).
     * @return Rate correction @ref Term, or `{previousRate, MISSING_TERM}` if too few rate pairs were observed.
     */
    Term getRate(int previousRate, int damping, int limit) const;

    /**
     * Computes the fault-tolerant midpoint average of a set of measurements.
     *
     * Sorts @p values, discards extreme pairs according to the FlexRay FTM rule,
     * and returns the average of the remaining minimum and maximum values.
     *
     * @param values Measured deviation or rate values in microticks.
     * @return Fault-tolerant midpoint in microticks, or `0` if @p values is empty.
     */
    static int midpoint(std::vector<int> values);

    /**
     * Converts a macrotick interval into microticks using FlexRay period scaling.
     *
     * @param macroticks Non-negative number of macroticks to convert.
     * @param macroPerPeriod Nominal macroticks per period (must be positive).
     * @param microPerPeriod Actual microticks per period (`>= macroPerPeriod`).
     * @return Elapsed oscillator microticks for @p macroticks.
     */
    static int elapsedMicroticks(int macroticks, int macroPerPeriod, int microPerPeriod);
};

} // namespace inet::flexray

#endif
