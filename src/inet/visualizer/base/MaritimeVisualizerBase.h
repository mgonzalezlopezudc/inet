// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARITIMEVISUALIZERBASE_H
#define __INET_MARITIMEVISUALIZERBASE_H

#include <deque>
#include <map>

#include "inet/visualizer/base/VisualizerBase.h"
#include "inet/visualizer/util/ModuleFilter.h"

namespace inet {
namespace visualizer {

class INET_API MaritimeVisualizerBase : public VisualizerBase, public cListener
{
  protected:
    enum Role { VESSEL, BUOY, VEHICLE, SENSOR, NUM_ROLES };

    struct Track {
        Role role;
        std::deque<Coord> samples;
        bool dirty = true;
    };

    ModuleFilter filters[NUM_ROLES];
    mutable std::map<int, Track> tracks;
    Coord origin;
    Coord extent;
    int trailLength = 0;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    virtual void removeContact(int id) = 0;
    const char *getContactName(cModule *module) const;
};

} // namespace visualizer
} // namespace inet

#endif
