//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/flexray/FlexRayDemoApp.h"

#include <memory>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/Message.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

Define_Module(FlexRayDemoApp);

FlexRayDemoApp::~FlexRayDemoApp()
{
    cancelAndDelete(bootTimer);
    cancelAndDelete(runTimer);
    cancelAndDelete(staticWriteTimer);
    cancelAndDelete(dynamicWriteTimer);
}

void FlexRayDemoApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bootTimer = new cMessage("bootTimer");
        runTimer = new cMessage("runTimer");
        staticWriteTimer = new cMessage("staticWriteTimer");
        dynamicWriteTimer = new cMessage("dynamicWriteTimer");
        runIssuedSignal = registerSignal("runIssued");
        remoteWakeupChannelSignal = registerSignal("remoteWakeupChannel");
        wakeupCompletedChannelSignal = registerSignal("wakeupCompletedChannel");
        receivedSignals = {registerSignal("receivedOnA"), registerSignal("receivedOnB")};
        attachedChannels = par("channels").stdstringValue();
        wakeupChannels = par("wakeupChannels").stdstringValue();
        for (auto channel : attachedChannels)
            attachedDrivers |= 1U << (channel - 'A');
        for (auto channel : wakeupChannels)
            if (attachedChannels.find(channel) == std::string::npos)
                throw cRuntimeError("Demo wakeup channel %c is not attached", channel);
        if (par("staticWriteInterval").doubleValue() <= 0 || par("dynamicWriteInterval").doubleValue() <= 0)
            throw cRuntimeError("FlexRay demo write intervals must be positive");
        registerProtocol(flexrayProtocol, gate("flexrayIn"), SP_INDICATION);
    }
}

void FlexRayDemoApp::handleStartOperation(LifecycleOperation *operation)
{
    configured = false;
    started = false;
    sequence = 0;
    wakeupIndex = 0;
    awakeDrivers = par("initiallyAwake") ? attachedDrivers : 0;
    scheduleAt(simTime(), bootTimer);
    scheduleAt(std::max(simTime(), simtime_t(par("runAt"))), runTimer);
}

void FlexRayDemoApp::handleStopOperation(LifecycleOperation *operation)
{
    clearTimers();
}

void FlexRayDemoApp::handleCrashOperation(LifecycleOperation *operation)
{
    clearTimers();
}

void FlexRayDemoApp::clearTimers()
{
    cancelEvent(bootTimer);
    cancelEvent(runTimer);
    cancelEvent(staticWriteTimer);
    cancelEvent(dynamicWriteTimer);
}

void FlexRayDemoApp::handleMessageWhenUp(cMessage *message)
{
    if (message == bootTimer)
        wakeNextChannel();
    else if (message == runTimer)
        maybeRun();
    else if (message == staticWriteTimer) {
        writeBuffers(par("staticChannels"), par("staticSlot"), 1);
        scheduleAfter(par("staticWriteInterval"), staticWriteTimer);
    }
    else if (message == dynamicWriteTimer) {
        writeBuffers(par("dynamicChannels"), par("dynamicSlot"), par("dynamicCycleRepetition"));
        scheduleAfter(par("dynamicWriteInterval"), dynamicWriteTimer);
    }
    else {
        std::unique_ptr<cMessage> owner(message);
        if (auto packet = dynamic_cast<Packet *>(message)) {
            const auto& indication = packet->getTag<FlexRayInd>();
            emit(receivedSignals.at(indication->getChannel()), static_cast<long>(indication->getSlotId()));
        }
        else
            handleStatus(*check_and_cast<Message *>(message)->getTag<FlexRayStatusInd>());
    }
}

void FlexRayDemoApp::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void FlexRayDemoApp::wakeNextChannel()
{
    if (wakeupIndex == wakeupChannels.size()) {
        maybeRun();
        return;
    }
    int channel = wakeupChannels[wakeupIndex] - 'A';
    if (configured)
        issueCommand(FLEXRAY_CONFIG);
    issueCommand(FLEXRAY_SELECT_WAKEUP_CHANNEL, channel);
    issueCommand(FLEXRAY_CONFIG_COMPLETE);
    configured = true;
    issueCommand(FLEXRAY_WAKEUP);
}

void FlexRayDemoApp::handleStatus(const FlexRayStatusInd& status)
{
    if (status.getStatus() == FLEXRAY_REMOTE_WAKEUP) {
        int channel = status.getChannel();
        awakeDrivers |= 1U << channel;
        emit(remoteWakeupChannelSignal, static_cast<long>(channel));
        issueCommand(FLEXRAY_ENABLE_DRIVER, channel);
        maybeRun();
    }
    else if (status.getResult() == FLEXRAY_TRANSMITTED || status.getResult() == FLEXRAY_RECEIVED_WUP ||
            status.getResult() == FLEXRAY_RECEIVED_HEADER) {
        emit(wakeupCompletedChannelSignal, static_cast<long>(status.getChannel()));
        wakeupIndex++;
        wakeNextChannel();
    }
    else
        EV_WARN << "FlexRay wakeup failed with status " << status.getResult() << EV_ENDL;
}

void FlexRayDemoApp::maybeRun()
{
    if (started || wakeupIndex != wakeupChannels.size() || awakeDrivers != attachedDrivers || simTime() < simtime_t(par("runAt")))
        return;
    started = true;
    if (!configured)
        issueCommand(FLEXRAY_CONFIG_COMPLETE);
    if (par("coldstarter").boolValue())
        issueCommand(FLEXRAY_ALLOW_COLDSTART);
    issueCommand(FLEXRAY_RUN);
    emit(runIssuedSignal, 1L);
    if (par("staticSlot").intValue() != 0)
        scheduleAt(simTime(), staticWriteTimer);
    if (par("dynamicSlot").intValue() != 0)
        scheduleAt(simTime(), dynamicWriteTimer);
}

void FlexRayDemoApp::issueCommand(FlexRayHostCommand command, int channel)
{
    auto message = new Message("flexRayHostCommand");
    auto request = message->addTag<FlexRayCommandReq>();
    request->setCommand(command);
    request->setChannel(channel);
    auto dispatch = message->addTag<DispatchProtocolReq>();
    dispatch->setProtocol(&flexrayProtocol);
    dispatch->setServicePrimitive(SP_REQUEST);
    send(message, "flexrayOut");
}

void FlexRayDemoApp::writeBuffers(const char *channels, int slotId, int repetition)
{
    auto payload = makeShared<BytesChunk>(std::vector<uint8_t>{static_cast<uint8_t>(getParentModule()->getIndex()), sequence++});
    for (auto channel : std::string(channels)) {
        auto packet = new Packet("flexRayHostWrite", payload);
        auto request = packet->addTag<FlexRayReq>();
        request->setSlotId(slotId);
        request->setChannel(channel - 'A');
        request->setCycleRepetition(repetition);
        auto dispatch = packet->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(packet, "flexrayOut");
    }
}

} // namespace inet::flexray
