//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/can/CanBus.h"

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet {
namespace physicallayer {

using namespace inet::can;

namespace {

std::vector<uint8_t> extractPayloadBytes(Packet *pkt, const CanFrameHeader& hdr)
{
    std::vector<uint8_t> payloadBytes;
    b hdrLen = hdr.getChunkLength();
    if (!hdr.getRtr() && pkt->getDataLength() > hdrLen) {
        auto raw = pkt->peekDataAt<BytesChunk>(hdrLen, pkt->getDataLength() - hdrLen);
        payloadBytes = raw->getBytes();
    }
    return payloadBytes;
}

bps getDataPhaseBitrate(const CanSignal *sig, const CanFrameHeader& hdr)
{
    if (hdr.getXlf())
        return sig->getXlDataBitrate();
    if (hdr.getFdf() && hdr.getBrs())
        return sig->getFdDataBitrate();
    return sig->getNominalBitrate();
}

simtime_t getBitOffset(const CanSignal& signal, const CanFrameBitstream& bitstream, int index, bps nominal, bps data)
{
    return CanBitTiming::computeBitOffsetTime(bitstream, index, nominal, data,
        signal.getSampleAlignedBrs(), signal.getNominalSamplePoint(), signal.getFdDataSamplePoint());
}

} // namespace

Define_Module(CanBus);

simsignal_t CanBus::packetReceivedSignal = registerSignal("packetReceived");
simsignal_t CanBus::canBusArbitrationTimeSignal = registerSignal("canBusArbitrationTime");
simsignal_t CanBus::canBusDataTimeSignal = registerSignal("canBusDataTime");
simsignal_t CanBus::canBusErrorTimeSignal = registerSignal("canBusErrorTime");
simsignal_t CanBus::canBusOverloadTimeSignal = registerSignal("canBusOverloadTime");
simsignal_t CanBus::canBusIfsTimeSignal = registerSignal("canBusIfsTime");
simsignal_t CanBus::canBusNominalTimeSignal = registerSignal("canBusNominalTime");
simsignal_t CanBus::canBusDataRateTimeSignal = registerSignal("canBusDataRateTime");

CanBus::~CanBus()
{
    cancelAndDelete(arbTimer);
    cancelAndDelete(ackSampleTimer);
    cancelAndDelete(ackSlotTimer);
    cancelAndDelete(frameEndTimer);
    cancelAndDelete(receiveValidTimer);
    cancelAndDelete(errorAbortTimer);
    cancelAndDelete(transmitterBitErrorTimer);
    cancelAndDelete(resXlErrorTimer);
    cancelAndDelete(errorEndTimer);
    cancelAndDelete(ifsTimer);
    cancelAndDelete(idleRecessiveTimer);
    cancelPendingArbLostTimers();
    for (const auto& [timer, event] : receiverTrailerEvents) {
        cancelAndDelete(timer);
        delete event.delivery;
    }
    delete activeFrame;
    clearPendingBids();
}

void CanBus::initialize()
{
    arbitrationWindow = par("arbitrationWindow");
    nominalBitrate = bps(par("nominalBitrate"));
    enablePropagationDelay = par("enablePropagationDelay");
    enableNominalSampling = par("enableNominalSampling");
    enableReceiverTrailerSampling = par("enableReceiverTrailerSampling");
    enableAckTiming = par("enableAckTiming").boolValue() || enableReceiverTrailerSampling;
    busLength = par("busLength");
    propagationSpeed = par("propagationSpeed");
    if (enableAckTiming && (!(propagationSpeed > 0) || !(busLength >= 0)))
        throw cRuntimeError("CAN ACK timing requires positive propagationSpeed and nonnegative busLength");
    reportArbitrationLossAtBitTime = par("reportArbitrationLossAtBitTime");

    double halfBitTime = 0.5 / nominalBitrate.get();
    if (arbitrationWindow.dbl() > halfBitTime)
        EV_WARN << "CanBus arbitrationWindow (" << arbitrationWindow << ") exceeds half nominal bit time (" << halfBitTime << "s)\n";

    int numPorts = gateSize("port");
    portActive.assign(numPorts, true);
    portHasRxFaultSchedule.assign(numPorts, false);
    portCapability.assign(numPorts, 3);
    portListenOnly.assign(numPorts, false);
    portRestrictedOperation.assign(numPorts, false);
    portErrorSignalling.assign(numPorts, true);
    portProtocolExceptionHandling.assign(numPorts, true);
    portErrorState.assign(numPorts, CAN_ERROR_ACTIVE);
    portBusOffRestartRequested.assign(numPorts, false);
    portInProtocolException.assign(numPorts, false);
    portRecessiveSince.assign(numPorts, SIMTIME_ZERO);
    portTiming.assign(numPorts, PortTimingConfig{});
    if (enableAckTiming)
        ackPulses.resize(numPorts);
    portPositions.clear();
    cStringTokenizer posTok(par("nodePositions"), ", ");
    while (posTok.hasMoreTokens())
        portPositions.push_back(std::atof(posTok.nextToken()));

    arbTimer = new cMessage("canArbResolve");
    ackSampleTimer = new cMessage("canAckSample");
    ackSlotTimer = new cMessage("canAckSlot");
    frameEndTimer = new cMessage("canFrameEnd");
    receiveValidTimer = new cMessage("canReceiveValid");
    errorAbortTimer = new cMessage("canErrorAbort");
    transmitterBitErrorTimer = new cMessage("canTransmitterBitError");
    transmitterBitErrorTimer->setSchedulingPriority(1); // process a coincident shared bus error first
    resXlErrorTimer = new cMessage("canResXlError");
    errorEndTimer = new cMessage("canErrorEnd");
    ifsTimer = new cMessage("canIfsEnd");
    idleRecessiveTimer = new cMessage("canIdleRecessive");
}

void CanBus::setPhase(BusPhase nextPhase)
{
    simtime_t now = simTime();
    simtime_t dt = now - phaseStartTime;
    if (dt > SIMTIME_ZERO) {
        switch (phase) {
            case BusPhase::ARBITRATION:
                emit(canBusArbitrationTimeSignal, dt);
                emit(canBusNominalTimeSignal, dt);
                break;
            case BusPhase::DATA:
                emit(canBusDataTimeSignal, dt);
                emitOccupancySplit(dt);
                break;
            case BusPhase::ERROR_OVERLOAD:
                if (currentErrorIsOverload)
                    emit(canBusOverloadTimeSignal, dt);
                else
                    emit(canBusErrorTimeSignal, dt);
                emit(canBusNominalTimeSignal, dt);
                break;
            case BusPhase::IFS:
                emit(canBusIfsTimeSignal, dt);
                emit(canBusNominalTimeSignal, dt);
                break;
            case BusPhase::IDLE:
                break;
        }
    }
    phase = nextPhase;
    phaseStartTime = now;
}

void CanBus::emitOccupancySplit(simtime_t dataPhaseDuration)
{
    if (!hasListeners(canBusNominalTimeSignal) && !hasListeners(canBusDataRateTimeSignal))
        return;
    if (activeFrame == nullptr) {
        emit(canBusNominalTimeSignal, dataPhaseDuration);
        return;
    }
    auto pkt = dynamic_cast<Packet *>(activeFrame->getEncapsulatedPacket());
    if (pkt == nullptr) {
        emit(canBusNominalTimeSignal, dataPhaseDuration);
        return;
    }
    const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
    if (hdr->getXlf() || (hdr->getFdf() && hdr->getBrs())) {
        bps nomRate = activeFrame->getNominalBitrate() > bps(0) ? activeFrame->getNominalBitrate() : nominalBitrate;
        bps dataRate = getDataPhaseBitrate(activeFrame, *hdr);
        auto payload = extractPayloadBytes(pkt, *hdr);
        auto dur = CanBitTiming::computeFrameDuration(
            *hdr, payload, nomRate, activeFrame->getFdDataBitrate(), activeFrame->getXlDataBitrate(), CanStuffingMode::EXACT);
        simtime_t fastTime = dataRate > bps(0) ? SimTime(static_cast<double>(dur.dataBits) / dataRate.get()) : SIMTIME_ZERO;
        if (fastTime > dataPhaseDuration)
            fastTime = dataPhaseDuration;
        simtime_t nomTime = dataPhaseDuration - fastTime;
        if (nomTime > SIMTIME_ZERO)
            emit(canBusNominalTimeSignal, nomTime);
        if (fastTime > SIMTIME_ZERO)
            emit(canBusDataRateTimeSignal, fastTime);
    }
    else {
        emit(canBusNominalTimeSignal, dataPhaseDuration);
    }
}

void CanBus::refreshDisplay() const
{
    const char *label = "IDLE";
    switch (phase) {
        case BusPhase::IDLE: label = "IDLE"; break;
        case BusPhase::ARBITRATION: label = "ARB"; break;
        case BusPhase::DATA: label = "DATA"; break;
        case BusPhase::ERROR_OVERLOAD: label = currentErrorIsOverload ? "OVL" : "ERR"; break;
        case BusPhase::IFS: label = "IFS"; break;
    }
    getDisplayString().setTagArg("t", 0, label);
}

double CanBus::getPairPropagationDistance(int portA, int portB) const
{
    if (!portPositions.empty() && portA >= 0 && portB >= 0
            && portA < (int)portPositions.size() && portB < (int)portPositions.size()) {
        return std::fabs(portPositions[portA] - portPositions[portB]);
    }
    return busLength;
}

void CanBus::clearPendingBids()
{
    for (auto& kv : pendingBids)
        delete kv.second;
    pendingBids.clear();
}

void CanBus::cancelPendingArbLostTimers()
{
    for (auto *t : arbLostTimers)
        cancelAndDelete(t);
    arbLostTimers.clear();
}

void CanBus::armIdleRecessiveTimerIfNeeded()
{
    if (phase != BusPhase::IDLE)
        return;
    const simtime_t idleCondition = SimTime(11.0 / nominalBitrate.get());
    simtime_t earliest = SimTime::getMaxTime();
    for (size_t port = 0; port < portActive.size(); ++port)
        if (isIntegratingPort(port))
            earliest = std::min(earliest, portRecessiveSince[port] + idleCondition);
    cancelEvent(idleRecessiveTimer);
    if (earliest != SimTime::getMaxTime())
        scheduleAt(std::max(simTime(), earliest), idleRecessiveTimer);
}

bool CanBus::isActiveWinner(int portIdx) const
{
    return std::find(activeWinnerPorts.begin(), activeWinnerPorts.end(), portIdx) != activeWinnerPorts.end();
}

bool CanBus::isFormatCompatible(int capability, CanFrameFormat fmt) const
{
    switch (capability) {
        case 0: // canClassic
        case 1: // canFdTolerant
            return fmt == CAN_CBFF || fmt == CAN_CEFF;
        case 2: // canFd
            return fmt != CAN_XL;
        case 3: // canXl
        default:
            return true;
    }
}

bool CanBus::isEligibleAckReceiver(int port) const
{
    const CanFrameFormat fmt = activeFrame->getFrameFormat();
    return !isActiveWinner(port)
        && erroredRxPorts.count(port) == 0
        && portActive[port]
        && !portListenOnly[port]
        && !portInProtocolException[port]
        && portErrorState[port] != CAN_BUS_OFF
        && (portErrorSignalling[port] || fmt == CAN_XL)
        && isFormatCompatible(portCapability[port], fmt)
        && gate("port$o", port)->isConnected();
}

bool CanBus::hasEligibleAckReceiver()
{
    static const simsignal_t contributorSignal = registerSignal("canAckContributor");
    const bool report = hasListeners(contributorSignal);
    bool acknowledged = false;
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (isEligibleAckReceiver(i)) {
            if (!report)
                return true;
            acknowledged = true;
            emit(contributorSignal, static_cast<long>(i));
        }
    }
    return acknowledged;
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

bool CanBus::isIntegratingPort(int port) const
{
    return portActive[port] && gate("port$o", port)->isConnected() &&
        (portErrorState[port] == CAN_BUS_OFF ? portBusOffRestartRequested[port] : portInProtocolException[port]);
}

void CanBus::startPortIntegration(int port)
{
    const bool enteringException = !portInProtocolException[port];
    portInProtocolException[port] = true;
    portRecessiveSince[port] = simTime();
    static const simsignal_t integrationSignal = registerSignal("canProtocolException");
    if (enteringException && hasListeners(integrationSignal))
        emit(integrationSignal, 2L * port + 1);
}

void CanBus::notifyIntegratingPorts()
{
    const simtime_t earliestStart = simTime() - SimTime(11.0 / nominalBitrate.get());
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (!isIntegratingPort(i) || portRecessiveSince[i] > earliestStart)
            continue;
        if (portErrorState[i] == CAN_BUS_OFF) {
            portRecessiveSince[i] = simTime();
            auto sig = new CanSignal();
            sig->setSignalType(CAN_SIG_RECESSIVE_SEQ);
            sig->setNominalBitrate(nominalBitrate);
            sig->setRecessiveOccurrences(1);
            send(sig, "port$o", i);
        }
        else {
            portInProtocolException[i] = false;
            static const simsignal_t integrationSignal = registerSignal("canProtocolException");
            if (hasListeners(integrationSignal))
                emit(integrationSignal, 2L * i);
            sendControlToPort(i, CAN_SIG_BUS_IDLE);
        }
    }
}

void CanBus::sendErrorControlToPort(int portIdx, CanSignalType type, CanErrorType errorType, bool isDetector, bool activeFlag, bool duringArbitration, bool dominantAfterErrorFlag)
{
    if (portIdx < 0 || portIdx >= (int)portActive.size())
        return;
    if (!gate("port$o", portIdx)->isConnected())
        return;
    auto sig = new CanSignal();
    sig->setSignalType(type);
    sig->setNominalBitrate(nominalBitrate);
    sig->setErrorType(errorType);
    sig->setIsErrorDetector(isDetector);
    sig->setActiveErrorFlag(activeFlag);
    sig->setDuringArbitration(duringArbitration);
    sig->setDominantAfterErrorFlag(dominantAfterErrorFlag);
    send(sig, "port$o", portIdx);
}

void CanBus::broadcastControl(CanSignalType type, int excludePort)
{
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (i != excludePort && portActive[i] && gate("port$o", i)->isConnected()
            && (type != CAN_SIG_BUS_IDLE || !portInProtocolException[i]))
            sendControlToPort(i, type);
    }
}

void CanBus::handleMessage(cMessage *msg)
{
    if (msg == arbTimer) {
        resolveArbitration();
        return;
    }
    if (msg == ackSampleTimer) {
        handleAckSample();
        return;
    }
    if (msg == ackSlotTimer) {
        handleAckSlot();
        return;
    }
    if (msg == frameEndTimer) {
        finishDataFrame();
        return;
    }
    if (msg == receiveValidTimer) {
        deliverDataFrame();
        return;
    }
    if (msg == resXlErrorTimer) {
        handleRecessiveResXl();
        return;
    }
    if (msg == transmitterBitErrorTimer) {
        handleTransmitterBitError();
        return;
    }
    if (msg == errorAbortTimer) {
        // Injected/detected bit, stuff, form, CRC, or ACK error aborts the in-flight frame
        bps rate = activeFrame ? activeFrame->getNominalBitrate() : nominalBitrate;
        cancelEvent(ackSampleTimer);
        cancelEvent(ackSlotTimer);
        cancelEvent(frameEndTimer);
        cancelEvent(receiveValidTimer);
        cancelEvent(resXlErrorTimer);
        cancelEvent(transmitterBitErrorTimer);
        cancelPendingArbLostTimers();
        cancelReceiverTrailerEvents();
        auto errType = pendingErrorType != CAN_ERR_NONE ? pendingErrorType : CAN_ERR_BIT;
        auto detectors = std::move(pendingErrorDetectorPorts);
        pendingErrorDetectorPorts.clear();
        pendingErrorType = CAN_ERR_NONE;
        bool activeFlag = pendingErrorActiveFlag;
        pendingErrorActiveFlag = true;
        if (errType == CAN_ERR_ACK) {
            handleAckSlot();
            return;
        }
        startErrorOrOverload(false, activeFlag, rate, errType, detectors);
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPorts.clear();
        erroredRxPorts.clear();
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
    if (msg == idleRecessiveTimer) {
        if (phase == BusPhase::IDLE) {
            notifyIntegratingPorts();
            armIdleRecessiveTimerIfNeeded();
        }
        return;
    }
    if (msg->isSelfMessage()) {
        if (auto it = receiverTrailerEvents.find(msg); it != receiverTrailerEvents.end()) {
            const auto event = it->second;
            receiverTrailerEvents.erase(it);
            handleReceiverTrailerEvent(msg, event);
            return;
        }
        auto it = std::find(arbLostTimers.begin(), arbLostTimers.end(), msg);
        if (it != arbLostTimers.end()) {
            int lostPort = msg->getKind();
            arbLostTimers.erase(it);
            delete msg;
            sendControlToPort(lostPort, CAN_SIG_ARB_LOST);
            return;
        }
        delete msg;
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
            cancelReceiverTrailerEvents(portIdx);
            armIdleRecessiveTimerIfNeeded();
            if (auto it = pendingBids.find(portIdx); it != pendingBids.end()) {
                delete it->second;
                pendingBids.erase(it);
            }
            if (phase == BusPhase::DATA && isActiveWinner(portIdx)) {
                activeWinnerPorts.erase(
                    std::remove(activeWinnerPorts.begin(), activeWinnerPorts.end(), portIdx),
                    activeWinnerPorts.end());
                if (activeWinnerPorts.empty()) {
                    cancelEvent(ackSampleTimer);
                    cancelEvent(ackSlotTimer);
                    cancelEvent(frameEndTimer);
                    cancelEvent(receiveValidTimer);
                    cancelEvent(errorAbortTimer);
                    cancelEvent(transmitterBitErrorTimer);
                    cancelEvent(resXlErrorTimer);
                    cancelPendingArbLostTimers();
                    cancelReceiverTrailerEvents();
                    setPhase(BusPhase::IDLE);
                    delete activeFrame;
                    activeFrame = nullptr;
                    erroredRxPorts.clear();
                    pendingErrorDetectorPorts.clear();
                    pendingErrorType = CAN_ERR_NONE;
                    for (size_t port = 0; port < portActive.size(); ++port)
                        if (isIntegratingPort(port))
                            portRecessiveSince[port] = simTime();
                    broadcastControl(CAN_SIG_BUS_IDLE);
                    armIdleRecessiveTimerIfNeeded();
                }
            }
            delete sig;
            break;
        case CAN_SIG_REJOIN:
            portActive[portIdx] = true;
            startPortIntegration(portIdx);
            sendControlToPort(portIdx, CAN_SIG_BUS_BUSY);
            armIdleRecessiveTimerIfNeeded();
            delete sig;
            break;
        case CAN_SIG_PORT_CONFIG:
            handlePortConfig(portIdx, sig);
            break;
        default:
            delete sig;
            break;
    }
}

void CanBus::handlePortConfig(int portIdx, CanSignal *sig)
{
    if (portIdx >= 0 && portIdx < (int)portActive.size()) {
        if (sig->getHasRxFaultSchedule())
            portHasRxFaultSchedule[portIdx] = true;
        portCapability[portIdx] = sig->getControllerCapability();
        portListenOnly[portIdx] = sig->getListenOnly();
        portRestrictedOperation[portIdx] = sig->getRestrictedOperation();
        portErrorSignalling[portIdx] = sig->getErrorSignalling();
        portProtocolExceptionHandling[portIdx] = sig->getProtocolExceptionHandling();
        if (sig->getBusOffRestartRequested() && !portBusOffRestartRequested[portIdx])
            portRecessiveSince[portIdx] = simTime();
        portBusOffRestartRequested[portIdx] = sig->getBusOffRestartRequested();
        portErrorState[portIdx] = sig->getErrorState();
        if (portErrorState[portIdx] == CAN_BUS_OFF)
            portInProtocolException[portIdx] = false;
        if (sig->getBitTimingCheckEnabled() || enableAckTiming) {
            anyBitTimingCheckEnabled |= sig->getBitTimingCheckEnabled();
            auto& cfg = portTiming[portIdx];
            cfg.checkEnabled |= sig->getBitTimingCheckEnabled();
            cfg.nominalBitrate = sig->getNominalBitrate();
            cfg.fdDataBitrate = sig->getFdDataBitrate();
            cfg.xlDataBitrate = sig->getXlDataBitrate();
            cfg.fdDataSamplePoint = sig->getFdDataSamplePoint();
            cfg.timeQuanta = sig->getTimeQuanta();
            cfg.propSeg = sig->getPropSeg();
            cfg.phaseSeg1 = sig->getPhaseSeg1();
            cfg.phaseSeg2 = sig->getPhaseSeg2();
            cfg.sjw = sig->getSjw();
            cfg.oscillatorTolerance = sig->getOscillatorTolerance();
        }
        armIdleRecessiveTimerIfNeeded();
    }
    delete sig;
}

void CanBus::handleArbitrationBid(int portIdx, CanSignal *sig)
{
    if (!portActive[portIdx] || portErrorState[portIdx] == CAN_BUS_OFF || portRestrictedOperation[portIdx]
        || portListenOnly[portIdx] || !isFormatCompatible(portCapability[portIdx], sig->getFrameFormat())
        || (!portErrorSignalling[portIdx] && sig->getFrameFormat() != CAN_XL)) {
        delete sig;
        return;
    }

    if (portInProtocolException[portIdx]) {
        delete sig;
        sendControlToPort(portIdx, CAN_SIG_ARB_DEFERRED);
    }
    else if (phase == BusPhase::IDLE) {
        cancelEvent(idleRecessiveTimer);
        setPhase(BusPhase::ARBITRATION);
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
        sendControlToPort(portIdx, CAN_SIG_ARB_DEFERRED);
    }
}

void CanBus::resolveArbitration()
{
    if (pendingBids.empty()) {
        setPhase(BusPhase::IDLE);
        armIdleRecessiveTimerIfNeeded();
        return;
    }

    std::vector<int> winners;
    CanArbitrationKey winnerKey;

    for (const auto& kv : pendingBids) {
        const auto packet = check_and_cast<Packet *>(kv.second->getEncapsulatedPacket());
        const auto key = CanArbitrationKey::fromHeader(*packet->peekAtFront<CanFrameHeader>());

        if (winners.empty()) {
            winners.push_back(kv.first);
            winnerKey = key;
        }
        else {
            int cmp = CanBitTiming::compareArbitrationPriority(key, winnerKey);
            if (cmp < 0) {
                winners.clear();
                winners.push_back(kv.first);
                winnerKey = key;
            }
            else if (cmp == 0) {
                winners.push_back(kv.first);
            }
        }
    }

    // Notify all losers (immediately by default, or at actual losing arbitration bit time if enabled)
    std::vector<uint8_t> winStuffed;
    bps winNomRate = nominalBitrate;
    if (reportArbitrationLossAtBitTime) {
        auto itWin = pendingBids.find(winners[0]);
        if (itWin != pendingBids.end() && itWin->second->getNominalBitrate() > bps(0))
            winNomRate = itWin->second->getNominalBitrate();
        auto winArb = CanBitTiming::buildArbitrationBits(winnerKey);
        std::vector<uint8_t> winPrefix;
        winPrefix.push_back(0);
        winPrefix.insert(winPrefix.end(), winArb.begin(), winArb.end());
        winStuffed = CanBitTiming::applyDynamicStuffing(winPrefix);
    }

    for (auto it = pendingBids.begin(); it != pendingBids.end(); ) {
        if (std::find(winners.begin(), winners.end(), it->first) == winners.end()) {
            if (reportArbitrationLossAtBitTime) {
                const auto packet = check_and_cast<Packet *>(it->second->getEncapsulatedPacket());
                const auto loseKey = CanArbitrationKey::fromHeader(*packet->peekAtFront<CanFrameHeader>());
                auto loseArb = CanBitTiming::buildArbitrationBits(loseKey);
                std::vector<uint8_t> losePrefix;
                losePrefix.push_back(0);
                losePrefix.insert(losePrefix.end(), loseArb.begin(), loseArb.end());
                auto loseStuffed = CanBitTiming::applyDynamicStuffing(losePrefix);
                size_t minN = std::min(winStuffed.size(), loseStuffed.size());
                size_t loseBitIdx = minN;
                for (size_t b = 0; b < minN; ++b) {
                    if (winStuffed[b] != loseStuffed[b]) {
                        loseBitIdx = b;
                        break;
                    }
                }
                simtime_t delay = SimTime(static_cast<double>(loseBitIdx) / winNomRate.get()) - arbitrationWindow;
                if (delay <= SIMTIME_ZERO) {
                    sendControlToPort(it->first, CAN_SIG_ARB_LOST);
                }
                else {
                    auto *lostTimer = new cMessage("canArbLost");
                    lostTimer->setKind(it->first);
                    arbLostTimers.push_back(lostTimer);
                    scheduleAfter(delay, lostTimer);
                }
            }
            else {
                sendControlToPort(it->first, CAN_SIG_ARB_LOST);
            }
            delete it->second;
            it = pendingBids.erase(it);
        }
        else {
            ++it;
        }
    }

    activeWinnerPorts = winners;
    activeFrame = pendingBids[winners[0]];
    pendingErrorDetectorPorts.clear();
    pendingErrorType = CAN_ERR_NONE;
    pendingErrorActiveFlag = true;

    bool hasCollisionMismatch = false;
    bool commonWinnerTiming = true;
    simtime_t collisionDelay = SIMTIME_ZERO;

    if (winners.size() > 1) {
        // Compare post-arbitration on-wire bitstreams across all tied co-winners
        std::vector<CanFrameBitstream> bitstreams;
        std::vector<bps> dataRates;
        bitstreams.reserve(winners.size());
        dataRates.reserve(winners.size());
        for (int port : winners) {
            CanSignal *s = pendingBids[port];
            auto pkt = check_and_cast<Packet *>(s->getEncapsulatedPacket());
            const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
            auto payload = extractPayloadBytes(pkt, *hdr);
            bitstreams.push_back(CanBitTiming::buildFrameBitstream(*hdr, payload, true));
            dataRates.push_back(getDataPhaseBitrate(s, *hdr));
            commonWinnerTiming &= s->getFrameFormat() == activeFrame->getFrameFormat() &&
                s->getNominalBitrate() == activeFrame->getNominalBitrate() &&
                s->getFrameDuration() == activeFrame->getFrameDuration() &&
                s->getIfsDuration() == activeFrame->getIfsDuration() && dataRates.back() == dataRates.front();
            if (bitstreams.back().fdRateSwitch) {
                commonWinnerTiming &= s->getSampleAlignedBrs() == activeFrame->getSampleAlignedBrs() &&
                    s->getNominalSamplePoint() == activeFrame->getNominalSamplePoint() &&
                    s->getFdDataSamplePoint() == activeFrame->getFdDataSamplePoint();
            }
        }

        size_t maxLen = 0;
        for (const auto& bs : bitstreams)
            maxLen = std::max(maxLen, bs.bits.size());

        int diffIdx = -1;
        for (size_t i = 0; i < maxLen; ++i) {
            uint8_t firstBit = (i < bitstreams[0].bits.size()) ? bitstreams[0].bits[i] : 1;
            for (size_t w = 1; w < bitstreams.size(); ++w) {
                uint8_t b = (i < bitstreams[w].bits.size()) ? bitstreams[w].bits[i] : 1;
                if (b != firstBit) {
                    diffIdx = static_cast<int>(i);
                    break;
                }
            }
            if (diffIdx >= 0)
                break;
        }

        if (diffIdx >= 0) {
            hasCollisionMismatch = true;
            pendingErrorType = CAN_ERR_BIT;
            // Dominant (0) wins on wired-AND bus; recessive-sending co-winners detect the bit error
            size_t refIdx = 0;
            for (size_t w = 0; w < winners.size(); ++w) {
                uint8_t b = (static_cast<size_t>(diffIdx) < bitstreams[w].bits.size()) ? bitstreams[w].bits[diffIdx] : 1;
                if (b == 1)
                    pendingErrorDetectorPorts.push_back(winners[w]);
                else
                    refIdx = w;
            }
            bps nomRate = pendingBids[winners[refIdx]]->getNominalBitrate();
            simtime_t bitOffset = getBitOffset(*pendingBids[winners[refIdx]], bitstreams[refIdx], diffIdx + 1,
                nomRate, dataRates[refIdx]);
            collisionDelay = bitOffset - arbitrationWindow;
            if (collisionDelay < SIMTIME_ZERO)
                collisionDelay = SIMTIME_ZERO;
        }
    }

    pendingTransmitterBitErrors.clear();
    if (commonWinnerTiming && !hasCollisionMismatch) {
        for (int port : activeWinnerPorts) {
            const auto offset = pendingBids.at(port)->getTxBitErrorOffset();
            if (portErrorSignalling[port] && offset >= SIMTIME_ZERO)
                pendingTransmitterBitErrors.emplace(simTime() + std::max(SIMTIME_ZERO, offset - arbitrationWindow), port);
        }
        scheduleNextTransmitterBitError();
    }

    // Delete remaining tied signal copies (activeFrame is pendingBids[winners[0]])
    for (int port : winners) {
        if (port != winners[0])
            delete pendingBids[port];
    }
    pendingBids.clear();

    setPhase(BusPhase::DATA);
    lastFinishedFrameId = -1;
    erroredRxPorts.clear();
    failedTransmitterPorts.clear();
    ackObservations.clear();
    sampleReceiverTrailer = false;
    recessiveBitsAtIntermissionEnd = 11;
    consecutiveOverloadCount = 0;
    for (int port : activeWinnerPorts)
        sendControlToPort(port, CAN_SIG_ARB_WON);

    // Inform receivers of SOF, including controllers waiting out suspend transmission.
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (!isActiveWinner(i) && portActive[i] && portErrorState[i] != CAN_BUS_OFF
                && gate("port$o", i)->isConnected()) {
            sendControlToPort(i, CAN_SIG_BUS_BUSY);
        }
    }

    const CanFrameFormat fmt = activeFrame->getFrameFormat();
    const bool isFdOrXl = (fmt == CAN_FBFF || fmt == CAN_FEFF || fmt == CAN_XL);
    const bool timeAck = enableAckTiming && commonWinnerTiming;
    if (timeAck)
        std::fill(ackPulses.begin(), ackPulses.end(), AckPulse{});
    std::vector<int> classicFormErrorPorts;

    if (isFdOrXl) {
        for (int i = 0; i < (int)portActive.size(); ++i) {
            if (isActiveWinner(i) || !portActive[i] || !gate("port$o", i)->isConnected())
                continue;
            if (portErrorState[i] == CAN_BUS_OFF || portInProtocolException[i])
                continue;
            if (!portErrorSignalling[i])
                continue;
            if (portCapability[i] == 0) { // canClassic raises Form Error at FDF=1
                if (portListenOnly[i]) {
                    erroredRxPorts.insert(i);
                }
                else if (portRestrictedOperation[i])
                    startPortIntegration(i);
                else if (portErrorState[i] == CAN_ERROR_ACTIVE) {
                    classicFormErrorPorts.push_back(i);
                }
                else {
                    erroredRxPorts.insert(i);
                    sendErrorControlToPort(i, CAN_SIG_ERROR_FRAME, CAN_ERR_FORM, true, false);
                }
            }
            else if (portCapability[i] == 1) { // canFdTolerant enters Protocol Exception on FD/XL
                startPortIntegration(i);
            }
            else if (portCapability[i] == 2 && fmt == CAN_XL) { // canFd enters Protocol Exception on XL
                if (portProtocolExceptionHandling[i] || portRestrictedOperation[i])
                    startPortIntegration(i);
                else if (!portListenOnly[i] && portErrorState[i] == CAN_ERROR_ACTIVE)
                    classicFormErrorPorts.push_back(i);
                else {
                    erroredRxPorts.insert(i);
                    if (!portListenOnly[i])
                        sendErrorControlToPort(i, CAN_SIG_ERROR_FRAME, CAN_ERR_FORM, true, false);
                }
            }
        }
    }

    // Notify only compatible receivers with opt-in RX fault schedules
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (!isActiveWinner(i) && portActive[i] && portHasRxFaultSchedule[i]
                && !portInProtocolException[i] && erroredRxPorts.count(i) == 0
                && portErrorState[i] != CAN_BUS_OFF && isFormatCompatible(portCapability[i], fmt)
                && gate("port$o", i)->isConnected()) {
            auto fs = new CanSignal();
            fs->setSignalType(CAN_SIG_FRAME_START);
            fs->setFrameFormat(fmt);
            fs->setCanId(activeFrame->getCanId());
            fs->setNominalBitrate(activeFrame->getNominalBitrate());
            send(fs, "port$o", i);
        }
    }

    bps nomRate = activeFrame->getNominalBitrate() > bps(0) ? activeFrame->getNominalBitrate() : nominalBitrate;
    simtime_t nomBitTime = SimTime(1.0 / nomRate.get());
    simtime_t txTime = activeFrame->getFrameDuration() - activeFrame->getIfsDuration() - arbitrationWindow;
    if (txTime < SIMTIME_ZERO)
        txTime = SIMTIME_ZERO;

    const int txPort = activeWinnerPorts.front();
    const bool signalling = portErrorSignalling[txPort];

    CanFrameValidation wireValidation;
    std::vector<uint8_t> bits;
    if (activeFrame->getWireBitsArraySize() != 0) {
        bits.resize(activeFrame->getWireBitsArraySize());
        for (size_t i = 0; i < bits.size(); ++i)
            bits[i] = activeFrame->getWireBits(i);
        const auto packet = check_and_cast<Packet *>(activeFrame->getEncapsulatedPacket());
        wireValidation = CanBitTiming::validateFrameBitstream(*packet->peekAtFront<CanFrameHeader>(), bits);
        activeFrame->setWireBitsArraySize(0);
    }
    if (wireValidation.recessiveResXl) {
        // resXL is in the nominal-rate header. Only receivers interpret this
        // reserved field; the transmitter still monitors ACK as usual.
        const auto delay = (wireValidation.bitIndex + 1) * nomBitTime - arbitrationWindow;
        scheduleAfter(std::max(SIMTIME_ZERO, delay), resXlErrorTimer);
    }

    if (!classicFormErrorPorts.empty()) {
        // FDF is at raw bit 14 (FBFF/XL) or 33 (FEFF) from SOF
        auto pkt = check_and_cast<Packet *>(activeFrame->getEncapsulatedPacket());
        const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
        auto arbBits = CanBitTiming::buildArbitrationBits(CanArbitrationKey::fromHeader(*hdr));
        size_t fdfRawIdx = (fmt == CAN_FEFF) ? 33 : 14;
        std::vector<uint8_t> prefix;
        prefix.push_back(0); // SOF
        prefix.insert(prefix.end(), arbBits.begin(), arbBits.begin() + fdfRawIdx);
        auto stuffed = CanBitTiming::applyDynamicStuffing(prefix);
        int fdfOnWireIdx = static_cast<int>(stuffed.size()) - 1;
        // FD detects XLF, one bit after FDF. A Classical controller detects FDF.
        if (std::none_of(classicFormErrorPorts.begin(), classicFormErrorPorts.end(),
                         [this](int port) { return portCapability[port] == 0; }))
            ++fdfOnWireIdx;
        simtime_t fdfDelay = (fdfOnWireIdx + 1) * nomBitTime - arbitrationWindow;
        if (fdfDelay < SIMTIME_ZERO)
            fdfDelay = SIMTIME_ZERO;
        if (!hasCollisionMismatch || fdfDelay < collisionDelay) {
            pendingErrorType = CAN_ERR_FORM;
            pendingErrorDetectorPorts = classicFormErrorPorts;
            pendingErrorActiveFlag = true;
            scheduleAfter(fdfDelay, errorAbortTimer);
            return;
        }
    }

    // Apply optional receiver sampling and analytical timing checks.
    if (enablePropagationDelay || anyBitTimingCheckEnabled || timeAck) {
        const auto& txCfg = portTiming[txPort];
        auto pkt = check_and_cast<Packet *>(activeFrame->getEncapsulatedPacket());
        const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
        bps txNom = activeFrame->getNominalBitrate() > bps(0) ? activeFrame->getNominalBitrate() : nomRate;
        bps txData = getDataPhaseBitrate(activeFrame, *hdr);
        bool hasDataSwitch = (fmt == CAN_XL) || ((fmt == CAN_FBFF || fmt == CAN_FEFF) && hdr->getBrs());
        const bool injectedErrorAffectsSampling = activeFrame->getBitErrorInjected() &&
            (signalling || !activeFrame->getLocalFaultOnly());
        const bool sampleFrame = (enableNominalSampling || timeAck) && !hasCollisionMismatch &&
            !bits.empty() && wireValidation.errorType == CAN_ERR_NONE && !injectedErrorAffectsSampling;

        CanFrameBitstream samplingBitstream;
        std::vector<int> timingFailPorts;
        CanErrorType timingErrType = CAN_ERR_BIT;
        simtime_t timingErrDelay = SimTime(1.0 / txNom.get());

        for (int i = 0; i < (int)portActive.size(); ++i) {
            if (isActiveWinner(i) || !portActive[i] || portInProtocolException[i]
                    || erroredRxPorts.count(i) > 0 || portErrorState[i] == CAN_BUS_OFF
                    || !isFormatCompatible(portCapability[i], fmt) || !gate("port$o", i)->isConnected()) {
                continue;
            }
            const auto& rxCfg = portTiming[i];
            const bool sampleReceiver = sampleFrame && (rxCfg.checkEnabled || timeAck);
            bool failed = false;
            CanErrorType errT = CAN_ERR_BIT;
            simtime_t errD = SimTime(1.0 / txNom.get());

            if (sampleReceiver) {
                if (samplingBitstream.bits.empty()) {
                    samplingBitstream = CanBitTiming::buildFrameBitstream(*hdr, extractPayloadBytes(pkt, *hdr), true);
                    if (samplingBitstream.fdRateSwitch && !activeFrame->getSampleAlignedBrs())
                        throw cRuntimeError("CAN FD receiver sampling requires sample-aligned BRS");
                    const int trailerBits = fmt == CAN_XL ? 16 : 13; // includes intermission
                    const auto exactDuration = getBitOffset(*activeFrame, samplingBitstream,
                        static_cast<int>(bits.size()) + trailerBits, txNom, txData);
                    if (bits.size() != samplingBitstream.bits.size() ||
                        std::abs((activeFrame->getFrameDuration() - exactDuration).raw()) > 1)
                        throw cRuntimeError("CAN receiver sampling requires exact frame timing");
                    samplingBitstream.bits = bits;
                }
                if (1LL + rxCfg.propSeg + rxCfg.phaseSeg1 + rxCfg.phaseSeg2 != rxCfg.timeQuanta ||
                    rxCfg.propSeg < 0 || rxCfg.phaseSeg1 < rxCfg.sjw)
                    throw cRuntimeError("Invalid segment lengths for CAN nominal sampling");
                static const simsignal_t sampleSignal = registerSignal("canReceiverSample");
                static const simsignal_t correctionSignal = registerSignal("canReceiverResync");
                static const simsignal_t sampleTimeSignal = registerSignal("canReceiverSampleTime");
                std::function<void(int, int, int, simtime_t)> observer;
                if (hasListeners(sampleSignal) || hasListeners(correctionSignal) || hasListeners(sampleTimeSignal)) {
                    observer = [this, i](int, int level, int correction, simtime_t sampleTime) {
                        if (hasListeners(sampleSignal))
                            emit(sampleSignal, 2L * i + level);
                        if (hasListeners(sampleTimeSignal))
                            emit(sampleTimeSignal, sampleTime);
                        if (correction != 0 && hasListeners(correctionSignal))
                            emit(correctionSignal, static_cast<long>(correction));
                    };
                }
                const auto received = CanBitTiming::sampleFrame(*hdr, samplingBitstream, txNom, txData,
                    activeFrame->getNominalSamplePoint(), activeFrame->getFdDataSamplePoint(),
                    {rxCfg.nominalBitrate, fmt == CAN_XL ? rxCfg.xlDataBitrate : rxCfg.fdDataBitrate,
                        rxCfg.timeQuanta, rxCfg.phaseSeg2, rxCfg.sjw, rxCfg.fdDataSamplePoint}, observer);
                if (received.validation.recessiveResXl &&
                    (portProtocolExceptionHandling[i] || portRestrictedOperation[i] || !portErrorSignalling[i])) {
                    startPortIntegration(i);
                    continue;
                }
                failed = received.validation.errorType != CAN_ERR_NONE;
                errT = received.validation.errorType;
                const double propagation = (enablePropagationDelay || timeAck) && propagationSpeed > 0.0 ?
                    getPairPropagationDistance(txPort, i) / propagationSpeed : 0.0;
                const auto oneWay = SimTime(propagation);
                errD = received.errorFlagOffset + oneWay;
                if (!failed && timeAck) {
                    // Store the interval at its source so every observer can apply its own propagation delay.
                    const auto start = simTime() - arbitrationWindow + received.ackStartOffset + oneWay;
                    const auto quantum = SimTime(1.0 / (rxCfg.nominalBitrate.get() * rxCfg.timeQuanta));
                    ackPulses[i] = {start, start + quantum * rxCfg.timeQuanta};
                    static const simsignal_t ackPulseSignal = registerSignal("canAckPulseScheduled");
                    if (hasListeners(ackPulseSignal)) {
                        CanAckPulse details(start, ackPulses[i].end);
                        emit(ackPulseSignal, static_cast<long>(i), &details);
                    }
                }
            }
            else if (rxCfg.checkEnabled && rxCfg.nominalBitrate != txNom) {
                failed = true;
                errT = CAN_ERR_FORM;
                errD = SimTime(1.0 / txNom.get());
            }
            else if (rxCfg.checkEnabled && hasDataSwitch) {
                bps rxData = (fmt == CAN_XL) ? rxCfg.xlDataBitrate : rxCfg.fdDataBitrate;
                if (rxData != txData) {
                    failed = true;
                    errT = CAN_ERR_FORM;
                    auto payload = extractPayloadBytes(pkt, *hdr);
                    auto bs = CanBitTiming::buildFrameBitstream(*hdr, payload, true);
                    errD = getBitOffset(*activeFrame, bs, bs.dataPhaseStart, txNom, txData);
                }
            }

            if (!failed && enablePropagationDelay) {
                double dist = getPairPropagationDistance(txPort, i);
                double roundTrip = propagationSpeed > 0.0 ? (2.0 * dist / propagationSpeed) : 0.0;
                int effPropSeg = rxCfg.checkEnabled ? rxCfg.propSeg : (txCfg.checkEnabled ? txCfg.propSeg : 5);
                int effTq = rxCfg.checkEnabled ? rxCfg.timeQuanta : (txCfg.checkEnabled ? txCfg.timeQuanta : 16);
                double propBudget = static_cast<double>(effPropSeg) / (txNom.get() * effTq);
                if (roundTrip > propBudget) {
                    failed = true;
                    errT = CAN_ERR_BIT;
                    errD = SimTime(1.0 / txNom.get());
                }
            }

            if (!failed && !sampleReceiver && (txCfg.checkEnabled || rxCfg.checkEnabled)) {
                const auto txCheck = txCfg.checkEnabled ? txCfg : PortTimingConfig{};
                const auto rxCheck = rxCfg.checkEnabled ? rxCfg : PortTimingConfig{};
                double totalTol = txCheck.oscillatorTolerance + rxCheck.oscillatorTolerance;
                int effSjw = std::min(txCheck.sjw, rxCheck.sjw);
                int effTq = std::max(txCheck.timeQuanta, rxCheck.timeQuanta);
                if (totalTol > 0.0 && 10.0 * totalTol * effTq > static_cast<double>(effSjw)) {
                    failed = true;
                    errT = CAN_ERR_BIT;
                    errD = std::min(txTime / 2, SimTime(10.0 / txNom.get()));
                }
            }

            if (failed) {
                if (sampleFrame && errD > txTime + arbitrationWindow) {
                    // This receiver cannot acknowledge before the frame finishes.
                    erroredRxPorts.insert(i);
                }
                else if (portListenOnly[i] || portRestrictedOperation[i] || !portErrorSignalling[i]) {
                    erroredRxPorts.insert(i);
                    if (!portListenOnly[i])
                        startPortIntegration(i);
                }
                else if (portErrorState[i] == CAN_ERROR_ACTIVE) {
                    if (timingFailPorts.empty() || errD < timingErrDelay) {
                        timingErrDelay = errD;
                        timingErrType = errT;
                        if (sampleFrame)
                            timingFailPorts.clear();
                    }
                    if (!sampleFrame || errD == timingErrDelay)
                        timingFailPorts.push_back(i);
                }
                else {
                    erroredRxPorts.insert(i);
                    sendErrorControlToPort(i, CAN_SIG_ERROR_FRAME, errT, true, false);
                }
            }
        }

        if (!timingFailPorts.empty()) {
            simtime_t adjDelay = std::max(SIMTIME_ZERO, timingErrDelay - arbitrationWindow);
            if (!hasCollisionMismatch || adjDelay < collisionDelay) {
                pendingErrorType = timingErrType;
                pendingErrorDetectorPorts = timingFailPorts;
                pendingErrorActiveFlag = true;
                scheduleAfter(adjDelay, errorAbortTimer);
                return;
            }
        }
    }

    const bool detectedWireError = wireValidation.errorType != CAN_ERR_NONE && !wireValidation.recessiveResXl;
    if (detectedWireError) {
        static const simsignal_t wireErrorSignal = registerSignal("canWireValidationError");
        if (hasListeners(wireErrorSignal))
            emit(wireErrorSignal, static_cast<long>(wireValidation.errorType));
    }
    const bool injectedError = activeFrame->getBitErrorInjected();
    if (!signalling && (hasCollisionMismatch || detectedWireError ||
                        (injectedError && !activeFrame->getLocalFaultOnly() && activeFrame->getErrorType() != CAN_ERR_ACK))) {
        // In the XL-only network, receivers re-integrate and withhold ACK.
        // The transmitter retains the frame and samples the ACK slot.
        for (size_t port = 0; port < portActive.size(); ++port)
            if (portActive[port] && !isActiveWinner(port))
                startPortIntegration(port);
    }

    if (signalling && hasCollisionMismatch) {
        scheduleAfter(collisionDelay, errorAbortTimer);
    }
    else if (signalling && (injectedError || detectedWireError)) {
        CanErrorType errType = detectedWireError ? wireValidation.errorType :
            activeFrame->getErrorType() != CAN_ERR_NONE ? activeFrame->getErrorType() : CAN_ERR_BIT;
        pendingErrorType = errType;
        bool isLocal = activeFrame->getLocalFaultOnly();
        pendingErrorDetectorPorts = activeWinnerPorts;
        if (!isLocal) {
            for (int i = 0; i < (int)portActive.size(); ++i) {
                if (!isActiveWinner(i) && portActive[i] && !portInProtocolException[i]
                        && erroredRxPorts.count(i) == 0 && portErrorState[i] != CAN_BUS_OFF
                        && isFormatCompatible(portCapability[i], fmt) && gate("port$o", i)->isConnected()) {
                    pendingErrorDetectorPorts.push_back(i);
                }
            }
        }
        else if (activeWinnerPorts.size() == 1 && portErrorState[activeWinnerPorts[0]] == CAN_ERROR_PASSIVE) {
            pendingErrorActiveFlag = false;
        }

        simtime_t abortDelay;
        int bitPos = detectedWireError ? wireValidation.bitIndex : activeFrame->getErrorBitPosition();
        if (errType == CAN_ERR_ACK) {
            abortDelay = std::max(SIMTIME_ZERO, txTime - 8 * nomBitTime);
        }
        else if (errType == CAN_ERR_CRC) {
            const int remainingBits = fmt == CAN_FBFF || fmt == CAN_FEFF ? 6 : 7;
            abortDelay = std::max(SIMTIME_ZERO, txTime - remainingBits * nomBitTime);
        }
        else if (bitPos >= 0) {
            auto pkt = check_and_cast<Packet *>(activeFrame->getEncapsulatedPacket());
            const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
            auto bs = CanBitTiming::buildFrameBitstream(*hdr, extractPayloadBytes(pkt, *hdr), true);
            int clampedPos = std::min(bitPos, static_cast<int>(bs.bits.size()));
            bps dataRate = getDataPhaseBitrate(activeFrame, *hdr);
            abortDelay = getBitOffset(*activeFrame, bs, clampedPos + 1, nomRate, dataRate) - arbitrationWindow;
            simtime_t maxAbort = std::max(SIMTIME_ZERO, txTime - 9 * nomBitTime);
            abortDelay = std::min(std::max(SIMTIME_ZERO, abortDelay), maxAbort);
        }
        else if (errType == CAN_ERR_FORM) {
            abortDelay = std::max(SIMTIME_ZERO, txTime - 10 * nomBitTime);
        }
        else {
            abortDelay = txTime / 2;
        }
        scheduleAfter(abortDelay, errorAbortTimer);
    }
    else {
        // End of ACK slot. The next bit is the ACK delimiter.
        simtime_t ackDelay = txTime - 8 * nomBitTime;
        if (ackDelay < SIMTIME_ZERO)
            ackDelay = SIMTIME_ZERO;
        if (timeAck) {
            for (int port : activeWinnerPorts) {
                const auto& txCfg = portTiming[port];
                if (txCfg.phaseSeg2 <= 0 || txCfg.phaseSeg2 >= txCfg.timeQuanta)
                    throw cRuntimeError("Invalid transmitter segment lengths for CAN ACK sampling");
                const auto phaseSeg2 = SimTime(static_cast<double>(txCfg.phaseSeg2) / (nomRate.get() * txCfg.timeQuanta));
                if (phaseSeg2 <= SIMTIME_ZERO)
                    throw cRuntimeError("Simulation time resolution is too coarse for CAN ACK sampling");
                ackObservations.push_back({port, simTime() + std::max(SIMTIME_ZERO, ackDelay - phaseSeg2), 0, 0, {}});
            }
            scheduleNextAckSample();
            sampleReceiverTrailer = enableReceiverTrailerSampling && activeWinnerPorts.size() == 1;
        }
        scheduleAfter(ackDelay, ackSlotTimer);
        scheduleAfter(txTime, frameEndTimer);
        if (sampleReceiverTrailer && fmt == CAN_XL)
            scheduleXlAckValidation(frameEndTimer->getArrivalTime());
    }
}

void CanBus::handleRecessiveResXl()
{
    ASSERT(activeFrame != nullptr && activeFrame->getFrameFormat() == CAN_XL);
    for (int port = 0; port < (int)portActive.size(); ++port) {
        if (isActiveWinner(port) || !portActive[port] || portErrorState[port] == CAN_BUS_OFF ||
            portInProtocolException[port] || erroredRxPorts.count(port) != 0 ||
            !isFormatCompatible(portCapability[port], CAN_XL) || !gate("port$o", port)->isConnected())
            continue;

        erroredRxPorts.insert(port);
        if (portProtocolExceptionHandling[port] || portRestrictedOperation[port] || !portErrorSignalling[port])
            startPortIntegration(port);
        else if (!portListenOnly[port])
            sendErrorControlToPort(port, CAN_SIG_RX_ERROR_IND, CAN_ERR_FORM, true, false);
    }
}

bool CanBus::isAckDominantAt(simtime_t time, int observer, bool reportContributors)
{
    static const simsignal_t contributorSignal = registerSignal("canAckContributor");
    const bool report = reportContributors && hasListeners(contributorSignal);
    bool acknowledged = false;
    for (int i = 0; i < (int)ackPulses.size(); ++i) {
        const auto& pulse = ackPulses[i];
        if (pulse.start == pulse.end || !isEligibleAckReceiver(i))
            continue;
        const auto delay = i == observer ? SIMTIME_ZERO :
            SimTime(getPairPropagationDistance(i, observer) / propagationSpeed);
        if (pulse.start <= time - delay && time - delay < pulse.end) {
            if (!report)
                return true;
            acknowledged = true;
            emit(contributorSignal, static_cast<long>(i));
        }
    }
    return acknowledged;
}

void CanBus::scheduleNextAckSample()
{
    auto next = SimTime::getMaxTime();
    for (const auto& observation : ackObservations)
        if (!observation.result && isActiveWinner(observation.port))
            next = std::min(next, observation.sampleTime);
    if (next != SimTime::getMaxTime())
        scheduleAt(next, ackSampleTimer);
}

void CanBus::handleAckSample()
{
    ASSERT(activeFrame != nullptr);
    const auto fmt = activeFrame->getFrameFormat();
    const auto bitTime = SimTime(1.0 / activeFrame->getNominalBitrate().get());
    for (auto& observation : ackObservations) {
        const int port = observation.port;
        if (observation.result || !isActiveWinner(port) || observation.sampleTime != simTime())
            continue;

        const bool dominant = isAckDominantAt(simTime(), port, true);
        // Encode the observing port and sampled level without changing the decision.
        static const simsignal_t ackSampleSignal = registerSignal("canAckSample");
        if (hasListeners(ackSampleSignal))
            emit(ackSampleSignal, 2L * port + (dominant ? 1L : 0L));
        if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
            // FD accepts a second recessive CRC delimiter bit and two
            // dominant ACK bits before the recessive ACK delimiter.
            if (dominant) {
                if (++observation.dominantSamples > 2)
                    observation.result = CAN_ERR_BIT;
            }
            else if (observation.dominantSamples > 0)
                observation.result = CAN_ERR_NONE;
            else if (observation.sampleIndex == 1)
                observation.result = CAN_ERR_ACK;
        }
        else if (observation.sampleIndex == 1)
            observation.result = dominant ? CAN_ERR_BIT : CAN_ERR_NONE;
        else if (!dominant)
            observation.result = CAN_ERR_ACK;
        else if (fmt != CAN_XL || !portErrorSignalling[port])
            observation.result = CAN_ERR_NONE;

        if (!observation.result) {
            ++observation.sampleIndex;
            observation.sampleTime += bitTime;
        }
    }
    scheduleNextAckSample();
}

bool CanBus::handleTimedAckDecisions(bps rate, simtime_t bitTime)
{
    std::vector<int> failed;
    std::vector<int> missingAck;
    bool activeFlag = false;
    bool pending = false;
    int extraBits = 0;
    for (const auto& observation : ackObservations) {
        const int port = observation.port;
        if (!isActiveWinner(port))
            continue;
        if (!observation.result)
            pending = true;
        else if (*observation.result != CAN_ERR_NONE) {
            failed.push_back(port);
            if (*observation.result == CAN_ERR_ACK)
                missingAck.push_back(port);
            activeFlag |= portErrorSignalling[port] && portErrorState[port] == CAN_ERROR_ACTIVE;
        }
        else
            extraBits = std::max(extraBits, observation.sampleIndex - 1);
    }

    const bool allFailed = failed.size() == activeWinnerPorts.size();
    if (allFailed && failed.size() == missingAck.size()) {
        finishUnacknowledgedFrame(bitTime);
        return false;
    }
    if (activeFlag || allFailed) {
        abortTimedTransmission(rate, activeFlag, failed, missingAck);
        return false;
    }

    // A recessive error flag, or an XL failure with signalling disabled,
    // leaves other transmitters free to complete the shared frame.
    for (int port : failed) {
        const bool ackError = std::find(missingAck.begin(), missingAck.end(), port) != missingAck.end();
        retireTransmitter(port, ackError ? CAN_ERR_ACK : CAN_ERR_BIT);
    }
    if (pending) {
        scheduleAfter(bitTime, ackSlotTimer);
        return false;
    }
    if (extraBits > 0)
        rescheduleAt(frameEndTimer->getArrivalTime() + extraBits * bitTime, frameEndTimer);
    return true;
}

void CanBus::scheduleNextTransmitterBitError()
{
    while (!pendingTransmitterBitErrors.empty() && !isActiveWinner(pendingTransmitterBitErrors.begin()->second))
        pendingTransmitterBitErrors.erase(pendingTransmitterBitErrors.begin());
    if (!pendingTransmitterBitErrors.empty())
        scheduleAt(pendingTransmitterBitErrors.begin()->first, transmitterBitErrorTimer);
}

void CanBus::handleTransmitterBitError()
{
    ASSERT(activeFrame != nullptr);
    std::vector<int> detectors;
    bool activeFlag = false;
    const auto next = pendingTransmitterBitErrors.upper_bound(simTime());
    for (auto it = pendingTransmitterBitErrors.begin(); it != next; ++it) {
        const int port = it->second;
        if (isActiveWinner(port) && portErrorSignalling[port]) {
            detectors.push_back(port);
            activeFlag |= portErrorState[port] == CAN_ERROR_ACTIVE;
        }
    }
    pendingTransmitterBitErrors.erase(pendingTransmitterBitErrors.begin(), next);

    if (activeFlag || detectors.size() == activeWinnerPorts.size()) {
        abortTimedTransmission(activeFrame->getNominalBitrate(), activeFlag, detectors);
        return;
    }
    for (int port : detectors)
        retireTransmitter(port, CAN_ERR_BIT);
    scheduleNextTransmitterBitError();
}

void CanBus::retireTransmitter(int port, CanErrorType errorType)
{
    sendErrorControlToPort(port, errorType == CAN_ERR_ACK ? CAN_SIG_ACK_ERROR : CAN_SIG_ERROR_FRAME,
        errorType, true, false);
    activeWinnerPorts.erase(std::find(activeWinnerPorts.begin(), activeWinnerPorts.end(), port));
    erroredRxPorts.insert(port);
    failedTransmitterPorts.insert(port);
}

void CanBus::abortTimedTransmission(bps rate, bool activeFlag, const std::vector<int>& detectors,
    const std::vector<int>& ackErrors)
{
    cancelEvent(ackSampleTimer);
    cancelEvent(ackSlotTimer);
    cancelEvent(frameEndTimer);
    cancelEvent(receiveValidTimer);
    cancelEvent(errorAbortTimer);
    cancelEvent(transmitterBitErrorTimer);
    cancelEvent(resXlErrorTimer);
    cancelPendingArbLostTimers();
    cancelReceiverTrailerEvents();
    startErrorOrOverload(false, activeFlag, rate, CAN_ERR_BIT, detectors, false, false, ackErrors);
    delete activeFrame;
    activeFrame = nullptr;
    activeWinnerPorts.clear();
    erroredRxPorts.clear();
}

void CanBus::handleAckSlot()
{
    ASSERT(activeFrame != nullptr);
    bps rate = activeFrame->getNominalBitrate() > bps(0) ? activeFrame->getNominalBitrate() : nominalBitrate;
    simtime_t bitTime = SimTime(1.0 / rate.get());
    if (!ackObservations.empty()) {
        if (!handleTimedAckDecisions(rate, bitTime))
            return;
    }
    else if ((activeFrame->getBitErrorInjected() && activeFrame->getErrorType() == CAN_ERR_ACK) ||
             !hasEligibleAckReceiver()) {
        finishUnacknowledgedFrame(bitTime);
        return;
    }

    const bool signalling = portErrorSignalling[activeWinnerPorts.front()];
    const auto eofEnd = frameEndTimer->getArrivalTime();
    if (signalling && activeFrame->getDominantPenultimateEofBit()) {
        pendingErrorType = CAN_ERR_BIT;
        pendingErrorDetectorPorts = activeWinnerPorts;
        pendingErrorActiveFlag = portErrorState[activeWinnerPorts.front()] == CAN_ERROR_ACTIVE;
        scheduleAt(eofEnd - bitTime, errorAbortTimer);
    }
    if (sampleReceiverTrailer)
        scheduleReceiverTrailer(true, eofEnd, bitTime);
    else if (signalling)
        scheduleAt(eofEnd - bitTime, receiveValidTimer);
    else
        deliverDataFrame();
}

void CanBus::finishUnacknowledgedFrame(simtime_t bitTime)
{
    const bool timed = !ackObservations.empty();
    const bool signalling = timed ?
        std::any_of(activeWinnerPorts.begin(), activeWinnerPorts.end(), [this](int port) { return portErrorSignalling[port]; }) :
        portErrorSignalling[activeWinnerPorts.front()];
    if (sampleReceiverTrailer && !signalling)
        scheduleReceiverTrailer(false, simTime() + 6 * bitTime, bitTime);
    cancelEvent(ackSampleTimer);
    cancelEvent(frameEndTimer);
    cancelEvent(resXlErrorTimer);
    cancelEvent(transmitterBitErrorTimer);
    bool activeFlag = false;
    for (int port : activeWinnerPorts)
        activeFlag |= (timed ? portErrorSignalling[port] : signalling) && portErrorState[port] == CAN_ERROR_ACTIVE;
    for (int port : activeWinnerPorts)
        sendErrorControlToPort(port, CAN_SIG_ACK_ERROR, CAN_ERR_ACK, true, activeFlag,
            false, activeFlag && portErrorState[port] == CAN_ERROR_PASSIVE);
    setPhase(BusPhase::ERROR_OVERLOAD);
    currentErrorIsOverload = false;
    delete activeFrame;
    activeFrame = nullptr;
    activeWinnerPorts.clear();
    erroredRxPorts.clear();
    errorFlagStartTime = simTime();
    errorDominantEndTime = simTime() + (activeFlag ? 6 * bitTime : SIMTIME_ZERO);
    // With error signalling disabled, finish ACK delimiter and the five-bit EOF.
    recessiveBitsAtIntermissionEnd = signalling ? 11 : 9;
    scheduleAfter((signalling ? 14 : 6) * bitTime, errorEndTimer);
}

void CanBus::scheduleXlAckValidation(simtime_t eofEnd)
{
    // Frame validity at a receiver with error signalling disabled depends on
    // its local ACK sample, which can occur before the transmitter's decision.
    for (int port = 0; port < (int)ackPulses.size(); ++port) {
        const auto& pulse = ackPulses[port];
        if (portErrorSignalling[port] || pulse.start == pulse.end ||
            erroredRxPorts.count(port) || portInProtocolException[port])
            continue;
        const auto& timing = portTiming[port];
        const auto phaseSeg2 = ((pulse.end - pulse.start) / timing.timeQuanta) * timing.phaseSeg2;
        const bool dominant = isAckDominantAt(pulse.end - phaseSeg2, port);
        static const simsignal_t sampleSignal = registerSignal("canReceiverXlAckSample");
        emit(sampleSignal, 2L * port + (dominant ? 1L : 0L));
        if (dominant)
            scheduleReceiverTrailerEvent(port, ReceiverTrailerAction::DELIVER, pulse.end, eofEnd);
    }
}

void CanBus::scheduleReceiverTrailer(bool acknowledged, simtime_t eofEnd, simtime_t nominalBitTime)
{
    const int tx = activeWinnerPorts.front();
    const auto fmt = activeFrame->getFrameFormat();
    const bool fd = fmt == CAN_FBFF || fmt == CAN_FEFF;
    const int eofBits = acknowledged ? 7 : 5;
    const bool globalFault = !activeFrame->getLocalFaultOnly();
    for (int port = 0; port < (int)ackPulses.size(); ++port) {
        const auto& pulse = ackPulses[port];
        const bool signalling = portErrorSignalling[port];
        if (pulse.start == pulse.end || erroredRxPorts.count(port) || portInProtocolException[port] ||
            (signalling && !acknowledged))
            continue;

        const auto period = pulse.end - pulse.start;
        const auto& timing = portTiming[port];
        const auto phaseSeg2 = (period / timing.timeQuanta) * timing.phaseSeg2;
        const auto propagation = SimTime(getPairPropagationDistance(tx, port) / propagationSpeed);
        simtime_t bitEnd = pulse.start;
        auto readAck = [&]() {
            bitEnd += period;
            return isAckDominantAt(bitEnd - phaseSeg2, port);
        };
        auto fail = [&]() {
            const auto action = !signalling || portRestrictedOperation[port] ?
                ReceiverTrailerAction::PROTOCOL_EXCEPTION : ReceiverTrailerAction::FORM_ERROR;
            scheduleReceiverTrailerEvent(port, action, bitEnd, eofEnd);
        };

        bool dominant = readAck();
        if (fd) {
            if (!dominant)
                dominant = readAck(); // a second recessive CRC delimiter bit
            if (!dominant)
                continue;
            dominant = readAck();
            if (dominant)
                dominant = readAck(); // a second dominant ACK bit
        }
        else
            dominant = readAck();
        // Trailer sampling is computed ahead of the scheduled receiver action.
        static const simsignal_t delimiterSignal = registerSignal("canReceiverAckDelimiter");
        if (hasListeners(delimiterSignal))
            emit(delimiterSignal, 2L * port + (dominant ? 1L : 0L));
        if (dominant) {
            fail();
            continue;
        }

        // The sender's injected bit and every receiver's ACK pulse propagate independently.
        for (int remaining = eofBits; remaining > 0; --remaining) {
            bitEnd += period;
            const auto sample = bitEnd - phaseSeg2;
            const auto senderTime = sample - propagation;
            const bool finalBit = senderTime >= eofEnd - nominalBitTime && senderTime < eofEnd;
            const bool penultimateBit = senderTime >= eofEnd - 2 * nominalBitTime && senderTime < eofEnd - nominalBitTime;
            const bool fault = globalFault && ((finalBit && activeFrame->getDominantFinalEofBit()) ||
                (penultimateBit && activeFrame->getDominantPenultimateEofBit()));
            if (fault) {
                static const simsignal_t faultSignal = registerSignal("canReceiverEofFault");
                emit(faultSignal, 2L * port + (finalBit ? 1L : 0L));
            }
            if (fault || isAckDominantAt(sample, port)) {
                if (remaining > 1 || !signalling)
                    fail();
                else {
                    const auto action = portRestrictedOperation[port] ?
                        ReceiverTrailerAction::PROTOCOL_EXCEPTION : ReceiverTrailerAction::OVERLOAD;
                    scheduleReceiverTrailerEvent(port, action, std::max(bitEnd, eofEnd), eofEnd);
                }
                break;
            }
            if (signalling && remaining == 2)
                scheduleReceiverTrailerEvent(port, ReceiverTrailerAction::DELIVER, bitEnd, eofEnd);
        }
    }
}

void CanBus::scheduleReceiverTrailerEvent(int port, ReceiverTrailerAction action, simtime_t at, simtime_t eofEnd)
{
    const auto eventTime = std::max(simTime(), at);
    auto timer = new cMessage("canReceiverTrailer");
    // Let the sender enter intermission (or begin an error flag) at the same time first.
    timer->setSchedulingPriority(1);
    CanSignal *copy = nullptr;
    if (action == ReceiverTrailerAction::DELIVER) {
        copy = activeFrame->dup();
        copy->setSignalType(CAN_SIG_DATA_FRAME);
        copy->setRemainingFrameDuration(std::max(SIMTIME_ZERO, eofEnd - eventTime));
    }
    receiverTrailerEvents.emplace(timer, ReceiverTrailerEvent{
        action, port, activeFrame->getId(), activeFrame->getNominalBitrate(), copy, copy != nullptr});
    scheduleAt(eventTime, timer);
}

void CanBus::handleReceiverTrailerEvent(cMessage *timer, const ReceiverTrailerEvent& event)
{
    delete timer;
    const int port = event.port;
    const bool currentFrame = activeFrame && activeFrame->getId() == event.frameId;
    if (!portActive[port] || portErrorState[port] == CAN_BUS_OFF || portInProtocolException[port] ||
        (currentFrame && erroredRxPorts.count(port)) || !gate("port$o", port)->isConnected()) {
        delete event.delivery;
        return;
    }

    switch (event.action) {
        case ReceiverTrailerAction::DELIVER:
            if (event.reportDelivery) {
                emit(packetReceivedSignal, event.delivery);
                for (auto& [pendingTimer, pending] : receiverTrailerEvents)
                    if (pending.frameId == event.frameId)
                        pending.reportDelivery = false;
            }
            send(event.delivery, "port$o", port);
            return;

        case ReceiverTrailerAction::PROTOCOL_EXCEPTION:
            if (!portListenOnly[port]) {
                startPortIntegration(port);
                armIdleRecessiveTimerIfNeeded();
            }
            return;

        case ReceiverTrailerAction::FORM_ERROR:
            if (portListenOnly[port] || (!currentFrame && lastFinishedFrameId != event.frameId))
                return;
            if (currentFrame && portErrorState[port] == CAN_ERROR_PASSIVE) {
                erroredRxPorts.insert(port);
                sendErrorControlToPort(port, CAN_SIG_ERROR_FRAME, CAN_ERR_FORM, true, false);
                return;
            }
            break;

        case ReceiverTrailerAction::OVERLOAD:
            if (portListenOnly[port] || lastFinishedFrameId != event.frameId)
                return;
            if (portRestrictedOperation[port] || !portErrorSignalling[port]) {
                startPortIntegration(port);
                armIdleRecessiveTimerIfNeeded();
                return;
            }
            static const simsignal_t overloadSignal = registerSignal("canReceiverOverload");
            emit(overloadSignal, static_cast<long>(port));
            if (phase == BusPhase::ERROR_OVERLOAD && !currentErrorIsOverload) {
                setPhase(BusPhase::ERROR_OVERLOAD);
                currentErrorIsOverload = true;
                broadcastControl(CAN_SIG_OVERLOAD_FRAME);
            }
            break;
    }

    if (!currentFrame && activeFrame != nullptr)
        return;
    const bool overload = event.action == ReceiverTrailerAction::OVERLOAD;
    if (!overload && portErrorState[port] != CAN_ERROR_ACTIVE)
        return;
    auto signal = new CanSignal();
    signal->setSignalType(overload ? CAN_SIG_OVERLOAD_FRAME : CAN_SIG_ERROR_FRAME);
    signal->setErrorType(overload ? CAN_ERR_NONE : CAN_ERR_FORM);
    signal->setNominalBitrate(event.rate);
    signal->setActiveErrorFlag(true);
    handleErrorOrOverloadSignal(port, signal);
}

void CanBus::cancelReceiverTrailerEvents(int port)
{
    for (auto it = receiverTrailerEvents.begin(); it != receiverTrailerEvents.end(); ) {
        const auto& event = it->second;
        const bool remove = port < 0 ? activeFrame && event.frameId == activeFrame->getId() : event.port == port;
        if (remove) {
            cancelAndDelete(it->first);
            delete event.delivery;
            it = receiverTrailerEvents.erase(it);
        }
        else
            ++it;
    }
}

void CanBus::deliverDataFrame()
{
    ASSERT(activeFrame != nullptr);
    emit(packetReceivedSignal, activeFrame);

    const CanFrameFormat fmt = activeFrame->getFrameFormat();

    // Deliver winning frame to all compatible, error-free active receiver ports (including listen-only)
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (!isActiveWinner(i)
                && erroredRxPorts.count(i) == 0
                && portActive[i]
                && !portInProtocolException[i]
                && portErrorState[i] != CAN_BUS_OFF
                && (portErrorSignalling[i] || fmt == CAN_XL)
                && isFormatCompatible(portCapability[i], fmt)
                && gate("port$o", i)->isConnected()) {
            auto copy = activeFrame->dup();
            copy->setSignalType(CAN_SIG_DATA_FRAME);
            copy->setRemainingFrameDuration(frameEndTimer->getArrivalTime() - simTime());
            send(copy, "port$o", i);
        }
    }
}

void CanBus::finishDataFrame()
{
    ASSERT(activeFrame != nullptr);
    lastFinishedFrameId = activeFrame->getId();
    cancelEvent(resXlErrorTimer);
    cancelEvent(transmitterBitErrorTimer);
    if (activeFrame->getDominantFinalEofBit() && portErrorSignalling[activeWinnerPorts.front()]) {
        // The receivers have validated the frame at the preceding bit and
        // treat the dominant EOF bit as overload. The transmitter retries.
        bool activeError = false;
        for (int port : activeWinnerPorts)
            activeError |= portErrorState[port] == CAN_ERROR_ACTIVE;
        setPhase(BusPhase::ERROR_OVERLOAD);
        currentErrorIsOverload = !activeFrame->getLocalFaultOnly() && !sampleReceiverTrailer;
        const simtime_t bitTime = SimTime(1.0 / activeFrame->getNominalBitrate().get());
        errorFlagStartTime = simTime();
        errorDominantEndTime = simTime() + ((currentErrorIsOverload || activeError) ? 6 * bitTime : SIMTIME_ZERO);
        scheduleAfter(14 * bitTime, errorEndTimer);
        for (size_t port = 0; port < portActive.size(); ++port) {
            if (isActiveWinner(port))
                sendErrorControlToPort(port, CAN_SIG_ERROR_FRAME, CAN_ERR_BIT, true, activeError);
            else if (currentErrorIsOverload && portActive[port] && portErrorState[port] != CAN_BUS_OFF &&
                     !portInProtocolException[port] && !portRestrictedOperation[port] && !portListenOnly[port])
                sendControlToPort(port, CAN_SIG_OVERLOAD_FRAME);
        }
    }
    else {
        for (int port : activeWinnerPorts) {
            sendControlToPort(port, CAN_SIG_TX_ACKED);
            if (sampleReceiverTrailer && !portErrorSignalling[port] &&
                (activeFrame->getDominantFinalEofBit() || activeFrame->getDominantPenultimateEofBit()))
                startPortIntegration(port);
        }
        startIfs(activeFrame->getIfsDuration());
    }
    delete activeFrame;
    activeFrame = nullptr;
    activeWinnerPorts.clear();
    erroredRxPorts.clear();
}

void CanBus::handleErrorOrOverloadSignal(int portIdx, CanSignal *sig)
{
    bool isOverload = (sig->getSignalType() == CAN_SIG_OVERLOAD_FRAME);
    bool activeFlag = sig->getActiveErrorFlag();
    CanErrorType errType = sig->getErrorType();
    bool duringArb = sig->getDuringArbitration();
    bool domAfterErr = sig->getDominantAfterErrorFlag();
    bps rate = sig->getNominalBitrate() > bps(0) ? sig->getNominalBitrate() : nominalBitrate;
    delete sig;

    if (!portActive[portIdx] || portErrorState[portIdx] == CAN_BUS_OFF)
        return;
    if (portListenOnly[portIdx] || portRestrictedOperation[portIdx] || !portErrorSignalling[portIdx]) {
        if (phase == BusPhase::DATA && !isOverload && !isActiveWinner(portIdx)) {
            erroredRxPorts.insert(portIdx);
            if (!portListenOnly[portIdx])
                startPortIntegration(portIdx);
        }
        return;
    }

    if (isOverload) {
        // ISO 11898-1:2024 Clause 6.6.21.3.2 distinguishes LLC-requested overload
        // frames from reactive overload frames. The model uses bus phase and
        // superposition to approximate those cases.
        if (phase == BusPhase::ERROR_OVERLOAD && currentErrorIsOverload) {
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
        if (phase != BusPhase::IFS || consecutiveOverloadCount >= 2)
            return;
        ++consecutiveOverloadCount;
        cancelEvent(ifsTimer);
        startErrorOrOverload(true, true, rate, CAN_ERR_NONE, { portIdx });
        return;
    }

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

    // Receiver Passive Error Flag (6 recessive bits) does NOT abort an ongoing transmission
    if (phase == BusPhase::DATA && !activeFlag && !isActiveWinner(portIdx)) {
        erroredRxPorts.insert(portIdx);
        return;
    }

    if (phase == BusPhase::DATA || phase == BusPhase::ARBITRATION) {
        cancelEvent(arbTimer);
        cancelEvent(ackSampleTimer);
        cancelEvent(ackSlotTimer);
        cancelEvent(frameEndTimer);
        cancelEvent(receiveValidTimer);
        cancelEvent(errorAbortTimer);
        cancelEvent(transmitterBitErrorTimer);
        cancelEvent(resXlErrorTimer);
        cancelPendingArbLostTimers();
        cancelReceiverTrailerEvents();
        clearPendingBids();
        startErrorOrOverload(false, activeFlag, rate, errType, { portIdx }, duringArb, domAfterErr);
        delete activeFrame;
        activeFrame = nullptr;
        activeWinnerPorts.clear();
        erroredRxPorts.clear();
        pendingErrorDetectorPorts.clear();
        pendingErrorType = CAN_ERR_NONE;
        return;
    }
    else if (phase == BusPhase::IFS) {
        cancelEvent(ifsTimer);
    }

    startErrorOrOverload(false, activeFlag, rate, errType, { portIdx }, duringArb, domAfterErr);
}

void CanBus::startErrorOrOverload(bool isOverload, bool activeFlag, bps bitrate, CanErrorType errorType,
    const std::vector<int>& detectors, bool duringArbitration, bool dominantAfterErrorFlag, const std::vector<int>& ackErrorPorts)
{
    setPhase(BusPhase::ERROR_OVERLOAD);
    currentErrorIsOverload = isOverload;
    recessiveBitsAtIntermissionEnd = 11;
    simtime_t bitTime = SimTime(1.0 / bitrate.get());
    errorFlagStartTime = simTime();
    errorDominantEndTime = simTime() + (activeFlag ? 6 * bitTime : SIMTIME_ZERO);
    // 6 flag bits (dominant if active, recessive if passive) + 8 recessive delimiter bits = 14 bits
    scheduleAfter(14 * bitTime, errorEndTimer);
    for (int i = 0; i < (int)portActive.size(); ++i) {
        if (!portActive[i] || portErrorState[i] == CAN_BUS_OFF || !gate("port$o", i)->isConnected())
            continue;
        if (!isOverload && activeFrame && failedTransmitterPorts.count(i))
            continue;
        if (!isOverload && portInProtocolException[i]) {
            sendControlToPort(i, CAN_SIG_BUS_BUSY);
            continue;
        }
        bool isDet = std::find(detectors.begin(), detectors.end(), i) != detectors.end();
        const bool ackError = std::find(ackErrorPorts.begin(), ackErrorPorts.end(), i) != ackErrorPorts.end();
        const auto signalType = isOverload ? CAN_SIG_OVERLOAD_FRAME : ackError ? CAN_SIG_ACK_ERROR : CAN_SIG_ERROR_FRAME;
        sendErrorControlToPort(i, signalType, ackError ? CAN_ERR_ACK : errorType, isDet, activeFlag,
            duringArbitration, dominantAfterErrorFlag || (ackError && activeFlag && portErrorState[i] == CAN_ERROR_PASSIVE));
    }
}

void CanBus::finishErrorOrOverload()
{
    simtime_t ifsDur = SimTime(3.0 / nominalBitrate.get());
    startIfs(ifsDur);
}

void CanBus::startIfs(simtime_t ifsDuration)
{
    setPhase(BusPhase::IFS);
    if (ifsDuration <= SIMTIME_ZERO)
        ifsDuration = SimTime(3.0 / nominalBitrate.get());
    scheduleAfter(ifsDuration, ifsTimer);
}

void CanBus::finishIfs()
{
    consecutiveOverloadCount = 0;
    setPhase(BusPhase::IDLE);
    auto recessiveTailStart = simTime() - SimTime(static_cast<double>(recessiveBitsAtIntermissionEnd) / nominalBitrate.get());
    for (size_t port = 0; port < portActive.size(); ++port)
        if (isIntegratingPort(port))
            portRecessiveSince[port] = std::max(portRecessiveSince[port], recessiveTailStart);
    notifyIntegratingPorts();
    broadcastControl(CAN_SIG_BUS_IDLE);
    armIdleRecessiveTimerIfNeeded();
}

} // namespace physicallayer
} // namespace inet
