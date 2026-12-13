// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESATSLOTMAP_H
#define __INET_VDESATSLOTMAP_H

#include <array>
#include <optional>
#include <vector>

#include "inet/linklayer/vdes/VdesSlotClock.h"

namespace inet::vdes::sat {

/**
 * @ingroup maritime_sat
 *
 * Identifies how an interval of the satellite plan is used, including guard and unused intervals.
 */
enum class VdeSatSlotFunction : uint8_t { BBSC, ASC, DSCH, RAC, DC, EMPTY, GUARD };

/**
 * @ingroup maritime_sat
 *
 * Describes paired uplink and downlink channels and the sequence of interval lengths and functions
 * in their plan.
 */
struct INET_API VdeSatChannelPair
{
    uint16_t downlinkChannel;
    uint16_t uplinkChannel;
    uint8_t downlinkBandwidth;
    uint8_t uplinkBandwidth;
    std::array<uint8_t, 12> lengths;
    std::array<VdeSatSlotFunction, 12> functions;

    static VdeSatChannelPair defaultPair(size_t index);
};

/**
 * @ingroup maritime_sat
 *
 * Identifies a run of slots by its first slot, length, logical channel and subframe.
 */
struct VdeSatOpportunity
{
    int64_t first;
    int length;
    int logicalChannel;
    int64_t subframe;
    VdeSatSlotFunction function;
};

/**
 * @ingroup maritime_sat
 *
 * Expands a channel pair into a repeating schedule and locates opportunities by absolute slot or
 * subframe. Check that the entire transmission fits before committing to a start slot.
 */
class INET_API VdeSatSlotMap
{
  private:
    std::vector<VdeSatOpportunity> opportunities;
    int subframes = 0;

  public:
    /**
     * Build a one-minute schedule including guard slots. Return no value if the layout cannot
     * fill the minute consistently.
     */
    static std::optional<VdeSatSlotMap> expand(const VdeSatChannelPair& pair);
    static int slotInMinute(int64_t absoluteSlot);

    /**
     * Locate the interval containing the absolute slot. The returned start and subframe include
     * the minute offset.
     */
    VdeSatOpportunity at(int64_t absoluteSlot) const;
    /**
     * Find the first matching interval that has not ended. Its start may precede first if that
     * slot lies inside a matching interval.
     */
    std::optional<VdeSatOpportunity> next(VdeSatSlotFunction function, int64_t first) const;
    /** Require a positive slot count entirely within one opportunity of the requested function. */
    bool fits(int64_t first, int slots, VdeSatSlotFunction function) const;
    /** Return the first matching opportunity in the specified absolute subframe, if present. */
    std::optional<VdeSatOpportunity> inSubframe(VdeSatSlotFunction function, int64_t subframe) const;
    std::optional<VdeSatOpportunity> dataChannel(int64_t subframe, int logicalChannel) const;
    /**
     * Enumerate aligned starts for complete five-slot random access bursts. Return an empty list
     * if no block can carry one.
     */
    std::vector<int64_t> racStarts(int64_t first, int intervals) const;
    int64_t subframeAt(int64_t slot) const { return at(slot).subframe; }
    int subframesPerMinute() const { return subframes; }
};

} // namespace inet::vdes::sat

#endif
