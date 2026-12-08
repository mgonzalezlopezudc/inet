//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/flexray/FlexRayFaultLink.h"

#include <charconv>
#include <cstring>

namespace inet::flexray {

Define_Module(FlexRayFaultLink);

static int parseStrictInt(const char *value, const char *name, const cXMLElement& node)
{
    int parsed = 0;
    auto end = value + strlen(value);
    auto res = std::from_chars(value, end, parsed, 10);
    if (res.ec != std::errc() || res.ptr != end || *value == '\0')
        throw cRuntimeError("Invalid FlexRay link command: invalid %s '%s' in %s",
                name, value, node.getSourceLocation());
    return parsed;
}

void FlexRayFaultLink::initialize()
{
    WireJunction::initialize();
    if (numPorts != 2)
        throw cRuntimeError("FlexRayFaultLink requires exactly 2 ports (got %d)", numPorts);
    if (!gate(outputGateBaseId + 0)->isConnected() || !gate(outputGateBaseId + 1)->isConnected())
        throw cRuntimeError("FlexRayFaultLink requires both ports to be connected");
    enabled = par("initiallyEnabled").boolValue();
    linkStateChangedSignal = registerSignal("linkStateChanged");
    frameCorruptedSignal = registerSignal("frameCorrupted");
    WATCH(enabled);
    WATCH(corruptionArmed);
}

void FlexRayFaultLink::processCommand(const cXMLElement& node)
{
    Enter_Method("processCommand");
    if (node.getFirstChild() != nullptr)
        throw cRuntimeError("Unexpected child element in FlexRay link command <%s> in %s",
                node.getTagName(), node.getSourceLocation());
    if (strcmp(node.getTagName(), "set-link-state") == 0) {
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
    else if (strcmp(node.getTagName(), "corrupt-next-frame") == 0) {
        for (const auto& [attr, val] : node.getAttributes()) {
            if (attr != "module" && attr != "ingressPort" && attr != "bitIndex")
                throw cRuntimeError("Unknown attribute '%s' in FlexRay link command <%s> in %s",
                        attr.c_str(), node.getTagName(), node.getSourceLocation());
        }
        const char *moduleAttr = node.getAttribute("module");
        const char *portAttr = node.getAttribute("ingressPort");
        const char *bitAttr = node.getAttribute("bitIndex");
        if (moduleAttr == nullptr || portAttr == nullptr || bitAttr == nullptr)
            throw cRuntimeError("Missing mandatory attribute in FlexRay link command <%s> in %s",
                    node.getTagName(), node.getSourceLocation());
        int port = parseStrictInt(portAttr, "ingressPort", node);
        if (port != 0 && port != 1)
            throw cRuntimeError("Invalid FlexRay link command: invalid ingressPort '%s' in %s",
                    portAttr, node.getSourceLocation());
        int bitIndex = parseStrictInt(bitAttr, "bitIndex", node);
        if (bitIndex < 0)
            throw cRuntimeError("Invalid FlexRay link command: negative bitIndex '%s' in %s",
                    bitAttr, node.getSourceLocation());
        corruptionArmed = true;
        armedIngressPort = port;
        armedBitIndex = bitIndex;
    }
    else {
        throw cRuntimeError("Unsupported FlexRay link command '<%s>' in %s", node.getTagName(), node.getSourceLocation());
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
    if (enabled && !signal->isUpdate() && corruptionArmed &&
            signal->getArrivalGate()->getIndex() == armedIngressPort) {
        if (auto *wire = dynamic_cast<FlexRayWireSignal *>(signal); wire != nullptr && wire->isFrame()) {
            if (armedBitIndex >= static_cast<int>(wire->bits.size()))
                throw cRuntimeError("Bit index %d out of range for %zu-bit FlexRay wire signal",
                        armedBitIndex, wire->bits.size());
            wire->bits[armedBitIndex] = !wire->bits[armedBitIndex];
            int corruptedBit = armedBitIndex;
            corruptionArmed = false;
            emit(frameCorruptedSignal, static_cast<long>(corruptedBit));
            EV_INFO << "Corrupted FlexRay frame bit " << corruptedBit << " on ingress port " << armedIngressPort
                    << " (transmissionId=" << signal->getTransmissionId() << ")" << endl;
        }
    }
    WireJunction::handleMessage(msg);
}

} // namespace inet::flexray
