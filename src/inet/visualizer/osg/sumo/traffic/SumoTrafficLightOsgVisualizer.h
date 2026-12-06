//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICLIGHTOSGVISUALIZER_H
#define __INET_SUMOTRAFFICLIGHTOSGVISUALIZER_H

#include <osg/Group>
#include <osg/ShapeDrawable>
#include <osgText/Text>

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"
#include "inet/visualizer/base/sumo/SumoTrafficLightVisualization.h"

namespace inet {

class SumoScenarioManager;

namespace visualizer {

class INET_API SumoTrafficLightOsgVisualizer : public VisualizerBase
{
  protected:
    struct Signal : SumoTrafficLightMovement {
        explicit Signal(SumoTrafficLightMovement&& movement) : SumoTrafficLightMovement(std::move(movement)) {}

        std::vector<osg::ref_ptr<osg::ShapeDrawable>> indicators;
        osg::ref_ptr<osgText::Text> label;
    };

    ModuleRefByPar<SumoScenarioManager> manager;
    osg::ref_ptr<osg::Group> layer;
    std::vector<Signal> signals;

    void addHead(Signal& signal);
    void addArrow(Signal& signal);
    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;

  public:
    virtual ~SumoTrafficLightOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
