//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H
#define __INET_SUMOTRAFFICLIGHTCANVASVISUALIZER_H

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"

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
        cLineFigure *figure;
    };

    ModuleRefByPar<SumoScenarioManager> manager;
    std::vector<Movement> movements;

    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
