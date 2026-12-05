//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOROADNETWORKCANVASVISUALIZER_H
#define __INET_SUMOROADNETWORKCANVASVISUALIZER_H

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API SumoRoadNetworkCanvasVisualizer : public VisualizerBase
{
  protected:
    virtual void initialize(int stage) override;
};

} // namespace visualizer
} // namespace inet

#endif
