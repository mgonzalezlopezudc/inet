// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/visualizer/canvas/scene/MaritimeCanvasVisualizer.h"

#include "inet/common/INETMath.h"

namespace inet {
namespace visualizer {

Define_Module(MaritimeCanvasVisualizer);

namespace {

using Point = cFigure::Point;
using Color = cFigure::Color;

const Color ice(222, 251, 255);
const Color aqua(91, 241, 224);
const Color slate(135, 181, 202);
const Color ink(4, 21, 39);
const Color amber(255, 190, 69);

cTextFigure *caption(cFigure *parent, Point position, const char *text, Color color, int size, cFigure::Anchor anchor = cFigure::ANCHOR_W)
{
    auto figure = new cTextFigure();
    figure->setPosition(position);
    figure->setAnchor(anchor);
    figure->setText(text);
    figure->setColor(color);
    figure->setFont({"DejaVu Sans", size, cFigure::FONT_BOLD});
    parent->addFigure(figure);
    return figure;
}

cLineFigure *line(cFigure *parent, Point start, Point end, Color color, double opacity = 1, double width = 1)
{
    auto figure = new cLineFigure();
    figure->setStart(start);
    figure->setEnd(end);
    figure->setLineColor(color);
    figure->setLineOpacity(opacity);
    figure->setLineWidth(width);
    parent->addFigure(figure);
    return figure;
}

void polygon(cFigure *parent, const std::vector<Point>& points, Color color, double opacity = 1)
{
    auto figure = new cPolygonFigure();
    figure->setPoints(points);
    figure->setOutlined(false);
    figure->setFilled(true);
    figure->setFillColor(color);
    figure->setFillOpacity(opacity);
    parent->addFigure(figure);
}

void ellipse(cFigure *parent, double x, double y, double rx, double ry, Color color, double opacity = 1)
{
    auto figure = new cOvalFigure();
    figure->setBounds({x - rx, y - ry, 2 * rx, 2 * ry});
    figure->setFilled(true);
    figure->setFillColor(color);
    figure->setFillOpacity(opacity);
    figure->setLineColor(color);
    figure->setLineOpacity(sqrt(opacity));
    parent->addFigure(figure);
}

} // namespace

void MaritimeCanvasVisualizer::initialize(int stage)
{
    MaritimeVisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL)
        return;

    auto canvas = visualizationTargetModule->getCanvas();
    scene = new cGroupFigure("maritime");
    scene->setTags((std::string("maritime ") + tags).c_str());
    scene->setZIndex(10);
    canvas->addFigure(scene);
    water = new cGroupFigure("water");
    scene->addFigure(water);
    clockText = caption(scene, {1056, 48}, "", ice, 16, cFigure::ANCHOR_E);
}

void MaritimeCanvasVisualizer::preDelete(cComponent *root)
{
    if (scene) {
        if (auto target = findModuleByPath(par("visualizationTargetModule")))
            delete target->getCanvas()->removeFigure(scene);
        scene = nullptr;
    }
    MaritimeVisualizerBase::preDelete(root);
}

void MaritimeCanvasVisualizer::removeContact(int id)
{
    auto it = contacts.find(id);
    if (it != contacts.end()) {
        delete scene->removeFigure(it->second.marker);
        delete scene->removeFigure(it->second.trail);
        delete scene->removeFigure(it->second.plumb);
        contacts.erase(it);
    }
}

cFigure::Point MaritimeCanvasVisualizer::project(const Coord& p) const
{
    // Fit the rotated unit square to the same chart at every azimuth.
    double u = (p.x - 0.5) / (cosine + sine);
    double v = (p.y - 0.5) / (cosine + sine);
    return {550 + 868 * (u * cosine + v * sine), 256 + 264 * (u * sine - v * cosine) + 264 * p.z};
}

void MaritimeCanvasVisualizer::drawWater() const
{
    while (water->getNumFigures())
        delete water->removeFigure(0);

    Point left = project({0, 0, 0});
    Point right = project({1, 1, 0});
    Point front = project({1, 0, 0});
    Point back = project({0, 1, 0});
    // Intersect each screen column with the rear and front surface edges.
    // The texture is illustrative and uses no simulation random numbers.
    cFigure::Pixmap pixels(1100, 740);
    auto edge = [&](double x, Point corner) {
        Point side = x < corner.x ? left : right;
        return corner.y + (side.y - corner.y) * (x - corner.x) / (side.x - corner.x);
    };
    for (int x = 0; x < pixels.getWidth(); x++) {
        double u = x + 0.5;
        double top = edge(u, back);
        double rim = edge(u, front);
        for (int y = 0; y < pixels.getHeight(); y++) {
            double v = y + 0.5;
            double glow = exp(-pow((u - 540) / 490, 2) - pow((v - 310) / 320, 2));
            Color color(4 + 3 * glow, 12 + 23 * glow, 26 + 32 * glow);
            if (u > left.x && u < right.x && v >= top && v < rim + 264) {
                double d = (v - rim) / 264;
                double ray = u + v * 0.34;
                double light = 0.5 + 0.25 * sin(ray * 0.069 + sin(ray * 0.14)) + 0.25 * sin(ray * 0.027);
                if (d < 0) {
                    double swell = sin(0.23 * v + 1.7 * sin(u * 0.028) + sin(u * 0.07 + v * 0.16));
                    double ripple = sin(1.7 * v + sin(u * 0.17 + v * 0.41) + 2 * swell);
                    double sun = exp(-pow((u - 430 + 0.6 * (v - 200)) / 130, 2));
                    double shine = sun * pow(0.5 + 0.5 * ripple, 6) * (0.65 + 0.35 * swell);
                    double intensity = 0.46 + light * 0.19 + swell * 0.09 + ripple * 0.06 + sun * 0.19;
                    color = Color(6 + 190 * shine, 57 + 139 * intensity + 55 * shine, 95 + 116 * intensity + 42 * shine);
                }
                else {
                    double intensity = (0.48 + 0.52 * light) * (u < front.x ? 1 : 0.69) * exp(-3 * d);
                    color = Color(5 + 7 * intensity, 25 + 136 * intensity, 54 + 136 * intensity);
                }
            }
            pixels.setPixel(x, y, color);
        }
    }
    auto background = new cPixmapFigure("ocean");
    background->setPixmap(pixels);
    background->setAnchor(cFigure::ANCHOR_NW);
    water->addFigure(background);

    // Draw the survey grid at the lower depth limit.
    for (int i = 0; i <= 20; i++) {
        double t = i / 20.0;
        double opacity = i % 5 == 0 ? 0.35 : 0.11;
        line(water, project({0, t, 1}), project({1, t, 1}), aqua, opacity);
        line(water, project({t, 0, 1}), project({t, 1, 1}), aqua, opacity);
    }
    for (auto corner : {left, right, back, front})
        line(water, corner, {corner.x, corner.y + 264}, aqua, 0.42);
    for (auto corner : {left, right}) {
        line(water, corner, front, ice, 0.9, 1.5);
        line(water, corner, back, aqua, 0.85);
    }
    for (int i = 0; i <= 4; i++) {
        double y = left.y + 66 * i;
        line(water, {left.x - 12, y}, {left.x, y}, aqua);
        caption(water, {left.x - 20, y}, opp_stringf("%g m", extent.z * i / 4).c_str(), slate, 10, cFigure::ANCHOR_E);
    }

    // Orientation key for the two horizontal chart axes.
    Point center(974, 604);
    Point xAxis(cosine, sine);
    Point yAxis(sine, -cosine);
    ellipse(water, center.x, center.y, 37, 37, slate, 0.06);
    line(water, center, center + xAxis * 36, aqua, 1, 2)->setEndArrowhead(cFigure::ARROW_TRIANGLE);
    line(water, center, center + yAxis * 36, ice, 1, 2)->setEndArrowhead(cFigure::ARROW_TRIANGLE);
    caption(water, center + xAxis * 50, "X", aqua, 10, cFigure::ANCHOR_CENTER);
    caption(water, center + yAxis * 50, "Y", ice, 10, cFigure::ANCHOR_CENTER);

    line(water, {44, 32}, {44, 64}, aqua, 1, 5);
    caption(water, {61, 48}, "Ocean survey", ice, 21);
    caption(water, {44, 700}, opp_stringf("X   %g m      /      Y   %g m      /      DEPTH   %g m", extent.x, extent.y, extent.z).c_str(), slate, 10);
    caption(water, {1056, 700}, opp_stringf("AZIMUTH   %g°", azimuth).c_str(), aqua, 10, cFigure::ANCHOR_E);
    line(water, {44, 86}, {1056, 86}, slate, 0.24);
    line(water, {44, 670}, {1056, 670}, slate, 0.24);
}

void MaritimeCanvasVisualizer::drawMarker(Contact& contact, Role role, cModule *module) const
{
    Color accent = role == VEHICLE || role == BUOY ? amber : aqua;
    contact.trail = new cPolylineFigure("trail");
    contact.trail->setLineColor(accent);
    contact.trail->setLineWidth(2.5);
    contact.trail->setLineOpacity(0.9);
    scene->addFigure(contact.trail);
    contact.plumb = line(scene, {}, {}, ice, 0.6);
    contact.plumb->setLineStyle(cFigure::LINE_DASHED);

    contact.marker = new cGroupFigure("contact");
    scene->addFigure(contact.marker);
    contact.marker->setAssociatedObject(module);
    contact.marker->setZIndex(1);
    if (role == VEHICLE) {
        // A visual depth cue down to the grid, independent of any radio model.
        contact.beam = new cGroupFigure("downlight");
        contact.marker->addFigure(contact.beam);
        for (int radius = 15; radius <= 45; radius += 5)
            polygon(contact.beam, {{-5, 0}, {5, 0}, {double(radius), 100}, {-double(radius), 100}}, amber, 0.035);
        ellipse(contact.beam, 0, 100, 45, 10, amber, 0.19);
        ellipse(contact.beam, 0, 100, 20, 5, amber, 0.36);
    }
    auto marker = contact.symbol = new cGroupFigure("symbol");
    contact.marker->addFigure(marker);
    ellipse(marker, 0, 0, 41, 13, accent, 0.11);
    ellipse(marker, 0, 0, 29, 9, accent, 0.25);
    switch (role) {
        case VESSEL:
            polygon(marker, {{-43, -13}, {18, -7}, {48, -14}, {32, 1}, {14, 6}, {-35, 0}}, ink);
            polygon(marker, {{-43, -13}, {-19, -20}, {48, -14}, {18, -7}}, slate);
            polygon(marker, {{-43, -13}, {18, -7}, {18, 1}, {-38, -5}}, ice);
            polygon(marker, {{18, -7}, {48, -14}, {38, -5}, {18, 1}}, aqua);
            polygon(marker, {{-24, -25}, {5, -23}, {7, -11}, {-25, -14}}, ice);
            polygon(marker, {{5, -23}, {16, -26}, {17, -15}, {7, -11}}, slate);
            polygon(marker, {{-24, -25}, {-13, -29}, {16, -26}, {5, -23}}, aqua);
            line(marker, {-21, -21}, {2, -19}, ink, 1, 4);
            for (int x = -17; x <= -2; x += 5)
                line(marker, {double(x), -23}, {double(x), -17}, ice);
            for (int x = -30; x <= 10; x += 8)
                ellipse(marker, x, -5 + x * 0.1, 1.4, 1.4, ink);
            line(marker, {-10, -27}, {-10, -42}, ice, 1, 2);
            line(marker, {-17, -36}, {-3, -36}, ice, 1, 2);
            ellipse(marker, -10, -42, 2, 2, amber);
            break;
        case BUOY:
            ellipse(marker, 0, 0, 15, 6, ink);
            ellipse(marker, 0, -4, 16, 5, amber);
            polygon(marker, {{-8, -4}, {-4, -26}, {4, -26}, {8, -4}}, amber);
            line(marker, {-6, -12}, {6, -12}, ink, 1, 4);
            ellipse(marker, 0, -29, 12, 12, amber, 0.12);
            ellipse(marker, 0, -29, 4, 4, ice);
            break;
        case VEHICLE:
            polygon(marker, {{-28, 0}, {-33, -14}, {-15, -3}, {-15, 3}, {-33, 14}}, amber);
            ellipse(marker, 0, 0, 28, 9, amber);
            polygon(marker, {{-11, 2}, {4, 2}, {-16, 15}}, ink);
            line(marker, {13, -8}, {13, 8}, ink, 1, 4);
            line(marker, {-17, -4}, {8, -4}, ice, 0.9, 2);
            ellipse(marker, 23, -1, 3, 3, ice);
            break;
        case SENSOR:
            line(marker, {-13, 4}, {0, -13}, ice, 1, 3);
            line(marker, {13, 4}, {0, -13}, ice, 1, 3);
            ellipse(marker, 0, -11, 10, 7, ink);
            ellipse(marker, 0, -15, 10, 5, aqua);
            ellipse(marker, 0, -15, 4, 2, ice);
            break;
        default:
            throw cRuntimeError("Unknown maritime role");
    }
    polygon(contact.marker, {{-74, 19}, {74, 19}, {74, 45}, {-74, 45}}, ink);
    line(contact.marker, {-73, 19}, {-73, 45}, accent, 1, 3);
    contact.label = caption(contact.marker, {0, 32}, "", ice, 10, cFigure::ANCHOR_CENTER);
}

void MaritimeCanvasVisualizer::refreshDisplay() const
{
    if (!scene)
        return;
    double angle = par("azimuth");
    bool rotated = angle != azimuth;
    if (rotated) {
        if (!(angle >= 0 && angle <= 90))
            throw cRuntimeError("azimuth must be between 0 and 90 degrees");
        azimuth = angle;
        cosine = cos(math::deg2rad(angle));
        sine = sin(math::deg2rad(angle));
        drawWater();
    }
    clockText->setText(opp_stringf("T + %06.1f s", simTime().dbl()).c_str());
    for (auto& entry : tracks) {
        auto& track = entry.second;
        if (!rotated && !track.dirty)
            continue;
        track.dirty = false;
        auto module = getSimulation()->getModule(entry.first);
        if (!module)
            continue;
        auto& contact = contacts[entry.first];
        if (!contact.marker)
            drawMarker(contact, track.role, module);
        contact.marker->setVisible(!track.samples.empty());
        contact.trail->setVisible(track.samples.size() > 1);
        contact.plumb->setVisible(!track.samples.empty());
        if (track.samples.empty())
            continue;
        const auto& p = track.samples.back();
        Point point = project(p);
        contact.marker->setTransform(cFigure::Transform().translate(point));
        if (contact.beam) {
            double height = project({p.x, p.y, 1}).y - point.y;
            contact.beam->setVisible(height > 1);
            if (height > 1)
                contact.beam->setTransform(cFigure::Transform().scale(height / 100));
        }
        contact.plumb->setStart(project({p.x, p.y, 0}));
        contact.plumb->setEnd(point);
        const char *name = getContactName(module);
        contact.label->setText(opp_stringf("%s   %.0f m", name, fabs(p.z * extent.z)).c_str());
        if (track.samples.size() > 1) {
            std::vector<Point> points;
            for (const auto& sample : track.samples)
                points.push_back(project(sample));
            contact.trail->setPoints(points);
            bool leftward = points.back().x < points[points.size() - 2].x;
            contact.symbol->setTransform(cFigure::Transform().scale(leftward ? -1 : 1, 1));
        }
    }
}

} // namespace visualizer
} // namespace inet
