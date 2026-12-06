//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICCANVASVISUALIZER_H
#define __INET_SUMOTRAFFICCANVASVISUALIZER_H

#include "inet/common/ModuleRefByPar.h"
#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {

class SumoScenarioManager;

namespace visualizer {

class INET_API SumoTrafficCanvasVisualizer : public VisualizerBase
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    cGroupFigure *vehicleLayer = nullptr;
    cGroupFigure *pedestrianLayer = nullptr;

    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
