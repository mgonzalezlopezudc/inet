//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOROADNETWORKOSGVISUALIZER_H
#define __INET_SUMOROADNETWORKOSGVISUALIZER_H

#include <osg/Group>

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
namespace visualizer {

/**
 * 3D OpenSceneGraph visualizer that renders a SUMO road network from its `.net.xml` geometry.
 */
class INET_API SumoRoadNetworkOsgVisualizer : public VisualizerBase
{
  protected:
    osg::ref_ptr<osg::Group> layer; ///< Root OSG group holding the generated road network geometry.

    /**
     * Parses the configured SUMO network XML and attaches road surface meshes to the OSG scene.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

  public:
    /**
     * Detaches and cleans up the OSG road network layer on destruction.
     */
    virtual ~SumoRoadNetworkOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
