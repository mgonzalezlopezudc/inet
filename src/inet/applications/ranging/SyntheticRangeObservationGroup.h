// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_SYNTHETICRANGEOBSERVATIONGROUP_H
#define __INET_SYNTHETICRANGEOBSERVATIONGROUP_H

#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet {

class INET_API SyntheticRangeObservationGroup : public cObject
{
  public:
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
