//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/SumoRoadNetworkCanvasVisualizer.h"

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

namespace inet {
namespace visualizer {

Define_Module(SumoRoadNetworkCanvasVisualizer);

void SumoRoadNetworkCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displayRoadNetwork").boolValue())
        return;

    auto geometry = SumoRoadGeometry::parse(par("roadNetwork").xmlValue());
    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto project = [projection](const SumoRoadGeometry::Shape& shape) {
        std::vector<cFigure::Point> points;
        for (const auto& point : shape.points)
            points.push_back(projection->computeCanvasPoint(point));
        return points;
    };
    auto layer = new cGroupFigure("sumoRoadNetwork");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    for (const auto& shape : geometry.junctions) {
        auto figure = new cPolygonFigure(shape.id.c_str());
        figure->setPoints(project(shape));
        figure->setLineColor(cFigure::Color("gray"));
        figure->setTags(tags);
        layer->addFigure(figure);
    }
    for (const auto& shape : geometry.lanes) {
        auto figure = new cPolylineFigure(shape.id.c_str());
        figure->setPoints(project(shape));
        figure->setLineColor(cFigure::Color("dimgray"));
        figure->setTags(tags);
        layer->addFigure(figure);
    }
}

} // namespace visualizer
} // namespace inet
