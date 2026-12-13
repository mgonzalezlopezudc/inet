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

/**
 * 3D OpenSceneGraph visualizer that renders SUMO traffic light signal heads and movement arrows.
 */
class INET_API SumoTrafficLightOsgVisualizer : public VisualizerBase
{
  protected:
    /**
     * OSG drawable bindings for a single signalized SUMO movement.
     */
    struct Signal : SumoTrafficLightMovement {
        /**
         * Wraps a parsed SumoTrafficLightMovement with initially empty OSG drawable handles.
         *
         * @param movement Parsed traffic light movement geometry and metadata.
         */
        explicit Signal(SumoTrafficLightMovement&& movement) : SumoTrafficLightMovement(std::move(movement)) {}

        std::vector<osg::ref_ptr<osg::ShapeDrawable>> indicators; ///< Dynamic color-updated lamp, face, or arrow drawables.
        osg::ref_ptr<osgText::Text> label; ///< Dynamic 3D text label for pedestrian signal heads.
    };

    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    osg::ref_ptr<osg::Group> layer; ///< Top-level OSG group attached to the simulation scene.
    std::vector<Signal> signals; ///< Visualized traffic light movements and their OSG drawables.

    /**
     * Constructs a 3D post-mounted vehicular or pedestrian signal head for a movement.
     *
     * @param signal Signal descriptor whose indicator drawables and label are populated.
     */
    void addHead(Signal& signal);

    /**
     * Constructs a 3D ground-level movement arrow for a non-compact signalized movement.
     *
     * @param signal Signal descriptor whose arrow indicator drawables are populated.
     */
    void addArrow(Signal& signal);

    /**
     * Reads traffic light movements from the SUMO network and builds 3D signal nodes in the OSG scene.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Updates 3D signal lamp colors, pedestrian labels, and arrow indicators from the live snapshot.
     */
    virtual void refreshDisplay() const override;

  public:
    /**
     * Detaches and cleans up the OSG traffic light layer on destruction.
     */
    virtual ~SumoTrafficLightOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
