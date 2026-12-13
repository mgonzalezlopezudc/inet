// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERSLOTMAP_H
#define __INET_VDETERSLOTMAP_H

#include "inet/common/Units.h"

namespace inet::vdes::ter {

/**
 * @ingroup maritime_ter
 *
 * Selects the lower or upper frequency band of a terrestrial channel plan.
 */
enum class VdeTerLeg { LOWER, UPPER };
/**
 * @ingroup maritime_ter
 *
 * Identifies the access or data purpose assigned to a terrestrial slot.
 */
enum class VdeTerSlotFunction { BBSC, RAC, ASC, DC, DSCH };
/**
 * @ingroup maritime_ter
 *
 * Selects the default, controlled or shared terrestrial slot layout.
 */
enum class VdeTerMap { DEFAULT_LOWER, DEFAULT_UPPER, CONTROLLED_SIMPLEX, SHARING_SIMPLEX };

/**
 * @ingroup maritime_ter
 *
 * Converts between an absolute slot and its frame, TDMA channel and position within that channel.
 * Each minute has 25 frames of 90 slots.
 */
struct INET_API VdeTerSlot
{
    static constexpr int TDMA_CHANNELS = 6;
    static constexpr int FRAME_SLOTS_PER_CHANNEL = 15;
    static constexpr int FRAME_SLOTS = TDMA_CHANNELS * FRAME_SLOTS_PER_CHANNEL;
    static constexpr int FRAMES_PER_MINUTE = 25;

    int64_t frame;
    int cyclicFrame;
    int tdmaChannel;
    int frameSlot;

    static VdeTerSlot fromAbsoluteSlot(int64_t slot);
    /**
     * Interleave the six TDMA channels at each frame position. An invalid channel or position
     * raises an error.
     */
    static int64_t toAbsoluteSlot(int64_t frame, int tdmaChannel, int frameSlot);
};

/**
 * @ingroup maritime_ter
 *
 * Combines a slot's function with the logical channel and radio tuning needed to use it.
 */
struct INET_API VdeTerOpportunity
{
    VdeTerSlot slot;
    VdeTerLeg leg;
    int logicalChannel;
    VdeTerSlotFunction function;
    units::values::Hz frequency;
    units::values::Hz bandwidth;
};

/**
 * @ingroup maritime_ter
 *
 * Return the data channel center frequency for the selected band.
 */
INET_API units::values::Hz getVdeTerDataFrequency(VdeTerLeg leg);
/**
 * @ingroup maritime_ter
 *
 * Return the bulletin board signaling channel center frequency for the selected band.
 */
INET_API units::values::Hz getVdeTerBbscFrequency(VdeTerLeg leg);
/**
 * @ingroup maritime_ter
 *
 * Resolve an absolute slot against the selected channel plan to obtain its function and tuning.
 */
INET_API VdeTerOpportunity getVdeTerOpportunity(VdeTerMap map, int64_t slot);

} // namespace inet::vdes::ter

#endif
