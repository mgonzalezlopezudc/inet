//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H
#define __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H

#include <array>

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"
#include "inet/visualizer/base/sumo/SumoTrafficLightVisualization.h"

namespace inet {

class SumoScenarioManager;

namespace visualizer {

class INET_API SumoTrafficLightCanvasVisualizer : public VisualizerBase
{
  protected:
    struct Movement : SumoTrafficLightMovement {
        explicit Movement(SumoTrafficLightMovement&& movement) : SumoTrafficLightMovement(std::move(movement)) {}

        cLineFigure *arrow = nullptr;
        std::array<cOvalFigure *, 3> lamps = {};
        cRectangleFigure *pedestrianFace = nullptr;
        cTextFigure *pedestrianLabel = nullptr;
    };

    ModuleRefByPar<SumoScenarioManager> manager;
    std::vector<Movement> movements;

    void addSignalHead(cGroupFigure& layer, Movement& movement, const cFigure::Point& position, const char *name);
    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
