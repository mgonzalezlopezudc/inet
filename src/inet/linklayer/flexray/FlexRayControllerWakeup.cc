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
                setState(WAKEUP_LISTEN);
                wakeupNoiseWait = false;
                wakeupSymbolsSent = 0;
                clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), wakeupTimer);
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
        // A drive beginning at the timer boundary did not occupy the listen window.
        bool busyA = channelBusy[0] && channelActivityStart[0] < simTime();
        bool busyB = channelBusy[1] && channelActivityStart[1] < simTime();
        if (busyA || busyB) {
            // PS10 Figure 7-3: wait longer when activity disturbs the quiet interval.
            if (!wakeupNoiseWait) {
                wakeupNoiseWait = true;
                clock->scheduleClockEventAfter(ClockTime(25LL * cycle->listenNoise * node->listenTimeout, SIMTIME_NS), wakeupTimer);
                return;
            }
            if (wakeupChannel == 0 ? busyA : busyB)
                return;
        }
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
    clock->scheduleClockEventAfter(ClockTime(100 * (cycle->wakeupTxActive + cycle->wakeupTxIdle), SIMTIME_NS), wakeupTimer);
}

void FlexRayController::handleWakeupEvent(int channel, FlexRayPhyEvent& event)
{
    switch (event.event) {
        case FlexRayPhyEvent::START:
            channelBusy[channel] = true;
            channelActivityStart[channel] = event.start;
            break;
        case FlexRayPhyEvent::IDLE:
            channelBusy[channel] = false;
            if (state == WAKEUP_LISTEN && !wakeupTimer->isScheduled())
                clock->scheduleClockEventAfter(ClockTime(25 * node->listenTimeout, SIMTIME_NS), wakeupTimer);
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
            notifyHostStatus(FLEXRAY_REMOTE_WAKEUP, channel);
            break;
        default:
            break;
    }
}

void FlexRayController::finishWakeup(FlexRayWakeupStatus result)
{
    if (wakeupTimer->isScheduled())
        clock->cancelClockEvent(wakeupTimer);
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
