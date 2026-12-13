// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_SYNTHETICRANGEOBSERVATIONGROUP_H
#define __INET_SYNTHETICRANGEOBSERVATIONGROUP_H

#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Groups ranges observed at one simulation time in the same coordinate frame for a single estimator
 * update.
 */
class INET_API SyntheticRangeObservationGroup : public cObject
{
  public:
    /** Associates a range in metres and its validity flag with one reference anchor. */
    struct Observation {
        std::string referenceId;
        double valueM;
        bool valid;
    };

  private:
    std::string frameId;
    simtime_t observationTime;
    std::vector<Observation> observations;

  public:
    SyntheticRangeObservationGroup(const std::string& frameId, simtime_t observationTime,
            std::vector<Observation> observations) :
        frameId(frameId),
        observationTime(observationTime),
        observations(std::move(observations))
    {}

    virtual SyntheticRangeObservationGroup *dup() const override { return new SyntheticRangeObservationGroup(*this); }
    const std::string& getFrameId() const { return frameId; }
    simtime_t getObservationTime() const { return observationTime; }
    const std::vector<Observation>& getObservations() const { return observations; }
};

} // namespace inet

#endif
