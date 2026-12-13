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

/**
 * 2D canvas visualizer that renders unequipped SUMO vehicles and pedestrians.
 *
 * Displays icon markers for active SUMO traffic entities that do not have
 * bound OMNeT++ host mobility modules.
 */
class INET_API SumoTrafficCanvasVisualizer : public VisualizerBase
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    cGroupFigure *vehicleLayer = nullptr; ///< Canvas group layer holding unequipped vehicle markers.
    cGroupFigure *pedestrianLayer = nullptr; ///< Canvas group layer holding unequipped pedestrian markers.

    /**
     * Creates canvas figure layers for vehicle and pedestrian markers and binds to SumoScenarioManager.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Synchronizes canvas vehicle and pedestrian markers with the latest SumoScenarioManager snapshot.
     */
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
