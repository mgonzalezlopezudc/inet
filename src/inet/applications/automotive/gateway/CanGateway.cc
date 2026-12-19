//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/automotive/gateway/CanGateway.h"

#include <algorithm>
#include <set>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanProtocol.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"

namespace inet::automotive {

Define_Module(CanGateway);

static const Protocol gatewayPayloadProtocol("automotiveGatewayPayload", "Automotive gateway payload", Protocol::UnspecifiedLayer);
static constexpr int gatewayEtherType = 0x88b5; // IEEE local experimental EtherType.

const Protocol& getGatewayPayloadProtocol()
{
    auto group = ProtocolGroup::getEthertypeProtocolGroup();
    auto existing = group->findProtocol(gatewayEtherType);
    if (existing && existing != &gatewayPayloadProtocol)
        throw cRuntimeError("EtherType 0x88b5 is already registered for %s", existing->getName());
    if (!existing)
        group->addProtocol(gatewayEtherType, &gatewayPayloadProtocol);
    return gatewayPayloadProtocol;
}

std::string formatGatewayPayload(const Packet& packet)
{
    if (packet.getDataLength() < B(8))
        return " serial=-1 payload=-";
    const auto data = packet.peekAtFront<BytesChunk>(B(8));
    std::string hex;
    for (auto byte : data->getBytes()) {
        hex += "0123456789abcdef"[byte >> 4];
        hex += "0123456789abcdef"[byte & 15];
    }
    return " serial=" + std::to_string(data->getByte(0)) + " payload=" + hex;
}

CanGateway::~CanGateway()
{
    cancelAndDelete(processingTimer);
}

void CanGateway::initialize(int stage)
{
    FlexRayDemoApp::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        parseRoutes();
        processingTime = par("processingTime");
        capacity = par("capacity");
        if (processingTime < SIMTIME_ZERO || capacity < -1 || capacity == 0)
            throw cRuntimeError("Expected nonnegative processingTime and capacity of -1 or at least one frame");
        if (processingTime > SIMTIME_ZERO) {
            processingTimer = new cMessage("gatewayProcessing");
            // A service ending at t frees its place before ordinary arrivals at t.
            processingTimer->setSchedulingPriority(-1);
        }
        outageStart = par("outageStart");
        outageEnd = par("outageEnd");
        if ((outageStart < SIMTIME_ZERO) != (outageEnd < SIMTIME_ZERO) ||
            (outageStart >= SIMTIME_ZERO && outageEnd <= outageStart))
            throw cRuntimeError("outageStart and outageEnd must both be negative or form a nonempty interval");
        forwardedSignal = registerSignal("gatewayForwarded");
        rejectedSignal = registerSignal("gatewayRejected");
        outageDroppedSignal = registerSignal("gatewayOutageDropped");
        overflowSignal = registerSignal("gatewayOverflowDropped");
        ingressDelaySignal = registerSignal("gatewayIngressDelay");
        residenceTimeSignal = registerSignal("gatewayResidenceTime");
        getGatewayPayloadProtocol();
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER)
        registerProtocol(can::protocol, gate("canOut"), gate("canIn"));
}

void CanGateway::parseRoutes()
{
    auto root = par("routes").xmlValue();
    if (!root || strcmp(root->getTagName(), "routes") || !root->getAttributes().empty() || !opp_isblank(root->getNodeValue()))
        throw cRuntimeError("Expected <routes> containing gateway route elements");
    if (root->getFirstChild() == nullptr) {
        int id = par("canId");
        int slot = par("gatewaySlot");
        if (id < 0 || id > 0x7ff || slot < 1 || slot > 2047)
            throw cRuntimeError("Invalid gateway CAN identifier or FlexRay slot");
        routes.emplace(id, Route{slot, "A", true});
        return;
    }
    for (auto element : root->getChildren()) {
        auto location = element->getSourceLocation();
        if (strcmp(element->getTagName(), "route") || element->getFirstChild() || !opp_isblank(element->getNodeValue()))
            throw cRuntimeError("Expected an empty <route> element in %s", location);
        for (const auto& [name, value] : element->getAttributes())
            if (name != "canId" && name != "slot" && name != "channels" && name != "ethernet")
                throw cRuntimeError("Unknown gateway route attribute '%s' in %s", name.c_str(), location);
        auto idText = element->getAttribute("canId");
        if (opp_isblank(idText))
            throw cRuntimeError("Missing gateway route canId in %s", location);
        auto id = opp_atol(idText);
        if (id < 0 || id > 0x7ff)
            throw cRuntimeError("Gateway canId %ld is outside [0, 2047] in %s", id, location);
        Route route{0, "", false};
        auto channels = element->getAttribute("channels");
        if (auto slotText = element->getAttribute("slot")) {
            auto slot = opp_atol(slotText);
            if (slot < 1 || slot > 2047)
                throw cRuntimeError("Invalid FlexRay slot %ld in %s", slot, location);
            route.slotId = slot;
            route.channels = channels ? channels : "A";
            if (route.channels != "A" && route.channels != "B" && route.channels != "AB")
                throw cRuntimeError("Gateway channels must be A, B or AB in %s", location);
        }
        else if (channels)
            throw cRuntimeError("FlexRay channels require a slot in %s", location);
        if (auto ethernet = element->getAttribute("ethernet")) {
            if (strcmp(ethernet, "true") && strcmp(ethernet, "false"))
                throw cRuntimeError("Gateway ethernet must be true or false in %s", location);
            route.ethernet = !strcmp(ethernet, "true");
        }
        if (route.channels.empty() && !route.ethernet)
            throw cRuntimeError("Gateway route for canId %ld has no destination in %s", id, location);
        if (!routes.emplace(id, route).second)
            throw cRuntimeError("Duplicate gateway route for canId %ld in %s", id, location);
    }
}

void CanGateway::handleStartOperation(LifecycleOperation *operation)
{
    FlexRayDemoApp::handleStartOperation(operation);
    const auto cluster = getModuleFromPar<flexray::FlexRayClusterConfiguration>(par("configurationModule"), this);
    const auto& node = cluster->getNode(par("nodeName").stringValue());
    const auto& cycle = cluster->getCycle();
    std::set<std::pair<int, char>> used;
    for (const auto& [id, route] : routes) {
        for (char channel : route.channels) {
            if (!used.emplace(route.slotId, channel).second)
                throw cRuntimeError("Multiple gateway routes target FlexRay slot %d on %c", route.slotId, channel);
            auto buffer = std::find_if(node.transmit.begin(), node.transmit.end(), [slot = route.slotId, channel](const auto& entry) {
                return entry.key.slotId == slot && static_cast<int>(entry.key.channel) == channel - 'A' &&
                        entry.key.cycleRepetition == 1 && entry.key.cycleOffset == 0;
            });
            if (attachedChannels.find(channel) == std::string::npos || buffer == node.transmit.end())
                throw cRuntimeError("Missing gateway transmit buffer for CAN %u, FlexRay slot %d on %c", id, route.slotId, channel);
            if (route.slotId <= cycle.staticSlots ? cycle.staticPayloadWords < 4 : buffer->payloadWords != 4)
                throw cRuntimeError("FlexRay slot %d on %c cannot carry eight gateway bytes", route.slotId, channel);
        }
    }
}

void CanGateway::handleStopOperation(LifecycleOperation *operation)
{
    if (processingTimer)
        cancelEvent(processingTimer);
    pending.clear();
    FlexRayDemoApp::handleStopOperation(operation);
}

void CanGateway::handleCrashOperation(LifecycleOperation *operation)
{
    if (processingTimer)
        cancelEvent(processingTimer);
    pending.clear();
    FlexRayDemoApp::handleCrashOperation(operation);
}

void CanGateway::handleMessageWhenUp(cMessage *message)
{
    if (message == processingTimer) {
        forwardPacket(check_and_cast<Packet *>(pending.pop()));
        if (!pending.isEmpty())
            scheduleAfter(processingTime, processingTimer);
        return;
    }
    if (message->getArrivalGate() != gate("canIn")) {
        FlexRayDemoApp::handleMessageWhenUp(message);
        return;
    }
    auto packet = check_and_cast<Packet *>(message);
    auto ind = packet->findTag<can::CanInd>();
    auto trace = [&](const char *event) {
        EV_INFO << "Gateway event=" << event << " time=" << simTime() << " canId=" << (ind ? static_cast<long>(ind->getCanId()) : -1L)
                << formatGatewayPayload(*packet) << endl;
    };
    if (outageStart >= SIMTIME_ZERO && simTime() >= outageStart && simTime() < outageEnd) {
        trace("outage");
        emit(outageDroppedSignal, 1L, packet);
        delete packet;
        return;
    }
    auto route = ind ? routes.find(ind->getCanId()) : routes.end();
    if (route == routes.end() || ind->getFrameFormat() != can::CAN_CBFF || ind->getRtr() ||
            packet->getDataLength() != B(8) || (!started && !route->second.channels.empty())) {
        trace("rejected");
        emit(rejectedSignal, 1L, packet);
        delete packet;
        return;
    }
    if (capacity >= 0 && pending.getLength() >= capacity) {
        trace("overflow");
        emit(overflowSignal, 1L, packet);
        delete packet;
        return;
    }
    trace("ingress");
    if (const auto creation = packet->peekData()->findTag<CreationTimeTag>())
        emit(ingressDelaySignal, simTime() - creation->getCreationTime());
    if (!processingTimer)
        forwardPacket(packet);
    else {
        pending.insert(packet);
        if (pending.getLength() == 1)
            scheduleAfter(processingTime, processingTimer);
    }
}

void CanGateway::forwardPacket(Packet *packet)
{
    const auto id = packet->getTag<can::CanInd>()->getCanId();
    const auto& route = routes.at(id);
    EV_INFO << "Gateway event=forward time=" << simTime() << " canId=" << id << formatGatewayPayload(*packet)
            << " slot=" << route.slotId << " channels=" << (route.channels.empty() ? "-" : route.channels)
            << " ethernet=" << int(route.ethernet) << endl;
    const auto payload = packet->peekData();
    for (char channel : route.channels) {
        auto flexrayPacket = new Packet("canGatewayFlexRay", payload);
        auto request = flexrayPacket->addTag<flexray::FlexRayReq>();
        request->setSlotId(route.slotId);
        request->setChannel(channel - 'A');
        auto dispatch = flexrayPacket->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexray::flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(flexrayPacket, "flexrayOut");
    }
    if (route.ethernet) {
        auto ethernetPacket = new Packet("canGatewayEthernet", payload);
        ethernetPacket->addTag<PacketProtocolTag>()->setProtocol(&gatewayPayloadProtocol);
        send(ethernetPacket, "ethernetOut");
    }
    emit(residenceTimeSignal, simTime() - packet->getArrivalTime());
    emit(forwardedSignal, 1L, packet);
    delete packet;
}

} // namespace inet::automotive
