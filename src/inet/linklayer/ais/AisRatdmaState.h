// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISRATDMASTATE_H
#define __INET_AISRATDMASTATE_H

#include "inet/common/INETDefs.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Tracks the remaining candidate slots and selection probability during one random access interval.
 * Rejection changes the odds for later candidates.
 */
class INET_API AisRatdmaState
{
  private:
    std::vector<int64_t> candidates;
    int64_t end = -1;
    unsigned int rejected = 0;
    double probability = 0;

  public:
    /**
     * Start with sorted candidate slots and an inclusive end slot. The initial probability is
     * the reciprocal of the candidate count, or zero for an empty set.
     */
    void start(std::vector<int64_t> slots, int64_t endSlot);
    void clear();
    /** Remove an unavailable slot without counting it as a probability trial. */
    void remove(int64_t slot);
    /**
     * Consume the first slot of a nonempty set after a failed trial and redistribute the
     * remaining probability over later candidates.
     */
    void rejectFirst();
    /** Add a candidate in order, ignoring duplicates and slots after the interval. */
    void insert(int64_t slot);
    const std::vector<int64_t>& getCandidates() const { return candidates; }
    int64_t getEnd() const { return end; }
    double getProbability() const { return probability; }
    /**
     * Return how many more slots are needed to reach four, counting rejected trials toward that
     * target.
     */
    size_t getDeficit() const;
};

} // namespace inet::ais

#endif
