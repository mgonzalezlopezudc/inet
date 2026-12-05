//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/can/CanBus.h"

#include "inet/linklayer/can/common/CanBitTiming.h"

namespace inet {
namespace physicallayer {

using namespace inet::can;

Define_Module(CanBus);

simsignal_t CanBus::packetReceivedSignal = registerSignal("packetReceived");

CanBus::~CanBus()
{
    cancelAndDelete(arbTimer);
    cancelAndDelete(frameEndTimer);
    cancelAndDelete(errorAbortTimer);
    cancelAndDelete(errorEndTimer);
    cancelAndDelete(ifsTimer);
    delete activeFrame;
    clearPendingBids();
}

void CanBus::initialize()
{
    arbitrationWindow = par("arbitrationWindow");
    nominalBitrate = bps(par("nominalBitrate"));

    double halfBitTime = 0.5 / nominalBitrate.get();
    if (arbitrationWindow.dbl() > halfBitTime)
        EV_WARN << "CanBus arbitrationWindow (" << arbitrationWindow << ") exceeds half nominal bit time (" << halfBitTime << "s)\n";

    int numPorts = gateSize("port");
    portActive.assign(numPorts, true);

    arbTimer = new cMessage("canArbResolve");
    frameEndTimer = new cMessage("canFrameEnd");
    errorAbortTimer = new cMessage("canErrorAbort");
    errorEndTimer = new cMessage("canErrorEnd");
    ifsTimer = new cMessage("canIfsEnd");
}

void CanBus::clearPendingBids()
{
    for (auto& kv : pendingBids)
        delete kv.second;
    pendingBids.clear();
}

int CanBus::countActivePeers(int excludePort) const
{
    int count = 0;
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (i != excludePort && portActive[i] && gate("port$o", i)->isConnected())
            ++count;
    }
    return count;
}

void CanBus::sendControlToPort(int portIdx, CanSignalType type)
{
    if (portIdx < 0 || portIdx >= (int)portActive.size())
        return;
    if (!gate("port$o", portIdx)->isConnected())
        return;
    auto sig = new CanSignal();
    sig->setSignalType(type);
    sig->setNominalBitrate(nominalBitrate);
    send(sig, "port$o", portIdx);
}

void CanBus::broadcastControl(CanSignalType type, int excludePort)
{
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (i != excludePort && portActive[i] && gate("port$o", i)->isConnected())
            sendControlToPort(i, type);
    }
}

void CanBus::handleMessage(cMessage *msg)
{
    if (msg == arbTimer) {
        resolveArbitration();
        return;
    }
    if (msg == frameEndTimer) {
        finishDataFrame();
        return;
    }
    if (msg == errorAbortTimer) {
        // Injected bit error aborts the in-flight frame with an Active Error Frame
        bps rate = activeFrame ? activeFrame->getNominalBitrate() : nominalBitrate;
        cancelEvent(frameEndTimer);
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPort = -1;
        startErrorOrOverload(false, true, rate);
        return;
    }
    if (msg == errorEndTimer) {
        finishErrorOrOverload();
        return;
    }
    if (msg == ifsTimer) {
        finishIfs();
        return;
    }

    int portIdx = msg->getArrivalGate()->getIndex();
    auto sig = check_and_cast<CanSignal *>(msg);
    switch (sig->getSignalType()) {
        case CAN_SIG_ARB_BID:
            handleArbitrationBid(portIdx, sig);
            break;
        case CAN_SIG_ERROR_FRAME:
        case CAN_SIG_OVERLOAD_FRAME:
            handleErrorOrOverloadSignal(portIdx, sig);
            break;
        case CAN_SIG_WITHDRAW:
            portActive[portIdx] = false;
            if (auto it = pendingBids.find(portIdx); it != pendingBids.end()) {
                delete it->second;
                pendingBids.erase(it);
            }
            if (phase == BusPhase::DATA && activeWinnerPort == portIdx) {
                cancelEvent(frameEndTimer);
                cancelEvent(errorAbortTimer);
                delete activeFrame;
                activeFrame = nullptr;
                activeWinnerPort = -1;
                phase = BusPhase::IDLE;
                broadcastControl(CAN_SIG_BUS_IDLE);
            }
            delete sig;
            break;
        case CAN_SIG_REJOIN:
            portActive[portIdx] = true;
            delete sig;
            break;
        default:
            delete sig;
            break;
    }
}

void CanBus::handleArbitrationBid(int portIdx, CanSignal *sig)
{
    if (!portActive[portIdx]) {
        delete sig;
        return;
    }

    if (phase == BusPhase::IDLE) {
        phase = BusPhase::ARBITRATION;
        pendingBids[portIdx] = sig;
        scheduleAfter(arbitrationWindow, arbTimer);
    }
    else if (phase == BusPhase::ARBITRATION) {
        if (auto it = pendingBids.find(portIdx); it != pendingBids.end())
            delete it->second;
        pendingBids[portIdx] = sig;
    }
    else {
        // Bus is currently busy (DATA / ERROR_OVERLOAD / IFS); node waits for BUS_IDLE
        delete sig;
        sendControlToPort(portIdx, CAN_SIG_ARB_LOST);
    }
}

void CanBus::resolveArbitration()
{
    if (pendingBids.empty()) {
        phase = BusPhase::IDLE;
        return;
    }

    int winnerPort = -1;
    CanArbitrationKey winnerKey;
    bool duplicateCollision = false;

    for (const auto& kv : pendingBids) {
        CanArbitrationKey key;
        key.frameFormat = kv.second->getFrameFormat();
        key.canId = kv.second->getCanId();
        key.rtr = kv.second->getRtr();

        if (winnerPort == -1) {
            winnerPort = kv.first;
            winnerKey = key;
        }
        else {
            int cmp = CanBitTiming::compareArbitrationPriority(key, winnerKey);
            if (cmp < 0) {
                winnerPort = kv.first;
                winnerKey = key;
                duplicateCollision = false;
            }
            else if (cmp == 0) {
                duplicateCollision = true;
            }
        }
    }

    if (duplicateCollision) {
        // Identical arbitration keys from two nodes simultaneously -> ISO 11898-1 bit error
        bps rate = pendingBids.begin()->second->getNominalBitrate();
        clearPendingBids();
        startErrorOrOverload(false, true, rate);
        return;
    }

    // Notify all losers immediately so they switch to RX and retry after IFS
    for (auto it = pendingBids.begin(); it != pendingBids.end(); ) {
        if (it->first != winnerPort) {
            sendControlToPort(it->first, CAN_SIG_ARB_LOST);
            delete it->second;
            it = pendingBids.erase(it);
        }
        else {
            ++it;
        }
    }

    activeWinnerPort = winnerPort;
    activeFrame = pendingBids[winnerPort];
    pendingBids.clear();

    phase = BusPhase::DATA;
    sendControlToPort(activeWinnerPort, CAN_SIG_ARB_WON);

    simtime_t txTime = activeFrame->getFrameDuration() - activeFrame->getIfsDuration() - arbitrationWindow;
    if (txTime < SIMTIME_ZERO)
        txTime = SIMTIME_ZERO;

    if (activeFrame->getBitErrorInjected())
        scheduleAfter(txTime / 2, errorAbortTimer);
    else
        scheduleAfter(txTime, frameEndTimer);
}

void CanBus::finishDataFrame()
{
    ASSERT(activeFrame != nullptr);
    emit(packetReceivedSignal, activeFrame);

    simtime_t ifsDur = activeFrame->getIfsDuration();
    int peers = countActivePeers(activeWinnerPort);

    if (peers > 0) {
        // Deliver winning frame to all other active ports
        for (int i = 0; i < (int)portActive.size(); ++i) {
            if (i != activeWinnerPort && portActive[i] && gate("port$o", i)->isConnected()) {
                auto copy = activeFrame->dup();
                copy->setSignalType(CAN_SIG_DATA_FRAME);
                send(copy, "port$o", i);
            }
        }
        sendControlToPort(activeWinnerPort, CAN_SIG_TX_ACKED);
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPort = -1;
        startIfs(ifsDur);
    }
    else {
        // No active peer acknowledged the frame -> ACK error (transmitter already notified via CAN_SIG_ACK_ERROR)
        bps rate = activeFrame->getNominalBitrate();
        sendControlToPort(activeWinnerPort, CAN_SIG_ACK_ERROR);
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPort = -1;
        phase = BusPhase::ERROR_OVERLOAD;
        simtime_t bitTime = SimTime(1.0 / rate.get());
        errorFlagStartTime = simTime();
        errorDominantEndTime = simTime() + 6 * bitTime;
        scheduleAfter(14 * bitTime, errorEndTimer);
    }
}

void CanBus::handleErrorOrOverloadSignal(int portIdx, CanSignal *sig)
{
    bool isOverload = (sig->getSignalType() == CAN_SIG_OVERLOAD_FRAME);
    bool activeFlag = sig->getActiveErrorFlag();
    bps rate = sig->getNominalBitrate() > bps(0) ? sig->getNominalBitrate() : nominalBitrate;
    delete sig;

    if (phase == BusPhase::ERROR_OVERLOAD) {
        // Deterministic superposition: if a second Active Error Flag arrives during
        // the 6-bit dominant phase, extend dominant duration up to 12 bits total.
        if (activeFlag && simTime() <= errorDominantEndTime) {
            simtime_t bitTime = SimTime(1.0 / rate.get());
            simtime_t maxDomEnd = errorFlagStartTime + 12 * bitTime;
            simtime_t newDomEnd = std::min(simTime() + 6 * bitTime, maxDomEnd);
            if (newDomEnd > errorDominantEndTime) {
                errorDominantEndTime = newDomEnd;
                cancelEvent(errorEndTimer);
                scheduleAt(errorDominantEndTime + 8 * bitTime, errorEndTimer);
            }
        }
        return;
    }

    if (phase == BusPhase::DATA || phase == BusPhase::ARBITRATION) {
        cancelEvent(arbTimer);
        cancelEvent(frameEndTimer);
        cancelEvent(errorAbortTimer);
        clearPendingBids();
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPort = -1;
    }
    else if (phase == BusPhase::IFS) {
        cancelEvent(ifsTimer);
    }

    startErrorOrOverload(isOverload, activeFlag, rate);
}

void CanBus::startErrorOrOverload(bool isOverload, bool activeFlag, bps bitrate)
{
    phase = BusPhase::ERROR_OVERLOAD;
    simtime_t bitTime = SimTime(1.0 / bitrate.get());
    errorFlagStartTime = simTime();
    errorDominantEndTime = simTime() + 6 * bitTime;
    // 6 dominant (or passive) flag bits + 8 recessive delimiter bits = 14 bits
    scheduleAfter(14 * bitTime, errorEndTimer);
    broadcastControl(isOverload ? CAN_SIG_OVERLOAD_FRAME : CAN_SIG_ERROR_FRAME);
}

void CanBus::finishErrorOrOverload()
{
    simtime_t ifsDur = SimTime(3.0 / nominalBitrate.get());
    startIfs(ifsDur);
}

void CanBus::startIfs(simtime_t ifsDuration)
{
    phase = BusPhase::IFS;
    if (ifsDuration <= SIMTIME_ZERO)
        ifsDuration = SimTime(3.0 / nominalBitrate.get());
    scheduleAfter(ifsDuration, ifsTimer);
}

void CanBus::finishIfs()
{
    phase = BusPhase::IDLE;
    broadcastControl(CAN_SIG_BUS_IDLE);
}

} // namespace physicallayer
} // namespace inet
