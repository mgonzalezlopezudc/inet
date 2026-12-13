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

/**
 * 2D canvas visualizer that renders SUMO traffic light signal heads and movement arrows.
 */
class INET_API SumoTrafficLightCanvasVisualizer : public VisualizerBase
{
  protected:
    /**
     * Canvas figure bindings for a single signalized SUMO movement.
     */
    struct Movement : SumoTrafficLightMovement {
        /**
         * Wraps a parsed SumoTrafficLightMovement with initially null canvas figure pointers.
         *
         * @param movement Parsed traffic light movement geometry and metadata.
         */
        explicit Movement(SumoTrafficLightMovement&& movement) : SumoTrafficLightMovement(std::move(movement)) {}

        cLineFigure *arrow = nullptr; ///< Canvas movement arrow figure when rendered without a compact head.
        std::array<cOvalFigure *, 3> lamps = {}; ///< Red, yellow, and green lamp figures for a vehicular signal head.
        cRectangleFigure *pedestrianFace = nullptr; ///< Signal housing face colored for pedestrian crossing aspects.
        cTextFigure *pedestrianLabel = nullptr; ///< Text label inside a pedestrian signal head (`"W"`, `"S"`, or `"-"`).
    };

    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    std::vector<Movement> movements; ///< Visualized traffic light movements and their canvas figures.

    /**
     * Builds a vehicle or pedestrian signal head panel on the canvas layer.
     *
     * @param layer Parent canvas group figure receiving the signal head.
     * @param movement Movement descriptor whose figure pointers are populated.
     * @param position Projected canvas center position for the signal head.
     * @param name Figure name and tooltip label.
     */
    void addSignalHead(cGroupFigure& layer, Movement& movement, const cFigure::Point& position, const char *name);

    /**
     * Reads traffic light movements from the SUMO network and creates canvas signal figures.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Updates canvas signal head lamps, pedestrian indicators, and movement arrows from the live snapshot.
     */
    virtual void refreshDisplay() const override;
};

} // namespace visualizer
} // namespace inet

#endif
