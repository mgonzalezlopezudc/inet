// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/visualizer/base/MaritimeVisualizerBase.h"

#include "inet/mobility/contract/IMobility.h"

namespace inet {
namespace visualizer {

void MaritimeVisualizerBase::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL)
        return;

    filters[VESSEL].setPattern(par("vesselFilter"));
    filters[BUOY].setPattern(par("buoyFilter"));
    filters[VEHICLE].setPattern(par("vehicleFilter"));
    filters[SENSOR].setPattern(par("sensorFilter"));
    origin = Coord(par("minX"), par("minY"), par("surfaceZ"));
    extent = Coord(par("extentX"), par("extentY"), par("depth"));
    trailLength = par("trailLength");
    if (extent.x <= 0 || extent.y <= 0 || extent.z <= 0 || trailLength < 0)
        throw cRuntimeError("Maritime extents and depth must be positive and trailLength must be nonnegative");

    visualizationTargetModule->getCanvas()->setAnimationSpeed(par("animationSpeed"), this);
    visualizationSubjectModule->subscribe(IMobility::mobilityStateChangedSignal, this);
    visualizationSubjectModule->subscribe(PRE_MODEL_CHANGE, this);
}

const char *MaritimeVisualizerBase::getContactName(cModule *module) const
{
    auto node = strcmp(module->getName(), "mobility") == 0 ? module->getParentModule() : module;
    const char *name = node->getDisplayName();
    return name && *name ? name : node->getFullName();
}

void MaritimeVisualizerBase::preDelete(cComponent *root)
{
    if (visualizationSubjectModule) {
        if (auto subject = findModuleByPath(par("visualizationSubjectModule"))) {
            subject->unsubscribe(IMobility::mobilityStateChangedSignal, this);
            subject->unsubscribe(PRE_MODEL_CHANGE, this);
        }
        if (auto target = findModuleByPath(par("visualizationTargetModule")))
            target->getCanvas()->setAnimationSpeed(0, this);
    }
    VisualizerBase::preDelete(root);
}

void MaritimeVisualizerBase::receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details)
{
    Enter_Method_Silent();
    int id = source->getId();
    if (signal == PRE_MODEL_CHANGE) {
        auto it = tracks.find(id);
        if (it != tracks.end() && dynamic_cast<cPreModuleDeleteNotification *>(object)) {
            removeContact(id);
            tracks.erase(it);
        }
        return;
    }

    auto mobility = dynamic_cast<IMobility *>(source);
    if (!mobility)
        return;
    auto it = tracks.find(id);
    if (it == tracks.end()) {
        int role = 0;
        while (role < NUM_ROLES && !filters[role].matches(check_and_cast<cModule *>(source)))
            role++;
        if (role == NUM_ROLES)
            return;
        it = tracks.emplace(id, Track{static_cast<Role>(role), {}}).first;
    }

    // Sample at the notification, never in refreshDisplay() where polling
    // a moving model can advance it and emit additional signals.
    auto& track = it->second;
    Coord p = mobility->getCurrentPosition() - origin;
    Coord normalized(p.x / extent.x, p.y / extent.y, -p.z / extent.z);
    if (!(normalized.x >= 0 && normalized.x <= 1 && normalized.y >= 0 && normalized.y <= 1 && normalized.z >= 0 && normalized.z <= 1))
        track.samples.clear();
    else if (track.samples.empty() || track.samples.back() != normalized) {
        track.samples.push_back(normalized);
        if (track.samples.size() > static_cast<size_t>(std::max(1, trailLength)))
            track.samples.pop_front();
    }
    track.dirty = true;
}

} // namespace visualizer
} // namespace inet
