//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/automotive/AutomotiveEventChainCanvasVisualizer.h"

#include <cstdio>

#include "inet/applications/automotive/vehicle/BrakeCommand.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {
namespace visualizer {

Define_Module(AutomotiveEventChainCanvasVisualizer);

void AutomotiveEventChainCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displayEventChain").boolValue())
        return;

    const char *parameters[] = {"frontDenmModule", "rearDenmModule", "commandModule", "ecuModule", "gatewayModule", "actuatorModule", "monitorModule", "mobilityModule"};
    for (int i = 0; i < NUM_ROWS; ++i) {
        const char *path = par(parameters[i]);
        sources[i] = visualizationSubjectModule->findModuleByPath(path);
        if (!sources[i])
            throw cRuntimeError("Module '%s' configured by %s not found below %s", path, parameters[i], visualizationSubjectModule->getFullPath().c_str());
    }
    mobility = check_and_cast<IMobility *>(static_cast<cModule *>(sources[SPEED]));
    double x, y;
    const char *positionText = par("panelPosition");
    if (sscanf(positionText, "%lf %lf", &x, &y) != 2)
        throw cRuntimeError("panelPosition must contain two coordinates: %s", positionText);
    cFigure::Point position(x, y);
    layer = new cGroupFigure("automotiveEventChain");
    layer->setTags(tags);
    visualizationTargetModule->getCanvas()->addFigure(layer);
    auto card = new cRectangleFigure("observations");
    card->setBounds({position.x, position.y, 461, 285});
    card->setCornerRadius(8);
    card->setFilled(true);
    card->setFillColor(cFigure::WHITE);
    card->setLineColor(cFigure::Color("#cddbe2"));
    layer->addFigure(card);
    auto heading = new cTextFigure("heading");
    heading->setPosition(position + cFigure::Point(12, 8));
    heading->setFont(cFigure::Font("Sans", 11, cFigure::FONT_BOLD));
    heading->setColor(cFigure::Color("#17344a"));
    heading->setText("Brake command   /   Domain controller");
    card->addFigure(heading);
    auto caption = new cTextFigure("caption");
    caption->setPosition(position + cFigure::Point(12, 31));
    caption->setFont(cFigure::Font("Sans", 9, 0));
    caption->setColor(cFigure::Color("#17344a"));
    caption->setText("Latest snapshot   ·   Parallel monitor   ·   Independent speed sample");
    card->addFigure(caption);
    const char *labels[] = {"Front DENM", "Rear DENM", "CAN command", "ECU", "Gateway", "FlexRay actuator", "Ethernet monitor", "Rear mobility speed"};
    for (int i = 0; i < NUM_ROWS; ++i) {
        rows[i] = new cTextFigure(labels[i]);
        rows[i]->setPosition(position + cFigure::Point(32, 57 + i * 27));
        rows[i]->setFont(cFigure::Font("Sans", 9, 0));
        card->addFigure(rows[i]);
        markers[i] = new cOvalFigure();
        markers[i]->setBounds({position.x + 12, position.y + 61 + i * 27, 10, 10});
        markers[i]->setFilled(true);
        markers[i]->setLineColor(cFigure::WHITE);
        card->addFigure(markers[i]);
        clearRow(static_cast<Row>(i));
    }
    subscribeTo(FRONT, "denmSubmitted");
    subscribeTo(REAR, "denmReceived");
    subscribeTo(COMMAND, "brakeCommandSerial");
    for (auto signal : {"ecuReleased", "ecuCompleted", "ecuSent", "ecuDeadlineMissed", "ecuDropped", "ecuAborted"})
        subscribeTo(ECU, signal);
    for (auto signal : {"gatewayForwarded", "gatewayRejected", "gatewayOutageDropped", "gatewayOverflowDropped"})
        subscribeTo(GATEWAY, signal);
    subscribeTo(ACTUATOR, "brakeSerial");
    subscribeTo(MONITOR, "payloadVerified");
    subscribeTo(SPEED, "mobilityStateChanged");
}

void AutomotiveEventChainCanvasVisualizer::subscribeTo(Row row, const char *name)
{
    auto signal = registerSignal(name);
    sources[row]->subscribe(signal, this);
    subscriptions.emplace_back(row, signal);
}

void AutomotiveEventChainCanvasVisualizer::clearRow(Row row)
{
    markers[row]->setFillColor(cFigure::Color("#cddbe2"));
    rows[row]->setColor(cFigure::Color("#607888"));
    rows[row]->setText((std::string(rows[row]->getName()) + "   awaiting observation").c_str());
}

void AutomotiveEventChainCanvasVisualizer::setRow(Row row, const std::string& value, simtime_t time)
{
    auto color = cFigure::Color(row == MONITOR ? "#345fc4" : row == SPEED ? "#496479" :
            row <= REAR || value.find("dropped") == 0 || value == "rejected" ? "#d34b16" : "#007f79");
    markers[row]->setFillColor(color);
    rows[row]->setColor(color);
    rows[row]->setText((std::string(rows[row]->getName()) + "   " + value + opp_stringf("   ·   %.3f ms", time.dbl() * 1000)).c_str());
}

bool AutomotiveEventChainCanvasVisualizer::matchesCommand(cObject *details) const
{
    auto packet = dynamic_cast<Packet *>(details);
    if (!packet || generationMs < 0 || packet->getDataLength() < B(8))
        return false;
    // Both buses may pad the eight-byte snapshot. Inspect the prefix without
    // requesting serialization of an unrelated packet from a shared ECU.
    auto bytes = dynamicPtrCast<const BytesChunk>(packet->peekAtFront(B(8)));
    if (!bytes)
        return false;
    auto command = automotive::BrakeCommand::decode(bytes->getBytes());
    return command && command->generationMs == generationMs && command->serial == serial;
}

void AutomotiveEventChainCanvasVisualizer::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *)
{
    Enter_Method_Silent();
    if (source == sources[SPEED] && signal == registerSignal("mobilityStateChanged")) {
        setRow(SPEED, opp_stringf("%.2f m/s (reported)", mobility->getCurrentVelocity().length()));
        return;
    }
    auto packet = check_and_cast<Packet *>(value);
    auto id = std::to_string(packet->getTreeId());
    if (source == sources[FRONT] && signal == registerSignal("denmSubmitted")) {
        lastSubmission = packet->getTreeId();
        submissionTime = simTime();
        if (commandTrigger == -1)
            setRow(FRONT, "submitted packet tree " + id);
    }
    else if (source == sources[REAR]) {
        lastAcceptance = packet->getTreeId();
        if (lastAcceptance == commandTrigger)
            setRow(REAR, "accepted packet tree " + id);
    }
}

void AutomotiveEventChainCanvasVisualizer::receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details)
{
    Enter_Method_Silent();
    if (source == sources[COMMAND]) {
        // The application emits this synchronously while processing the rear
        // DENM. Use its trigger directly, independent of listener ordering.
        commandTrigger = check_and_cast<Packet *>(details)->getTreeId();
        if (lastSubmission == commandTrigger)
            setRow(FRONT, "submitted packet tree " + std::to_string(commandTrigger), submissionTime);
        else
            clearRow(FRONT);
        if (lastAcceptance == commandTrigger)
            setRow(REAR, "accepted packet tree " + std::to_string(commandTrigger));
        else
            clearRow(REAR);
        generationMs = simTime().inUnit(SIMTIME_MS);
        serial = value;
        jobId = -1;
        for (auto row : {ECU, GATEWAY, ACTUATOR, MONITOR})
            clearRow(row);
        setRow(COMMAND, "snapshot serial " + std::to_string(value));
    }
    else if (source == sources[ECU]) {
        if (signal == registerSignal("ecuReleased") && matchesCommand(details))
            jobId = value;
        if (value != jobId)
            return;
        const char *event = signal == registerSignal("ecuReleased") ? "released" :
                            signal == registerSignal("ecuCompleted") ? "completed" :
                            signal == registerSignal("ecuSent") ? "sent" :
                            signal == registerSignal("ecuDeadlineMissed") ? "deadline missed" :
                            signal == registerSignal("ecuDropped") ? "dropped" : "aborted";
        setRow(ECU, std::string(event) + " job " + std::to_string(value));
    }
    else if (!matchesCommand(details))
        return;
    else if (source == sources[GATEWAY]) {
        const char *event = signal == registerSignal("gatewayForwarded") ? "forwarded" :
                            signal == registerSignal("gatewayRejected") ? "rejected" :
                            signal == registerSignal("gatewayOutageDropped") ? "dropped: outage" : "dropped: overflow";
        setRow(GATEWAY, event);
    }
    else if (source == sources[ACTUATOR])
        setRow(ACTUATOR, "accepted serial " + std::to_string(value));
    else if (source == sources[MONITOR])
        setRow(MONITOR, "payload verified");
}

void AutomotiveEventChainCanvasVisualizer::preDelete(cComponent *root)
{
    for (auto& subscription : subscriptions)
        if (sources[subscription.first])
            sources[subscription.first]->unsubscribe(subscription.second, this);
    subscriptions.clear();
    if (layer) {
        delete layer->getParentFigure()->removeFigure(layer);
        layer = nullptr;
    }
    VisualizerBase::preDelete(root);
}

} // namespace visualizer
} // namespace inet
