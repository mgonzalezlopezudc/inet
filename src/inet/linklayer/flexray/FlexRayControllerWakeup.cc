//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayController.h"

#include "inet/clock/common/ClockEvent_m.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/Message.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"

namespace inet::flexray {

void FlexRayController::handleHostCommand(const FlexRayCommandReq& request)
{
    int channel = request.getChannel();
    bool attached = 0 <= channel && channel < 2 && node->channels[channel];
    switch (request.getCommand()) {
        case FLEXRAY_CONFIG:
            if (state == READY || state == CONFIG) {
                setState(CONFIG);
                return;
            }
            break;
        case FLEXRAY_SELECT_WAKEUP_CHANNEL:
            if (state == CONFIG && attached) {
                wakeupChannel = channel;
                return;
            }
            break;
        case FLEXRAY_CONFIG_COMPLETE:
            if (state == CONFIG) {
                setState(READY);
                return;
            }
            break;
        case FLEXRAY_WAKEUP:
            if (state == READY && driverAwake[wakeupChannel]) {
                EV_INFO << "Starting wakeup on channel " << "AB"[wakeupChannel] << endl;
                setState(WAKEUP_LISTEN);
                wakeupSymbolsSent = 0;
                if (!channelBusy[0] && !channelBusy[1])
                    clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), wakeupTimer);
                restartWakeupNoiseTimer();
                return;
            }
            break;
        case FLEXRAY_ENABLE_DRIVER:
            if (attached) {
                if (!driverAwake[channel]) {
                    driverAwake[channel] = true;
                    send(new FlexRayPhyCommand(FlexRayPhyCommand::ENABLE_DRIVER), "phyOut", channel);
                    sendWakeupConfiguration(channel);
                }
                return;
            }
            break;
        case FLEXRAY_ALLOW_COLDSTART:
            if ((state == READY || state == INTEGRATION_LISTEN) && node->keySlotId != 0 &&
                (!node->channels[0] || driverAwake[0]) && (!node->channels[1] || driverAwake[1])) {
                coldstartInhibited = false;
                if (state == INTEGRATION_LISTEN)
                    enterStartupListen();
                return;
            }
            break;
        case FLEXRAY_RUN:
            if (state == READY && (driverAwake[0] || driverAwake[1])) {
                coldstartAttempts = cycle->coldstartAttempts;
                enterStartupListen();
                return;
            }
            break;
    }
    EV_WARN << "Rejecting host command " << static_cast<int>(request.getCommand())
            << " (channel index " << channel << ") in state " << getStateName(state) << endl;
    emit(hostCommandRejectedSignal, "command is unavailable in the current state or channel");
}

void FlexRayController::sendWakeupConfiguration(int channel)
{
    auto command = new FlexRayPhyCommand(FlexRayPhyCommand::CONFIGURE_WAKEUP);
    command->wakeupRxLow = cycle->wakeupRxLow;
    command->wakeupRxIdle = cycle->wakeupRxIdle;
    command->wakeupRxWindow = cycle->wakeupRxWindow;
    command->casRxLowMax = cycle->casRxLowMax;
    send(command, "phyOut", channel);
}

void FlexRayController::handleWakeupTimer()
{
    if (state == WAKEUP_DETECT) {
        finishWakeup(FLEXRAY_COLLISION_UNKNOWN);
        return;
    }
    if (state == WAKEUP_LISTEN) {
        clearWakeupTimers();
        setState(WAKEUP_SEND);
    }
    if (wakeupSymbolsSent == node->wakeupPattern) {
        finishWakeup(FLEXRAY_TRANSMITTED);
        return;
    }
    auto command = new FlexRayPhyCommand(FlexRayPhyCommand::LOW);
    command->lowBits = cycle->wakeupTxActive;
    command->ignoreAfterTx = node->ignoreAfterTx;
    command->monitorCollision = true;
    send(command, "phyOut", wakeupChannel);
    wakeupSymbolsSent++;
    EV_DETAIL << "Sent wakeup symbol " << wakeupSymbolsSent << " of " << node->wakeupPattern
              << " on channel " << "AB"[wakeupChannel] << endl;
    clock->scheduleClockEventAfter(ClockTime(100 * (cycle->wakeupTxActive + cycle->wakeupTxIdle), SIMTIME_NS), wakeupTimer);
}

void FlexRayController::handleWakeupNoiseTimer()
{
    // PS10 Figure 7-3 permits send after the noise limit if an attached channel is idle.
    if ((node->channels[0] && !channelBusy[0]) || (node->channels[1] && !channelBusy[1]))
        handleWakeupTimer();
}

void FlexRayController::restartWakeupNoiseTimer()
{
    if (wakeupNoiseTimer->isScheduled())
        clock->cancelClockEvent(wakeupNoiseTimer);
    clock->scheduleClockEventAfter(ClockTime(25LL * cycle->listenNoise * node->listenTimeout, SIMTIME_NS), wakeupNoiseTimer);
}

void FlexRayController::clearWakeupTimers()
{
    for (auto timer : {wakeupTimer, wakeupNoiseTimer})
        if (timer->isScheduled())
            clock->cancelClockEvent(timer);
}

void FlexRayController::handleWakeupEvent(int channel, FlexRayPhyEvent& event)
{
    switch (event.event) {
        case FlexRayPhyEvent::START:
            // Activity starting at the quiet deadline starts in the send interval.
            if (state == WAKEUP_LISTEN && wakeupTimer->isScheduled() && event.start < wakeupTimer->getArrivalTime())
                clock->cancelClockEvent(wakeupTimer);
            break;
        case FlexRayPhyEvent::IDLE:
            if (state == WAKEUP_LISTEN) {
                if (!wakeupNoiseTimer->isScheduled())
                    handleWakeupTimer();
                else if (!channelBusy[0] && !channelBusy[1] && !wakeupTimer->isScheduled())
                    clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), wakeupTimer);
            }
            break;
        case FlexRayPhyEvent::CAS:
            if (state == WAKEUP_LISTEN)
                restartWakeupNoiseTimer();
            break;
        case FlexRayPhyEvent::HEADER:
            if (state == WAKEUP_LISTEN)
                finishWakeup(FLEXRAY_RECEIVED_HEADER);
            else if (state == WAKEUP_DETECT)
                finishWakeup(FLEXRAY_COLLISION_HEADER);
            break;
        case FlexRayPhyEvent::WAKEUP_PATTERN:
            if (channel == wakeupChannel) {
                if (state == WAKEUP_LISTEN)
                    finishWakeup(FLEXRAY_RECEIVED_WUP);
                else if (state == WAKEUP_DETECT)
                    finishWakeup(FLEXRAY_COLLISION_WUP);
            }
            break;
        case FlexRayPhyEvent::WAKEUP_COLLISION:
            if (state == WAKEUP_SEND && channel == wakeupChannel) {
                if (wakeupTimer->isScheduled())
                    clock->cancelClockEvent(wakeupTimer);
                setState(WAKEUP_DETECT);
                clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), wakeupTimer);
            }
            break;
        case FlexRayPhyEvent::REMOTE_WAKEUP:
            EV_INFO << "Received remote wakeup indication on channel " << "AB"[channel] << endl;
            notifyHostStatus(FLEXRAY_REMOTE_WAKEUP, channel);
            break;
        default:
            break;
    }
}

void FlexRayController::finishWakeup(FlexRayWakeupStatus result)
{
    EV_INFO << "Wakeup completed on channel " << "AB"[wakeupChannel] << ": " << cEnum::getNameForValue(result) << endl;
    clearWakeupTimers();
    send(new FlexRayPhyCommand(FlexRayPhyCommand::STOP_WAKEUP_MONITOR), "phyOut", wakeupChannel);
    setState(READY);
    emit(wakeupResultSignal, static_cast<long>(result));
    notifyHostStatus(FLEXRAY_WAKEUP_COMPLETE, wakeupChannel, result);
}

void FlexRayController::notifyHostStatus(FlexRayHostStatus status, int channel, int result)
{
    if (!gate("hostOut")->isPathOK())
        return;
    auto message = new Message("flexRayStatus");
    auto indication = message->addTag<FlexRayStatusInd>();
    indication->setStatus(status);
    indication->setChannel(channel);
    indication->setResult(result);
    auto dispatch = message->addTag<DispatchProtocolReq>();
    dispatch->setProtocol(&flexrayProtocol);
    dispatch->setServicePrimitive(SP_INDICATION);
    send(message, "hostOut");
}

} // namespace inet::flexray
