//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOROADNETWORKCANVASVISUALIZER_H
#define __INET_SUMOROADNETWORKCANVASVISUALIZER_H

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
namespace visualizer {

/**
 * 2D canvas visualizer that renders a SUMO road network from its `.net.xml` geometry.
 */
class INET_API SumoRoadNetworkCanvasVisualizer : public VisualizerBase
{
  protected:
    /**
     * Parses the configured SUMO network XML and creates canvas road/surface figures.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;
};

} // namespace visualizer
} // namespace inet

#endif
