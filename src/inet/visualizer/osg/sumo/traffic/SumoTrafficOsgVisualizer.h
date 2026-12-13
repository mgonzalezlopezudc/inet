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

/**
 * 3D OpenSceneGraph visualizer that renders unequipped SUMO vehicles and pedestrians.
 *
 * Maintains 3D marker transforms for active SUMO entities that are not bound to
 * OMNeT++ host mobility modules.
 */
class INET_API SumoTrafficOsgVisualizer : public VisualizerBase
{
  protected:
    /**
     * Shared 3D marker model and active entity transform map for one traffic category.
     */
    struct TrafficLayer {
        osg::ref_ptr<osg::Group> group; ///< OSG group containing active entity transforms for this layer.
        osg::ref_ptr<osg::Node> model; ///< Shared prototype 3D mesh instanced for each entity marker.
        mutable std::map<std::string, osg::ref_ptr<osg::PositionAttitudeTransform>> markers; ///< Active transforms keyed by SUMO entity ID.
    };

    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    osg::ref_ptr<osg::Group> layer; ///< Top-level OSG group attached to the simulation scene.
    TrafficLayer vehicles; ///< OSG layer and marker cache for unequipped SUMO vehicles.
    TrafficLayer pedestrians; ///< OSG layer and marker cache for unequipped SUMO pedestrians.

    /**
     * Reconciles a 3D marker layer with the current SUMO sample map, skipping bound hosts.
     *
     * @tparam Samples Associative container mapping entity IDs to state structs with `position` and `heading`.
     * @tparam IsBound Predicate returning true when a SUMO entity ID is bound to an OMNeT++ host.
     * @param traffic Target OSG traffic layer and marker cache.
     * @param samples Current SUMO entity samples from the snapshot.
     * @param isBound Predicate used to exclude entities already represented by equipped hosts.
     */
    template<typename Samples, typename IsBound>
    static void refreshTraffic(const TrafficLayer& traffic, const Samples& samples, IsBound isBound);

    /**
     * Builds prototype 3D vehicle/pedestrian models and attaches the traffic layer to the OSG scene.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Updates 3D vehicle and pedestrian marker poses from the current SumoScenarioManager snapshot.
     */
    virtual void refreshDisplay() const override;

  public:
    /**
     * Detaches and cleans up the OSG traffic layer on destruction.
     */
    virtual ~SumoTrafficOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
