// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/visualizer/canvas/automotive/AutomotiveBusCanvasVisualizer.h"

#include <sstream>

#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#ifdef INET_WITH_CAN
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/can/mac/CanMac.h"
#endif
#ifdef INET_WITH_FLEXRAY
#include "inet/linklayer/flexray/FlexRayHeader_m.h"
#endif

namespace inet {
namespace visualizer {

Define_Module(AutomotiveBusCanvasVisualizer);

void AutomotiveBusCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL || !par("displayBus"))
        return;
    busType = par("busType").stdstringValue();
    moduleFilter.setPattern(par("moduleFilter"), true, true, true);
    std::vector<const char *> names;
    if (busType == "CAN") {
#ifndef INET_WITH_CAN
        throw cRuntimeError("CAN visualization requires the CAN feature");
#endif
        names = {"canArbitrationAttempt", "canArbitrationWon", "canArbitrationLost", "packetSentToLower", "packetReceivedFromLower", "packetSentToUpper"};
    }
    else if (busType == "LIN")
        names = {"linHeader", "linFrame", "linFrameReceived", "linMissingResponse", "linInvalidResponse", "linCollision", "linSleeping"};
    else if (busType == "FlexRay")
        names = {"cycleStarted", "staticSlotStarted", "dynamicSlotA", "dynamicSlotB", "frameSent", "symbolWindowStarted", "networkIdleStarted"};
    else
        throw cRuntimeError("Unknown automotive bus type '%s'", busType.c_str());
    for (auto name : names) {
        auto signal = registerSignal(name);
        signals.push_back(signal);
        visualizationSubjectModule->subscribe(signal, this);
    }
    cStringTokenizer tokens(par("panelPosition"));
    auto coords = tokens.asDoubleVector();
    if (coords.size() != 2)
        throw cRuntimeError("panelPosition must contain two coordinates");
    cFigure::Point pos(coords[0], coords[1]);
    layer = new cGroupFigure("automotiveBus");
    layer->setTags(tags);
    layer->insertBelow(visualizationTargetModule->getCanvas()->getSubmodulesLayer());
    auto card = new cRectangleFigure("panel");
    card->setBounds({pos.x, pos.y, 470, 160});
    card->setCornerRadius(8);
    card->setFilled(true);
    card->setFillColor(cFigure::WHITE);
    card->setLineColor(cFigure::Color("#17344a"));
    layer->addFigure(card);
    auto addText = [&](int y, const char *color, int size, bool bold) {
        auto text = new cTextFigure();
        text->setPosition(pos + cFigure::Point(12, y));
        text->setColor(cFigure::Color(color));
        text->setFont(cFigure::Font("Sans", size, bold ? cFigure::FONT_BOLD : 0));
        card->addFigure(text);
        return text;
    };
    addText(8, "#17344a", 11, true)->setText((busType + "   /   Latest bus activity").c_str());
    auto trunk = new cLineFigure("busTrunk");
    trunk->setStart(pos + cFigure::Point(73, 45));
    trunk->setEnd(pos + cFigure::Point(397, 45));
    trunk->setLineColor(cFigure::Color("#007f79"));
    trunk->setLineWidth(3);
    card->addFigure(trunk);
    const char *canLabels[] = {"ARBITRATION", "TRANSMITTER", "RECEIVERS"};
    const char *linLabels[] = {"HEADER", "RESPONSE", "NODES"};
    const char *flexRayLabels[] = {"CYCLE / STATIC", "DYNAMIC A / B", "TRANSMISSION"};
    auto labels = busType == "CAN" ? canLabels : busType == "LIN" ? linLabels : flexRayLabels;
    for (int i = 0; i < 3; i++) {
        double x = 73 + 162 * i;
        auto marker = markers[i] = new cOvalFigure();
        marker->setBounds({pos.x + x - 6, pos.y + 39, 12, 12});
        marker->setFilled(true);
        marker->setFillColor(cFigure::Color("#cddbe2"));
        marker->setLineColor(cFigure::WHITE);
        card->addFigure(marker);
        auto label = new cTextFigure();
        label->setPosition(pos + cFigure::Point(x, 64));
        label->setAnchor(cFigure::ANCHOR_CENTER);
        label->setFont(cFigure::Font("Sans", 8, cFigure::FONT_BOLD));
        label->setColor(cFigure::Color("#007f79"));
        label->setText(labels[i]);
        card->addFigure(label);
    }
    for (int i = 0; i < 3; i++) {
        eventText[i] = addText(83 + 23 * i, "#17344a", 9, false);
        eventText[i]->setName(labels[i]);
        eventText[i]->setText("Waiting for bus events");
    }
    transmitter = new cOvalFigure("transmitter");
    transmitter->setVisible(false);
    transmitter->setLineColor(cFigure::Color("#d34b16"));
    transmitter->setLineWidth(2.5);
    transmitter->setTooltip(busType == "LIN" ? "Most recent header source" : "Most recent transmitter");
    layer->addFigure(transmitter);
}

void AutomotiveBusCanvasVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!transmitter)
        return;
    transmitter->setVisible(activeNode != nullptr);
    if (activeNode) {
        auto bounds = getEnvir()->getSubmoduleBounds(activeNode);
        transmitter->setBounds({bounds.x - 7, bounds.y - 7, bounds.width + 14, bounds.height + 14});
    }
}

void AutomotiveBusCanvasVisualizer::preDelete(cComponent *root)
{
    if (!signals.empty()) {
        auto subject = findModuleFromPar<cModule>(par("visualizationSubjectModule"), this);
        for (auto signal : signals)
            if (subject)
                subject->unsubscribe(signal, this);
    }
    if (layer)
        delete layer->getParentFigure()->removeFigure(layer);
    VisualizerBase::preDelete(root);
}

void AutomotiveBusCanvasVisualizer::showEvent(cComponent *source, simsignal_t signal, const std::string& value)
{
    if (!moduleFilter.matches(source->getFullPath().c_str()))
        return;
    std::string name = getSignalName(signal);
    auto node = check_and_cast<cModule *>(source);
    while (node->getParentModule() && node->getParentModule() != visualizationTargetModule)
        node = node->getParentModule();
    std::string participant = node->getFullName();
    if (name == "packetSentToLower" || name == "frameSent" || name == "linHeader")
        activeNode = node->getParentModule() == visualizationTargetModule ? node : nullptr;

    int row = 0;
    std::string label;
    if (busType == "CAN") {
        if (name == "packetSentToLower") {
            row = 1;
            label = participant + "   sent " + value;
        }
        else if (name == "packetReceivedFromLower" || name == "packetSentToUpper") {
            row = 2;
            label = participant + (name == "packetSentToUpper" ? "   accepted " : "   observed ") + value;
        }
        else {
            attempts += name == "canArbitrationAttempt";
            wins += name == "canArbitrationWon";
            losses += name == "canArbitrationLost";
            label = "Bids " + std::to_string(attempts) + "     Won " + std::to_string(wins) + "     Lost " + std::to_string(losses);
        }
    }
    else if (busType == "LIN") {
        row = name == "linHeader" ? 0 : name == "linFrameReceived" ? 2 : 1;
        if (name == "linHeader")
            label = participant + "   protected ID " + value;
        else if (name == "linFrame")
            label = participant + "   valid frame";
        else if (name == "linFrameReceived")
            label = participant + "   received frame";
        else if (name == "linSleeping")
            label = value == "true" ? "Cluster asleep" : "Cluster awake";
        else
            label = (name == "linCollision" ? "Collision on ID " :
                     name == "linMissingResponse" ? "Missing response on ID " : "Invalid response on ID ") + value;
    }
    else if (name == "cycleStarted" || name == "staticSlotStarted") {
        if (name == "cycleStarted")
            cycle = value;
        label = participant + "   Cycle " + cycle;
        if (name == "staticSlotStarted")
            label += "   Static slot " + value;
    }
    else if (name == "dynamicSlotA" || name == "dynamicSlotB") {
        row = 1;
        dynamicSlot[name == "dynamicSlotB"] = value;
        label = "Latest dynamic slots    A   " + dynamicSlot[0] + "      B   " + dynamicSlot[1];
    }
    else if (name == "frameSent") {
        row = 2;
        label = participant + "   sent " + value;
    }
    else
        label = participant + "   Cycle " + value + (name == "symbolWindowStarted" ? "   Symbol window" : "   Network idle");

    if (activeRow != row) {
        if (activeRow >= 0)
            markers[activeRow]->setFillColor(cFigure::Color("#007f79"));
        markers[row]->setFillColor(cFigure::Color("#d34b16"));
        activeRow = row;
    }
    eventText[row]->setText((label + opp_stringf("   ·   %.3f ms", simTime().dbl() * 1000)).c_str());
    eventText[row]->setTooltip(source->getFullPath().c_str());
}

void AutomotiveBusCanvasVisualizer::receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *)
{
    showEvent(source, signal, std::to_string(value));
}

void AutomotiveBusCanvasVisualizer::receiveSignal(cComponent *source, simsignal_t signal, bool value, cObject *)
{
    showEvent(source, signal, value ? "true" : "false");
}

void AutomotiveBusCanvasVisualizer::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *)
{
    std::string description = value ? value->getName() : "";
#ifdef INET_WITH_CAN
    if (busType == "CAN") {
        if (!dynamic_cast<can::CanMac *>(source))
            return;
        auto packet = dynamic_cast<Packet *>(value);
        if (!packet)
            return;
        std::ostringstream stream;
        if (auto indication = packet->findTag<can::CanInd>())
            stream << "ID 0x" << std::hex << indication->getCanId();
        else {
            auto header = dynamicPtrCast<const can::CanFrameHeader>(packet->peekAtFront());
            if (!header)
                return;
            stream << "ID 0x" << std::hex << header->getCanId();
        }
        description = stream.str();
    }
#endif
#ifdef INET_WITH_FLEXRAY
    if (busType == "FlexRay") {
        auto packet = dynamic_cast<Packet *>(value);
        if (!packet || packet->getDataLength() < B(5))
            return;
        auto header = dynamicPtrCast<const flexray::FlexRayHeader>(packet->peekAtFront(B(5)));
        if (!header)
            return;
        description = "slot " + std::to_string(header->getFrameId()) + "   cycle " + std::to_string(header->getCycleCount());
    }
#endif
    showEvent(source, signal, description);
}

} // namespace visualizer
} // namespace inet
