//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/flexray/FlexRayFaultLink.h"

#include <cstring>

namespace inet::flexray {

Define_Module(FlexRayFaultLink);

void FlexRayFaultLink::initialize()
{
    WireJunction::initialize();
    if (numPorts != 2)
        throw cRuntimeError("FlexRayFaultLink requires exactly 2 ports (got %d)", numPorts);
    if (!gate(outputGateBaseId + 0)->isConnected() || !gate(outputGateBaseId + 1)->isConnected())
        throw cRuntimeError("FlexRayFaultLink requires both ports to be connected");
    enabled = par("initiallyEnabled").boolValue();
    linkStateChangedSignal = registerSignal("linkStateChanged");
    WATCH(enabled);
}

void FlexRayFaultLink::processCommand(const cXMLElement& node)
{
    Enter_Method("processCommand");
    if (strcmp(node.getTagName(), "set-link-state") != 0)
        throw cRuntimeError("Unsupported FlexRay link command '<%s>' in %s", node.getTagName(), node.getSourceLocation());
    if (node.getFirstChild() != nullptr)
        throw cRuntimeError("Unexpected child element in FlexRay link command <%s> in %s",
                node.getTagName(), node.getSourceLocation());
    for (const auto& [attr, val] : node.getAttributes()) {
        if (attr != "module" && attr != "enabled")
            throw cRuntimeError("Unknown attribute '%s' in FlexRay link command <%s> in %s",
                    attr.c_str(), node.getTagName(), node.getSourceLocation());
    }
    const char *moduleAttr = node.getAttribute("module");
    const char *enabledAttr = node.getAttribute("enabled");
    if (moduleAttr == nullptr || enabledAttr == nullptr)
        throw cRuntimeError("Missing mandatory attribute in FlexRay link command <%s> in %s",
                node.getTagName(), node.getSourceLocation());
    bool newState = false;
    if (strcmp(enabledAttr, "true") == 0)
        newState = true;
    else if (strcmp(enabledAttr, "false") == 0)
        newState = false;
    else
        throw cRuntimeError("Invalid FlexRay link command: invalid enabled boolean '%s' in %s",
                enabledAttr, node.getSourceLocation());
    if (enabled != newState) {
        enabled = newState;
        emit(linkStateChangedSignal, enabled ? 1L : 0L);
    }
}

void FlexRayFaultLink::handleMessage(cMessage *msg)
{
    auto *signal = check_and_cast<cPacket *>(msg);
    if (!signal->isUpdate() && !enabled) {
        pruneFinishedTransmissions();
        delete signal;
        return;
    }
    WireJunction::handleMessage(msg);
}

} // namespace inet::flexray
