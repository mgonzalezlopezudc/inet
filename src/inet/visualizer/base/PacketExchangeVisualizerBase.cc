//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/base/PacketExchangeVisualizerBase.h"

#include <algorithm>

#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"

namespace inet {
namespace visualizer {

void PacketExchangeVisualizerBase::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL || !par("displayExchanges"))
        return;

    if (par("maxSubmissions").intValue() <= 0 || par("maxExchanges").intValue() <= 0)
        throw cRuntimeError("maxSubmissions and maxExchanges must be positive");
    maxSubmissions = par("maxSubmissions").intValue();
    maxExchanges = par("maxExchanges").intValue();
    fadeOutTime = par("fadeOutTime");
    if (fadeOutTime <= SIMTIME_ZERO)
        throw cRuntimeError("fadeOutTime must be positive");

    moduleFilter.setPattern(par("moduleFilter"), true, true, true);
    senderFilter.setPattern(par("senderFilter"));
    receiverFilter.setPattern(par("receiverFilter"));
    packetFilter.setExpression(par("packetFilter").objectValue());
    if (par("startSignal").isEmptyString() || par("startSignal").stdstringValue() == par("endSignal").stringValue())
        throw cRuntimeError("Specify a nonempty startSignal distinct from endSignal");
    startSignal = registerSignal(par("startSignal"));
    visualizationSubjectModule->subscribe(startSignal, this);
    if (!par("endSignal").isEmptyString()) {
        endSignal = registerSignal(par("endSignal"));
        visualizationSubjectModule->subscribe(endSignal, this);
    }
    else
        maxSubmissions = 1;
}

void PacketExchangeVisualizerBase::preDelete(cComponent *root)
{
    if (startSignal != SIMSIGNAL_NULL) {
        auto subject = findModuleFromPar<cModule>(par("visualizationSubjectModule"), this);
        if (subject) {
            subject->unsubscribe(startSignal, this);
            if (endSignal != SIMSIGNAL_NULL)
                subject->unsubscribe(endSignal, this);
        }
    }
    VisualizerBase::preDelete(root);
}

void PacketExchangeVisualizerBase::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *)
{
    auto module = dynamic_cast<cModule *>(source);
    auto packet = dynamic_cast<Packet *>(value);
    if (!module || !packet || !moduleFilter.matches(module->getFullPath().c_str()))
        return;
    auto node = findContainingNode(module);
    if (!node)
        return;

    auto treeId = packet->getTreeId();
    if (signal == startSignal) {
        if (!senderFilter.matches(node) || !packetFilter.matches(packet))
            return;
        // A retry can reuse a tree. Discard its previous sending time.
        auto previous = std::find_if(submissions.begin(), submissions.end(), [treeId](const auto& item) { return item.treeId == treeId; });
        if (previous != submissions.end())
            submissions.erase(previous);
        if (submissions.size() == maxSubmissions)
            submissions.pop_front();
        submissions.push_back({treeId, node->getId(), simTime(), packet->getName(), packet->getBitLength()});
        submitted++;
    }
    else if (signal == endSignal && receiverFilter.matches(node)) {
        // Keep the origin after a delivery. A broadcast can reach several nodes.
        auto it = std::find_if(submissions.rbegin(), submissions.rend(), [treeId](const auto& item) { return item.treeId == treeId; });
        if (it != submissions.rend()) {
            if (auto origin = getSimulation()->getModule(it->originId)) {
                received++;
                recordDelivery(*it, origin, node);
            }
        }
    }
}

} // namespace visualizer
} // namespace inet
