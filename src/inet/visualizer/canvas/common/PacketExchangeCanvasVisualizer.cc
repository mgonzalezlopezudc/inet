//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/common/PacketExchangeCanvasVisualizer.h"

#include <algorithm>
#include <cstdio>

#include "inet/common/figures/BoxedLabelFigure.h"

namespace inet {
namespace visualizer {

Define_Module(PacketExchangeCanvasVisualizer);

void PacketExchangeCanvasVisualizer::initialize(int stage)
{
    PacketExchangeVisualizerBase::initialize(stage);
    if (stage != INITSTAGE_LOCAL || startSignal == SIMSIGNAL_NULL)
        return;

    serviceName = par("serviceName").stdstringValue();
    color = cFigure::Color(par("lineColor").stringValue());
    lineWidth = par("lineWidth");
    bend = par("bend");
    displayDelays = par("displayDelays");
    auto canvas = visualizationTargetModule->getCanvas();
    canvasProjection = CanvasProjection::getCanvasProjection(canvas);
    layer = new cGroupFigure(getFullName());
    layer->setTags(tags);
    layer->insertBelow(canvas->getSubmodulesLayer());
    if (par("displayCounters"))
        createPanel();

    pulse = new cOvalFigure("sender");
    pulse->setLineColor(color);
    pulse->setLineWidth(2);
    pulse->setVisible(false);
    layer->addFigure(pulse);
}

void PacketExchangeCanvasVisualizer::preDelete(cComponent *root)
{
    if (layer)
        delete layer->getParentFigure()->removeFigure(layer);
    PacketExchangeVisualizerBase::preDelete(root);
}

void PacketExchangeCanvasVisualizer::createPanel()
{
    double x, y;
    if (sscanf(par("panelPosition").stringValue(), "%lf %lf", &x, &y) != 2)
        throw cRuntimeError("panelPosition requires x and y canvas coordinates");
    cFigure::Point position(x + par("panelIndex").intValue() * 200, y);
    auto card = new cRectangleFigure("counters");
    card->setBounds({position.x, position.y, 190, 80});
    card->setCornerRadius(8);
    card->setFilled(true);
    card->setFillColor(cFigure::WHITE);
    card->setLineColor(cFigure::Color("#cddbe2"));
    layer->addFigure(card);
    auto label = [=](int y, cFigure::Color ink, bool bold) {
        auto text = new cTextFigure();
        text->setPosition(position + cFigure::Point(12, y));
        text->setFont(cFigure::Font("Sans", bold ? 11 : 9, bold ? cFigure::FONT_BOLD : 0));
        text->setColor(ink);
        card->addFigure(text);
        return text;
    };
    label(7, color, true)->setText(serviceName.empty() ? par("startSignal").stringValue() : serviceName.c_str());
    counts = label(31, cFigure::Color("#16334b"), false);
    latest = label(53, cFigure::Color("#496479"), false);
    latest->setText(endSignal == SIMSIGNAL_NULL ? "Sender only" : "Awaiting reception");
}

void PacketExchangeCanvasVisualizer::recordDelivery(const Submission& submission, cModule *origin, cModule *receiver)
{
    const auto& name = serviceName.empty() ? submission.name : serviceName;
    auto delay = opp_stringf("%.3f ms", (simTime() - submission.time).dbl() * 1000);
    auto tooltip = submission.name + "  (" + std::to_string(submission.bitLength) + " b)  " +
            origin->getFullName() + " → " + receiver->getFullName() + "\nTree " + std::to_string(submission.treeId) +
            "  ·  submitted " + submission.time.str() + " s  ·  received " + simTime().str() + " s";
    if (latest) {
        latest->setText(("Last delay   " + delay).c_str());
        latest->setTooltip(tooltip.c_str());
    }

    auto previous = std::find_if(deliveries.begin(), deliveries.end(), [&](const auto& item) {
        return item.originId == origin->getId() && item.receiverId == receiver->getId();
    });
    if (previous != deliveries.end() || deliveries.size() == maxExchanges) {
        auto removed = previous != deliveries.end() ? previous : deliveries.begin();
        delete layer->removeFigure(removed->arrow);
        deliveries.erase(removed);
    }
    auto arrow = new cPolylineFigure("delivery");
    arrow->setTooltip(tooltip.c_str());
    arrow->setSmooth(true);
    arrow->setLineWidth(lineWidth);
    arrow->setLineColor(color);
    arrow->setEndArrowhead(cFigure::ARROW_TRIANGLE);
    layer->addFigure(arrow);
    cPanelFigure *label = nullptr;
    if (displayDelays) {
        label = new cPanelFigure("delay");
        auto badge = new BoxedLabelFigure("badge");
        badge->setFont(cFigure::Font("Sans", 9, cFigure::FONT_BOLD));
        badge->setText((name + "  " + delay).c_str());
        badge->setLabelColor(color);
        badge->setLineColor(color);
        badge->setBackgroundColor(cFigure::WHITE);
        badge->setTooltip(tooltip.c_str());
        label->addFigure(badge);
        label->setAnchorPoint(badge->getBounds().getCenter());
        label->setZIndex(1);
        arrow->addFigure(label);
    }
    deliveries.push_back({origin->getId(), receiver->getId(), simTime(), arrow, label});
}

cFigure::Point PacketExchangeCanvasVisualizer::getCanvasPosition(const cModule *node) const
{
    // Layout positions are already in canvas coordinates. Project mobile
    // nodes from their current pose, even before Qtenv updates their icons.
    if (!node->getSubmodule("mobility"))
        return getEnvir()->getSubmoduleBounds(node).getCenter();
    return canvasProjection->computeCanvasPoint(getPosition(node));
}

void PacketExchangeCanvasVisualizer::refreshDelivery(const Delivery& delivery) const
{
    auto origin = getSimulation()->getModule(delivery.originId);
    auto receiver = getSimulation()->getModule(delivery.receiverId);
    double age = (simTime() - delivery.time) / fadeOutTime;
    auto arrow = delivery.arrow;
    arrow->setVisible(origin && receiver && age < 1);
    if (!arrow->isVisible())
        return;

    auto start = getCanvasPosition(origin);
    auto end = getCanvasPosition(receiver);
    auto delta = end - start;
    auto bounds = getEnvir()->getSubmoduleBounds(receiver);
    double gap = std::max(16.0, std::max(bounds.width, bounds.height)) * 0.65;
    double opacity = 1 - age * age;
    arrow->setLineOpacity(opacity);
    if (delta.getLength() < 2 * gap) {
        // A passing car and the roadside station may share a canvas position.
        // Loop above the icons so the arrowhead stays visible even at zero range.
        arrow->setPoints({start, start + cFigure::Point(2 * gap, -3 * gap),
                end + cFigure::Point(-2 * gap, -3 * gap), end + cFigure::Point(0, -gap)});
        if (delivery.label)
            delivery.label->setVisible(false);
        return;
    }
    auto control = (start + end) / 2 + cFigure::Point(delta.y, -delta.x) * bend;
    auto tangent = end - control;
    auto tip = end - tangent * (gap / tangent.getLength());
    arrow->setPoints({start, control, tip});
    if (delivery.label) {
        delivery.label->setVisible(delta.getLength() > 5 * gap);
        delivery.label->setPosition((start + control * 2 + tip) / 4);
        static_cast<BoxedLabelFigure *>(delivery.label->getFigure(0))->setOpacity(opacity);
    }
}

void PacketExchangeCanvasVisualizer::refreshDisplay() const
{
    PacketExchangeVisualizerBase::refreshDisplay();
    if (!layer)
        return;
    if (counts)
        counts->setText((std::to_string(submitted) + " issued" +
                (endSignal == SIMSIGNAL_NULL ? "" : "  /  " + std::to_string(received) + " received")).c_str());
    if (submissions.empty())
        return;
    const auto& last = submissions.back();
    auto sender = getSimulation()->getModule(last.originId);
    double age = (simTime() - last.time) / fadeOutTime;
    pulse->setVisible(sender && age < 1);
    if (pulse->isVisible()) {
        auto bounds = getEnvir()->getSubmoduleBounds(sender);
        auto center = getCanvasPosition(sender);
        double radius = std::max(16.0, std::max(bounds.width, bounds.height)) * (0.6 + age * 0.65);
        pulse->setBounds({center.x - radius, center.y - radius, 2 * radius, 2 * radius});
        pulse->setLineOpacity(1 - age);
    }
    for (const auto& delivery : deliveries)
        refreshDelivery(delivery);
}

} // namespace visualizer
} // namespace inet
