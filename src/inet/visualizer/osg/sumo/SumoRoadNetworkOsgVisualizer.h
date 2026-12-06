//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOROADNETWORKOSGVISUALIZER_H
#define __INET_SUMOROADNETWORKOSGVISUALIZER_H

#include <osg/Group>

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API SumoRoadNetworkOsgVisualizer : public VisualizerBase
{
  protected:
    osg::ref_ptr<osg::Group> layer;

    virtual void initialize(int stage) override;

  public:
    virtual ~SumoRoadNetworkOsgVisualizer();
};

} // namespace visualizer
} // namespace inet

#endif
