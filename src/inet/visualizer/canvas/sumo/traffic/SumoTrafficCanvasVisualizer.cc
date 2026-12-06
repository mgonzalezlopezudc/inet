//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/traffic/SumoTrafficCanvasVisualizer.h"

#include <cmath>

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficCanvasVisualizer);

void SumoTrafficCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL)
        return;

    bool displayVehicles = par("displayVehicleMarkers");
    bool displayPedestrians = par("displayPedestrianMarkers");
    if (displayVehicles || displayPedestrians) {
        manager.reference(this, "sumoManagerModule", true);
        auto addLayer = [this](const char *name, double zIndex) {
            auto layer = new cGroupFigure(name);
            layer->setZIndex(zIndex);
            visualizationTargetModule->getCanvas()->addFigure(layer);
            return layer;
        };
        if (displayVehicles)
            vehicleLayer = addLayer("sumoTrafficVehicles", par("zIndex"));
        if (displayPedestrians)
            pedestrianLayer = addLayer("sumoTrafficPedestrians", par("pedestrianZIndex"));
    }
}

template<typename Samples, typename IsBound>
static void refreshMarkers(cGroupFigure& layer, const Samples& samples, IsBound isBound,
        const CanvasProjection& projection, const char *tags, const char *imageName)
{
    for (int i = layer.getNumFigures() - 1; i >= 0; --i) {
        auto figure = layer.getFigure(i);
        const char *id = figure->getName();
        if (samples.count(id) == 0 || isBound(id))
            delete layer.removeFigure(figure);
    }

    for (const auto& [id, state] : samples) {
        if (isBound(id))
            continue;
        auto marker = static_cast<cPanelFigure *>(layer.getFigure(id.c_str()));
        if (marker == nullptr) {
            // Match the fixed screen size of Qtenv's equipped-host icons.
            marker = new cPanelFigure(id.c_str());
            auto image = new cImageFigure("icon");
            image->setTags(tags);
            image->setTooltip(id.c_str());
            image->setImageName(imageName);
            image->setAnchor(cFigure::ANCHOR_CENTER);
            marker->addFigure(image);
            layer.addFigure(marker);
        }
        auto point = projection.computeCanvasPoint(state.position);
        double heading = math::deg2rad(state.heading);
        auto direction = projection.computeCanvasDirection(state.position, Coord(std::sin(heading), std::cos(heading), 0));
        double angle = std::atan2(direction.y, direction.x);
        marker->setPosition(point);
        marker->setTransform(cFigure::Transform().rotate(angle));
    }
}

void SumoTrafficCanvasVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!manager)
        return;

    auto projection = CanvasProjection::getCanvasProjection(visualizationTargetModule->getCanvas());
    const auto& snapshot = manager->getSnapshot();
    if (vehicleLayer != nullptr)
        refreshMarkers(*vehicleLayer, snapshot.vehicles, [this](const std::string& id) { return manager->isVehicleBound(id); },
            *projection, tags, par("vehicleIcon").stringValue());
    if (pedestrianLayer != nullptr)
        refreshMarkers(*pedestrianLayer, snapshot.pedestrians.samples, [this](const std::string& id) { return manager->isPedestrianBound(id); },
            *projection, tags, par("pedestrianIcon").stringValue());
}

} // namespace visualizer
} // namespace inet
