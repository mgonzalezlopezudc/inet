// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISSLOTMAP_H
#define __INET_AISSLOTMAP_H

#include <map>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Tracks slot occupancy and reservations for AIS access decisions. Expiring old allocations keeps
 * past transmissions from excluding future candidates.
 */
class AisSlotMap
{
  public:
    /** Associates a slot with the reserving station and the conditions for reusing it. */
    struct Allocation {
        uint32_t mmsi;
        bool shore;
        bool recurring = false;
        bool timeoutZeroTarget = false;
    };

    using Allocations = std::vector<Allocation>;

  private:
    using Key = std::pair<int, int64_t>;
    std::map<Key, Allocations> slots;

    void addAllocation(const Key& key, const Allocation& allocation);

  public:
    /** Borrow the allocations at this frequency and slot, or return null if the key is absent. */
    const Allocations *find(int frequency, int64_t slot) const;
    /** Check whether any slot in the requested run has a shore allocation. */
    bool hasShoreReservation(int frequency, int64_t first, int count) const;
    /** Mark count consecutive slots from first for the identified station on this frequency. */
    void reserve(int frequency, int64_t first, int count, uint32_t mmsi, bool shore, bool recurring = false);
    /**
     * Refresh recurring allocations for up to three future frames. With zero timeout, a nonzero
     * submessage identifies the next slot by relative offset.
     */
    void updateSotdma(int frequency, int64_t currentSlot, uint32_t mmsi, unsigned timeout, unsigned submessage);
    /** Remove allocations strictly earlier than the given slot across all frequencies. */
    void expireBefore(int64_t slot);
    /** Move every reservation by a signed number of slots when realigning the local clock. */
    void shift(int64_t offset);
    void clear() { slots.clear(); }
};

} // namespace inet::ais

#endif
