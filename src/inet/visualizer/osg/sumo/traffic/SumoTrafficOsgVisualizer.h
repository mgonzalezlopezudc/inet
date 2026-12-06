//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICOSGVISUALIZER_H
#define __INET_SUMOTRAFFICOSGVISUALIZER_H

#include <map>
#include <osg/Group>
#include <osg/PositionAttitudeTransform>

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {

class SumoScenarioManager;

namespace visualizer {

class INET_API SumoTrafficOsgVisualizer : public VisualizerBase
{
  protected:
    struct TrafficLayer {
        osg::ref_ptr<osg::Group> group;
        osg::ref_ptr<osg::Node> model;
        mutable std::map<std::string, osg::ref_ptr<osg::PositionAttitudeTransform>> markers;
    };

    ModuleRefByPar<SumoScenarioManager> manager;
    osg::ref_ptr<osg::Group> layer;
    TrafficLayer vehicles;
    TrafficLayer pedestrians;

    template<typename Samples, typename IsBound>
    static void refreshTraffic(const TrafficLayer& traffic, const Samples& samples, IsBound isBound);

    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;

  public:
    virtual ~SumoTrafficOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
