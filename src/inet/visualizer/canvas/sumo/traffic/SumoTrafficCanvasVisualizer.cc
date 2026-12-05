//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/traffic/SumoTrafficCanvasVisualizer.h"

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficCanvasVisualizer);

void SumoTrafficCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL || !par("displayVehicleMarkers").boolValue())
        return;

    manager.reference(this, "sumoManagerModule", true);
    vehicleLayer = new cGroupFigure("sumoTrafficVehicles");
    vehicleLayer->setZIndex(par("zIndex"));
    visualizationTargetModule->getCanvas()->addFigure(vehicleLayer);
}

void SumoTrafficCanvasVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (vehicleLayer == nullptr || !manager)
        return;

    const auto& vehicles = manager->getSnapshot().vehicles;
    for (int i = vehicleLayer->getNumFigures() - 1; i >= 0; --i) {
        auto figure = vehicleLayer->getFigure(i);
        const char *id = figure->getName();
        if (vehicles.count(id) == 0 || manager->isVehicleBound(id))
            delete vehicleLayer->removeFigure(figure);
    }

    auto projection = CanvasProjection::getCanvasProjection(visualizationTargetModule->getCanvas());
    for (const auto& [id, state] : vehicles) {
        if (manager->isVehicleBound(id))
            continue;
        auto marker = static_cast<cOvalFigure *>(vehicleLayer->getFigure(id.c_str()));
        if (marker == nullptr) {
            marker = new cOvalFigure(id.c_str());
            marker->setTags(tags);
            marker->setTooltip(id.c_str());
            marker->setFilled(true);
            marker->setFillColor(cFigure::Color("dodgerblue"));
            marker->setLineColor(cFigure::Color("navy"));
            vehicleLayer->addFigure(marker);
        }
        auto point = projection->computeCanvasPoint(state.position);
        marker->setBounds(cFigure::Rectangle(point.x - 4, point.y - 4, 8, 8));
    }
}

} // namespace visualizer
} // namespace inet
