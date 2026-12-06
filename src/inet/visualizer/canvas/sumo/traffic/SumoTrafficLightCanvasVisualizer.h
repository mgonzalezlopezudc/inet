//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H
#define __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H

#include <array>
#include <map>

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"
#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

namespace inet {

class SumoScenarioManager;

namespace visualizer {

class INET_API SumoTrafficLightCanvasVisualizer : public VisualizerBase
{
  protected:
    struct Movement {
        std::string controller;
        std::string incomingLane;
        std::string outgoingLane;
        int signalIndex;
        bool isPedestrian;
        cLineFigure *arrow = nullptr;
        std::array<cOvalFigure *, 3> lamps = {};
        cRectangleFigure *pedestrianFace = nullptr;
        cTextFigure *pedestrianLabel = nullptr;
    };

    using LaneMap = std::map<std::string, const SumoRoadGeometry::Lane *>;

    ModuleRefByPar<SumoScenarioManager> manager;
    std::vector<Movement> movements;

    std::vector<Movement> readMovements(const cXMLElement *network, const LaneMap& lanes);
    void addSignalHead(cGroupFigure& layer, Movement& movement, const cFigure::Point& position, const char *name);
    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
