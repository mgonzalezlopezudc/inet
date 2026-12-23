//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/mac/CanMac.h"

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanProtocol.h"
#include "inet/linklayer/common/InterfaceTag_m.h"

namespace inet {
namespace can {

using namespace inet::physicallayer;

Define_Module(CanMac);

simsignal_t CanMac::canArbitrationLostSignal = registerSignal("canArbitrationLost");
simsignal_t CanMac::canArbitrationAttemptSignal = registerSignal("canArbitrationAttempt");
simsignal_t CanMac::canArbitrationWonSignal = registerSignal("canArbitrationWon");
simsignal_t CanMac::canTxDelaySignal = registerSignal("canTxDelay");
simsignal_t CanMac::canRetransmissionsSignal = registerSignal("canRetransmissions");
simsignal_t CanMac::canTransmissionConfirmedSignal = registerSignal("canTransmissionConfirmed");
simsignal_t CanMac::canPayloadBytesSentSignal = registerSignal("canPayloadBytesSent");
simsignal_t CanMac::canErrorStateChangedSignal = registerSignal("canErrorStateChanged");
simsignal_t CanMac::canTecChangedSignal = registerSignal("canTecChanged");
simsignal_t CanMac::canRecChangedSignal = registerSignal("canRecChanged");
simsignal_t CanMac::canFrameDroppedSignal = registerSignal("canFrameDropped");
simsignal_t CanMac::canTxAbortedSignal = registerSignal("canTxAborted");
simsignal_t CanMac::canRxBufferOverflowSignal = registerSignal("canRxBufferOverflow");

CanMac::CanMac()
{
}

CanMac::~CanMac()
{
    cancelAndDelete(suspendTimer);
    cancelAndDelete(rxDrainTimer);
    clearRxBuffer();
}

CanMac::LoopbackMode CanMac::parseLoopbackMode(const char *str)
{
    if (strcmp(str, "none") == 0)
        return LoopbackMode::NONE;
    if (strcmp(str, "internal") == 0)
        return LoopbackMode::INTERNAL;
    if (strcmp(str, "external") == 0)
        return LoopbackMode::EXTERNAL;
    throw cRuntimeError("Invalid CanMac loopbackMode '%s' (expected none|internal|external)", str);
}

CanMac::CanControllerCapability CanMac::parseControllerCapability(const char *str)
{
    if (strcmp(str, "canClassic") == 0)
        return CanControllerCapability::CAN_CLASSIC;
    if (strcmp(str, "canFdTolerant") == 0)
        return CanControllerCapability::CAN_FD_TOLERANT;
    if (strcmp(str, "canFd") == 0)
        return CanControllerCapability::CAN_FD;
    if (strcmp(str, "canXl") == 0)
        return CanControllerCapability::CAN_XL;
    throw cRuntimeError("Invalid controllerCapability '%s' (expected canClassic|canFdTolerant|canFd|canXl)", str);
}

void CanMac::initialize(int stage)
{
    MacProtocolBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bitrate = bps(par("bitrate"));
        retransmissionLimit = par("oneShotMode").boolValue() ? 0 : par("retransmissionLimit").intValue();
        if (retransmissionLimit < -1)
            throw cRuntimeError("retransmissionLimit must be -1 or nonnegative");
        reselectOnRetry = par("reselectOnRetry");
        loopbackMode = parseLoopbackMode(par("loopbackMode"));
        controllerCapability = parseControllerCapability(par("controllerCapability"));
        listenOnlyMode = par("listenOnlyMode");
        restrictedOperation = par("restrictedOperation");
        errorSignalling = par("errorSignalling");
        protocolExceptionHandling = par("protocolExceptionHandling");
        automaticBusOffRestart = par("automaticBusOffRestart");
        if (!errorSignalling && controllerCapability != CanControllerCapability::CAN_XL)
            throw cRuntimeError("Disabling CAN error signalling requires CAN XL support");
        rxBufferCapacity = par("rxBufferCapacity");
        rxDrainInterval = par("rxDrainInterval");
        const char *rxPolicy = par("rxOverflowPolicy");
        if (strcmp(rxPolicy, "dropNewest") == 0)
            rxOverwriteOldest = false;
        else if (strcmp(rxPolicy, "overwriteOldest") == 0)
            rxOverwriteOldest = true;
        else
            throw cRuntimeError("Invalid CanMac rxOverflowPolicy '%s' (expected dropNewest|overwriteOldest)", rxPolicy);
        acceptanceFilter.parseRules(par("acceptanceFilter"));
        txQueue = getQueue(gate(upperLayerInGateId));
        suspendTimer = new cMessage("canSuspendTx");
        rxDrainTimer = new cMessage("canRxDrain");
    }
    else if (stage == INITSTAGE_LINK_LAYER) {
        registerService(can::protocol, gate(upperLayerInGateId), gate(upperLayerOutGateId));
        sendPortConfig();
        if (operationalState != OPERATING)
            sendSignalToPhy(CAN_SIG_WITHDRAW);
        else if (loopbackMode != LoopbackMode::INTERNAL) {
            busBusy = true;
            sendSignalToPhy(CAN_SIG_REJOIN);
        }
    }
}

void CanMac::sendPortConfig()
{
    auto sig = new CanSignal();
    sig->setSignalType(CAN_SIG_PORT_CONFIG);
    sig->setControllerCapability(static_cast<int>(controllerCapability));
    sig->setListenOnly(listenOnlyMode);
    sig->setRestrictedOperation(restrictedOperation);
    sig->setErrorSignalling(errorSignalling);
    sig->setProtocolExceptionHandling(protocolExceptionHandling);
    sig->setErrorState(errorState);
    sig->setBusOffRestartRequested(busOffRestartRequested);
    send(sig, lowerLayerOutGateId);
}

void CanMac::configureNetworkInterface()
{
    networkInterface->setDatarate(bitrate.get());
    networkInterface->setMtu(2048);
    networkInterface->setBroadcast(true);
    networkInterface->setMulticast(true);
    networkInterface->setPointToPoint(false);
}

queueing::IPassivePacketSource *CanMac::getProvider(const cGate *gate)
{
    return (gate->getId() == upperLayerInGateId) ? txQueue.get() : nullptr;
}

void CanMac::handleCanPullPacketChanged(const cGate *gate)
{
    Enter_Method("handleCanPullPacketChanged");
    if (gate->getId() == upperLayerInGateId && operationalState == OPERATING)
        tryStartArbitration();
}

void CanMac::handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful)
{
    Enter_Method("handlePullPacketProcessed");
}

void CanMac::clearRxBuffer()
{
    for (auto *pkt : rxBuffer)
        delete pkt;
    rxBuffer.clear();
}

Packet *CanMac::pullBiddingPacketFromQueue()
{
    if (txQueue == nullptr)
        return nullptr;
    cGate *pathStart = gate(upperLayerInGateId)->getPathStartGate();
    Packet *head = txQueue->canPullPacket(pathStart);
    if (head != nullptr && (biddingQueuePacketId == -1 || head->getId() == biddingQueuePacketId))
        return txQueue->pullPacket(pathStart);
    if (biddingQueuePacketId != -1) {
        for (int i = 0; i < txQueue->getNumPackets(); ++i) {
            Packet *p = txQueue->getPacket(i);
            if (p != nullptr && p->getId() == biddingQueuePacketId) {
                txQueue->removePacket(p);
                return p;
            }
        }
        return nullptr;
    }
    return txQueue->canPullSomePacket(pathStart) ? txQueue->pullPacket(pathStart) : nullptr;
}

void CanMac::handleUpperPacket(Packet *packet)
{
    if (listenOnlyMode || restrictedOperation) {
        PacketDropDetails details;
        details.setReason(INTERFACE_DOWN);
        emit(canFrameDroppedSignal, packet, &details);
        emit(packetDroppedSignal, packet, &details);
        delete packet;
        return;
    }
    // Normally pulled from txQueue; if pushed directly, accept into currentTxFrame if idle
    if (currentTxFrame == nullptr) {
        currentTxFrame = packet;
        encapsulate(currentTxFrame);
        tryStartArbitration();
    }
    else {
        PacketDropDetails details;
        details.setReason(QUEUE_OVERFLOW);
        emit(canFrameDroppedSignal, packet, &details);
        emit(packetDroppedSignal, packet, &details);
        delete packet;
    }
}

void CanMac::encapsulate(Packet *packet)
{
    const auto& req = packet->removeTagIfPresent<CanReq>();
    packet->removeTagIfPresent<DispatchProtocolReq>();
    auto header = makeShared<CanFrameHeader>();

    CanFrameFormat fmt = req ? req->getFrameFormat() : CAN_CBFF;
    bool isExt = (fmt == CAN_CEFF || fmt == CAN_FEFF);
    bool isFd = (fmt == CAN_FBFF || fmt == CAN_FEFF);
    bool isXl = (fmt == CAN_XL);
    bool isRtr = req ? req->getRtr() : false;

    if ((isXl && controllerCapability != CanControllerCapability::CAN_XL)
        || (isFd && controllerCapability < CanControllerCapability::CAN_FD)
        || (!errorSignalling && !isXl))
        throw cRuntimeError("CAN frame format %d is unavailable in the configured controller mode", (int)fmt);

    if ((isFd || isXl) && isRtr)
        throw cRuntimeError("ISO 11898-1:2024 forbids Remote frames (RTR=1) with CAN FD / CAN XL");

    uint16_t payloadLen = isRtr ? 0 : static_cast<uint16_t>(packet->getByteLength());
    if (!CanBitTiming::isValidPayloadLength(fmt, payloadLen))
        throw cRuntimeError("Invalid CAN payload length %u for format %d", payloadLen, (int)fmt);

    header->setChunkLength(isXl ? B(12) : B(8));
    header->setFrameFormat(fmt);
    header->setCanId(req ? req->getCanId() : 0);
    header->setIde(isExt);
    header->setRtr(isRtr);
    header->setFdf(isFd || isXl);
    header->setBrs(isFd && req && req->getBrs());
    currentTxRequestedEsi = (isFd && req && req->getEsi());
    header->setEsi(isFd && (currentTxRequestedEsi || errorState == CAN_ERROR_PASSIVE));
    header->setXlf(isXl);
    header->setSec(isXl && req && req->getSec());
    header->setRrs(isXl && req && req->getRrs());
    header->setSdt(isXl && req ? req->getSdt() : 0);
    header->setVcid(isXl && req ? req->getVcid() : 0);
    header->setAf(isXl && req ? req->getAf() : 0);
    uint16_t rtrLen = (isRtr && req && req->getDlc() > 0) ? CanBitTiming::dlcToLength(fmt, req->getDlc()) : payloadLen;
    header->setPayloadLength(rtrLen);
    header->setDlc(isRtr && req && req->getDlc() > 0 ? req->getDlc() : CanBitTiming::lengthToDlc(fmt, payloadLen));

    packet->insertAtFront(header);
    packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&can::protocol);
}

void CanMac::tryStartArbitration()
{
    if (operationalState != OPERATING || listenOnlyMode || restrictedOperation || busBusy || errorState == CAN_BUS_OFF || inSuspendTransmission)
        return;
    if (txState == MacTxState::BIDDING || txState == MacTxState::TRANSMITTING)
        return;

    if (loopbackMode == LoopbackMode::INTERNAL) {
        while (currentTxFrame != nullptr || (txQueue != nullptr && txQueue->canPullSomePacket(gate(upperLayerInGateId)->getPathStartGate()))) {
            if (currentTxFrame == nullptr) {
                currentTxFrame = txQueue->pullPacket(gate(upperLayerInGateId)->getPathStartGate());
                take(currentTxFrame);
                encapsulate(currentTxFrame);
            }
            emit(packetSentToLowerSignal, currentTxFrame);
            Packet *loopCopy = currentTxFrame->dup();
            deleteCurrentTxFrame();
            currentTxRequestedEsi = false;
            emit(canTransmissionConfirmedSignal, loopCopy->getTreeId());
            handleReceivedFrame(loopCopy, bitrate, true);
        }
        txState = MacTxState::IDLE;
        return;
    }

    if (currentTxFrame == nullptr) {
        cGate *pathStart = gate(upperLayerInGateId)->getPathStartGate();
        if (txQueue != nullptr && txQueue->canPullSomePacket(pathStart)) {
            if (reselectOnRetry) {
                Packet *peeked = txQueue->canPullPacket(pathStart);
                if (peeked == nullptr) {
                    txState = MacTxState::IDLE;
                    return;
                }
                biddingQueuePacketId = peeked->getId();
                auto& info = txAttemptInfo[biddingQueuePacketId];
                if (info.second == 0)
                    info.first = simTime();
                else
                    emit(canRetransmissionsSignal, 1L);
                ++info.second;
                currentFrameStartTime = info.first;
                currentFrameAttempts = info.second;
                emit(canArbitrationAttemptSignal, 1L);
                Packet *bidCopy = peeked->dup();
                encapsulate(bidCopy);
                txState = MacTxState::BIDDING;
                sendSignalToPhy(CAN_SIG_ARB_BID, bidCopy);
                return;
            }
            currentTxFrame = txQueue->pullPacket(pathStart);
            take(currentTxFrame);
            encapsulate(currentTxFrame);
            currentFrameStartTime = simTime();
            currentFrameAttempts = 0;
        }
        else {
            txState = MacTxState::IDLE;
            return;
        }
    }
    else {
        // Keep ESI synchronized with current error confinement state on retransmitted CAN FD frames
        const auto& hdr = currentTxFrame->peekAtFront<CanFrameHeader>();
        if (hdr->getFdf() && !hdr->getXlf()) {
            bool wantEsi = currentTxRequestedEsi || (errorState == CAN_ERROR_PASSIVE);
            if (hdr->getEsi() != wantEsi) {
                auto mutableHdr = currentTxFrame->removeAtFront<CanFrameHeader>();
                mutableHdr->setEsi(wantEsi);
                currentTxFrame->insertAtFront(mutableHdr);
            }
        }
    }

    if (currentFrameAttempts > 0)
        emit(canRetransmissionsSignal, 1L);
    ++currentFrameAttempts;
    emit(canArbitrationAttemptSignal, 1L);
    txState = MacTxState::BIDDING;
    sendSignalToPhy(CAN_SIG_ARB_BID, currentTxFrame->dup());
}

void CanMac::sendSignalToPhy(CanSignalType type, Packet *encapsulated)
{
    auto sig = new CanSignal();
    sig->setSignalType(type);
    if (encapsulated != nullptr) {
        const auto& hdr = encapsulated->peekAtFront<CanFrameHeader>();
        sig->setFrameFormat(hdr->getFrameFormat());
        sig->setCanId(hdr->getCanId());
        sig->setRtr(hdr->getRtr());
        sig->encapsulate(encapsulated);
    }
    send(sig, lowerLayerOutGateId);
}

void CanMac::handleLowerMessage(cMessage *message)
{
    auto sig = check_and_cast<CanSignal *>(message);
    switch (sig->getSignalType()) {
        case CAN_SIG_ARB_WON:
            busBusy = true;
            localRxErrorReported = false;
            if (currentTxFrame == nullptr && biddingQueuePacketId != -1) {
                currentTxFrame = pullBiddingPacketFromQueue();
                if (currentTxFrame != nullptr) {
                    take(currentTxFrame);
                    encapsulate(currentTxFrame);
                }
            }
            biddingQueuePacketId = -1;
            txState = MacTxState::TRANSMITTING;
            emit(canArbitrationWonSignal, 1L);
            if (currentTxFrame != nullptr)
                emit(packetSentToLowerSignal, currentTxFrame);
            break;

        case CAN_SIG_ARB_LOST:
            busBusy = true;
            localRxErrorReported = false;
            if (inSuspendTransmission) {
                cancelEvent(suspendTimer);
                inSuspendTransmission = false;
            }
            if (txState != MacTxState::BIDDING)
                break;
            emit(canArbitrationLostSignal, 1L);
            if (biddingQueuePacketId != -1)
                txAttemptInfo[biddingQueuePacketId].second--;
            else if (currentFrameAttempts > 0)
                --currentFrameAttempts;
            biddingQueuePacketId = -1;
            txState = MacTxState::WAITING_BUS_IDLE;
            break;

        case CAN_SIG_ARB_DEFERRED:
            busBusy = true;
            if (txState == MacTxState::BIDDING) {
                if (biddingQueuePacketId != -1)
                    txAttemptInfo[biddingQueuePacketId].second--;
                else if (currentFrameAttempts > 0)
                    --currentFrameAttempts;
                biddingQueuePacketId = -1;
                txState = MacTxState::WAITING_BUS_IDLE;
            }
            break;

        case CAN_SIG_DATA_FRAME: {
            localRxErrorReported = false;
            if (inSuspendTransmission) {
                cancelEvent(suspendTimer);
                inSuspendTransmission = false;
            }
            auto frame = check_and_cast<Packet *>(sig->decapsulate());
            const auto& hdr = frame->peekAtFront<CanFrameHeader>();
            bps rxRate = sig->getNominalBitrate();
            if (hdr->getXlf())
                rxRate = sig->getXlDataBitrate();
            else if (hdr->getFdf() && hdr->getBrs())
                rxRate = sig->getFdDataBitrate();
            handleReceivedFrame(frame, rxRate);
            break;
        }

        case CAN_SIG_TX_ACKED: {
            localRxErrorReported = false;
            Packet *loopCopy = (loopbackMode == LoopbackMode::EXTERNAL && currentTxFrame != nullptr)
                ? currentTxFrame->dup() : nullptr;
            bps loopRate = sig->getNominalBitrate();
            long sentPayloadBytes = 0;
            if (currentTxFrame != nullptr) {
                auto it = txAttemptInfo.find(currentTxFrame->getId());
                if (it != txAttemptInfo.end()) {
                    currentFrameStartTime = it->second.first;
                    txAttemptInfo.erase(it);
                }
                const auto& hdr = currentTxFrame->peekAtFront<CanFrameHeader>();
                sentPayloadBytes = hdr->getRtr() ? 0 : static_cast<long>(hdr->getPayloadLength());
                if (loopCopy != nullptr) {
                    if (hdr->getXlf())
                        loopRate = sig->getXlDataBitrate();
                    else if (hdr->getFdf() && hdr->getBrs())
                        loopRate = sig->getFdDataBitrate();
                }
            }
            emit(canTxDelaySignal, simTime() - currentFrameStartTime);
            emit(canPayloadBytesSentSignal, sentPayloadBytes);
            long confirmedTreeId = currentTxFrame ? currentTxFrame->getTreeId() : -1;
            currentFrameAttempts = 0;
            transmissionErrors = 0;
            deleteCurrentTxFrame();
            currentTxRequestedEsi = false;
            txState = MacTxState::IDLE;
            onTxSuccess();
            if (confirmedTreeId != -1)
                emit(canTransmissionConfirmedSignal, confirmedTreeId);
            if (loopCopy != nullptr)
                handleReceivedFrame(loopCopy, loopRate, true);
            break;
        }

        case CAN_SIG_ACK_ERROR:
            if (txState == MacTxState::TRANSMITTING || txState == MacTxState::BIDDING)
                finishFailedTransmission(*sig);
            break;

        case CAN_SIG_RX_ERROR_IND:
            if (errorState != CAN_BUS_OFF) {
                bool maySignal = !listenOnlyMode && !restrictedOperation && errorSignalling;
                bool activeFlag = maySignal && errorState == CAN_ERROR_ACTIVE;
                if (maySignal) {
                    onRxError(sig->getDominantAfterErrorFlag());
                    localRxErrorReported = true;
                }
                auto errSig = new CanSignal();
                errSig->setSignalType(CAN_SIG_ERROR_FRAME);
                errSig->setErrorType(sig->getErrorType());
                errSig->setActiveErrorFlag(activeFlag);
                errSig->setDominantAfterErrorFlag(sig->getDominantAfterErrorFlag());
                send(errSig, lowerLayerOutGateId);
            }
            break;

        case CAN_SIG_ERROR_FRAME:
            busBusy = true;
            if (inSuspendTransmission) {
                cancelEvent(suspendTimer);
                inSuspendTransmission = false;
            }
            if (txState == MacTxState::TRANSMITTING || txState == MacTxState::BIDDING) {
                localRxErrorReported = false;
                finishFailedTransmission(*sig);
            }
            else if (errorState != CAN_BUS_OFF && !listenOnlyMode) {
                if (localRxErrorReported)
                    localRxErrorReported = false;
                else
                    onRxError(sig->getDominantAfterErrorFlag());
            }
            break;

        case CAN_SIG_OVERLOAD_FRAME:
            busBusy = true;
            if (inSuspendTransmission) {
                cancelEvent(suspendTimer);
                inSuspendTransmission = false;
            }
            break;

        case CAN_SIG_BUS_BUSY:
            busBusy = true;
            if (inSuspendTransmission) {
                cancelEvent(suspendTimer);
                inSuspendTransmission = false;
            }
            break;

        case CAN_SIG_BUS_IDLE:
            busBusy = false;
            localRxErrorReported = false;
            if (txState == MacTxState::WAITING_BUS_IDLE)
                txState = MacTxState::IDLE;
            if (pendingSuspendTransmission) {
                pendingSuspendTransmission = false;
                if (errorState == CAN_ERROR_PASSIVE) {
                    // ISO 11898-1:2024 Clause 6.6.7.4: 8-bit Suspend Transmission starts AFTER 3-bit Intermission
                    inSuspendTransmission = true;
                    cancelEvent(suspendTimer);
                    scheduleAfter(SimTime(8.0 / bitrate.get()), suspendTimer);
                    break;
                }
            }
            tryStartArbitration();
            break;

        case CAN_SIG_RECESSIVE_SEQ:
            if (errorState == CAN_BUS_OFF && busOffRestartRequested) {
                busOffRecessiveSeqCount += sig->getRecessiveOccurrences();
                if (busOffRecessiveSeqCount >= 128) {
                    tec = 0;
                    rec = 0;
                    busOffRecessiveSeqCount = 0;
                    busOffRestartRequested = false;
                    errorState = CAN_ERROR_ACTIVE;
                    emit(canTecChangedSignal, 0L);
                    emit(canRecChangedSignal, 0L);
                    emit(canErrorStateChangedSignal, static_cast<long>(errorState));
                    busBusy = sig->getBusBusy();
                    sendPortConfig();
                    tryStartArbitration();
                }
            }
            break;

        default:
            break;
    }
    delete sig;
}

void CanMac::handleReceivedFrame(Packet *frame, bps rxBitrate, bool isLoopback)
{
    if (!isLoopback && !listenOnlyMode && !restrictedOperation && errorSignalling)
        onRxSuccess();
    emit(packetReceivedFromLowerSignal, frame);
    const auto& hdr = frame->peekAtFront<CanFrameHeader>();
    if (!acceptanceFilter.accepts(*hdr)) {
        delete frame;
        return;
    }

    auto popped = frame->popAtFront<CanFrameHeader>();
    auto ind = frame->addTagIfAbsent<CanInd>();
    ind->setFrameFormat(popped->getFrameFormat());
    ind->setCanId(popped->getCanId());
    ind->setRtr(popped->getRtr());
    ind->setBrs(popped->getBrs());
    ind->setEsi(popped->getEsi());
    ind->setSec(popped->getSec());
    ind->setRrs(popped->getRrs());
    ind->setSdt(popped->getSdt());
    ind->setVcid(popped->getVcid());
    ind->setAf(popped->getAf());
    ind->setDlc(popped->getDlc());
    ind->setAcked(true);
    ind->setRxBitrate(rxBitrate);

    frame->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&can::protocol);
    auto dispatchReq = frame->addTagIfAbsent<DispatchProtocolReq>();
    dispatchReq->setProtocol(&can::protocol);
    dispatchReq->setServicePrimitive(SP_INDICATION);
    frame->addTagIfAbsent<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());

    if (rxBufferCapacity <= 0) {
        sendUp(frame);
        return;
    }

    if ((int)rxBuffer.size() >= rxBufferCapacity) {
        emit(canRxBufferOverflowSignal, frame);
        if (!rxOverwriteOldest) {
            PacketDropDetails details;
            details.setReason(QUEUE_OVERFLOW);
            emit(canFrameDroppedSignal, frame, &details);
            emit(packetDroppedSignal, frame, &details);
            delete frame;
            return;
        }
        Packet *oldest = rxBuffer.front();
        rxBuffer.pop_front();
        PacketDropDetails details;
        details.setReason(QUEUE_OVERFLOW);
        emit(canFrameDroppedSignal, oldest, &details);
        emit(packetDroppedSignal, oldest, &details);
        delete oldest;
    }

    take(frame);
    rxBuffer.push_back(frame);
    if (!rxDrainTimer->isScheduled())
        scheduleAfter(rxDrainInterval > SIMTIME_ZERO ? rxDrainInterval : SIMTIME_ZERO, rxDrainTimer);
}

void CanMac::finishFailedTransmission(const CanSignal& signal)
{
    if (currentTxFrame == nullptr && biddingQueuePacketId != -1) {
        currentTxFrame = pullBiddingPacketFromQueue();
        if (currentTxFrame != nullptr) {
            take(currentTxFrame);
            encapsulate(currentTxFrame);
        }
    }
    biddingQueuePacketId = -1;
    if (currentTxFrame != nullptr)
        emit(canTxAbortedSignal, currentTxFrame);
    onTxError(signal.getSignalType() == CAN_SIG_ACK_ERROR, signal.getErrorType(),
        signal.getDuringArbitration(), signal.getDominantAfterErrorFlag());
    if (errorState == CAN_BUS_OFF)
        return;

    pendingSuspendTransmission = (errorState == CAN_ERROR_PASSIVE);
    txState = MacTxState::WAITING_BUS_IDLE;
    if (retransmissionLimit >= 0 && transmissionErrors >= retransmissionLimit) {
        if (currentTxFrame != nullptr) {
            txAttemptInfo.erase(currentTxFrame->getId());
            PacketDropDetails details;
            details.setReason(RETRY_LIMIT_REACHED);
            emit(canFrameDroppedSignal, currentTxFrame, &details);
            dropCurrentTxFrame(details);
        }
        currentFrameAttempts = 0;
        transmissionErrors = 0;
        currentTxRequestedEsi = false;
        txState = MacTxState::IDLE;
    }
    else if (retransmissionLimit >= 0)
        ++transmissionErrors;
}

void CanMac::onTxError(bool isAckError, CanErrorType errorType, bool duringArbitration, bool dominantAfterErrorFlag)
{
    if (!errorSignalling)
        return;
    // ISO 11898-1:2024 Clause 8.1.4.2 c), Exception 1: an error-passive transmitter
    // leaves TEC unchanged on an ACK error if it sees no dominant bit during its passive
    // error flag.
    if (isAckError && errorState == CAN_ERROR_PASSIVE && !dominantAfterErrorFlag)
        return;
    // ISO 11898-1:2024 Clause 8.1.4.2 c), Exception 2: Stuff error during arbitration
    // (recessive stuff bit overridden by dominant) does NOT increment TEC.
    if (errorType == CAN_ERR_STUFF && duringArbitration)
        return;
    tec += 8;
    emit(canTecChangedSignal, static_cast<long>(tec));
    updateErrorState();
}

void CanMac::onTxSuccess()
{
    if (tec > 0) {
        --tec;
        emit(canTecChangedSignal, static_cast<long>(tec));
        updateErrorState();
    }
    if (errorState == CAN_ERROR_PASSIVE) {
        // Arm 8-bit Suspend Transmission; timer starts at CAN_SIG_BUS_IDLE (after 3-bit Intermission)
        pendingSuspendTransmission = true;
    }
}

void CanMac::onRxError(bool dominantAfterErrorFlag)
{
    if (!errorSignalling || restrictedOperation)
        return;
    // ISO 11898-1:2024 Clause 8.1.4.2 a), b), and e): +8 if dominant bit detected as first bit
    // after sending Error Flag (or active error-flag bit error); otherwise +1.
    rec += dominantAfterErrorFlag ? 8 : 1;
    emit(canRecChangedSignal, static_cast<long>(rec));
    updateErrorState();
}

void CanMac::onRxSuccess()
{
    if (rec > 127) {
        rec = 127;
        emit(canRecChangedSignal, static_cast<long>(rec));
        updateErrorState();
    }
    else if (rec > 0) {
        --rec;
        emit(canRecChangedSignal, static_cast<long>(rec));
        updateErrorState();
    }
}

void CanMac::updateErrorState()
{
    CanErrorState next = CAN_ERROR_ACTIVE;
    if (tec > 255)
        next = CAN_BUS_OFF;
    else if (tec >= 128 || rec >= 128)
        next = CAN_ERROR_PASSIVE;

    if (next == errorState)
        return;

    errorState = next;
    emit(canErrorStateChangedSignal, static_cast<long>(errorState));
    if (errorState == CAN_BUS_OFF)
        busOffRestartRequested = automaticBusOffRestart;
    sendPortConfig();

    if (errorState == CAN_BUS_OFF) {
        cancelEvent(suspendTimer);
        pendingSuspendTransmission = false;
        inSuspendTransmission = false;
        busOffRecessiveSeqCount = 0;
        if (currentTxFrame != nullptr) {
            txAttemptInfo.erase(currentTxFrame->getId());
            PacketDropDetails details;
            details.setReason(INTERFACE_DOWN);
            emit(canFrameDroppedSignal, currentTxFrame, &details);
            dropCurrentTxFrame(details);
            currentFrameAttempts = 0;
            currentTxRequestedEsi = false;
        }
        txAttemptInfo.clear();
        transmissionErrors = 0;
        biddingQueuePacketId = -1;
        txState = MacTxState::IDLE;
    }
}

void CanMac::handleSelfMessage(cMessage *message)
{
    if (message == suspendTimer) {
        inSuspendTransmission = false;
        tryStartArbitration();
    }
    else if (message == rxDrainTimer) {
        if (!rxBuffer.empty()) {
            Packet *pkt = rxBuffer.front();
            rxBuffer.pop_front();
            sendUp(pkt);
            if (!rxBuffer.empty())
                scheduleAfter(rxDrainInterval > SIMTIME_ZERO ? rxDrainInterval : SIMTIME_ZERO, rxDrainTimer);
        }
    }
    else {
        delete message;
    }
}

void CanMac::handleStartOperation(LifecycleOperation *operation)
{
    MacProtocolBase::handleStartOperation(operation);
    busBusy = (loopbackMode != LoopbackMode::INTERNAL);
    if (errorState == CAN_BUS_OFF) {
        busOffRecessiveSeqCount = 0;
        busOffRestartRequested = true;
    }
    txState = MacTxState::IDLE;
    biddingQueuePacketId = -1;
    pendingSuspendTransmission = false;
    inSuspendTransmission = false;
    localRxErrorReported = false;
    sendSignalToPhy(CAN_SIG_REJOIN);
    sendPortConfig();
    tryStartArbitration();
}

void CanMac::handleStopOperation(LifecycleOperation *operation)
{
    cancelEvent(suspendTimer);
    cancelEvent(rxDrainTimer);
    clearRxBuffer();
    txAttemptInfo.clear();
    biddingQueuePacketId = -1;
    pendingSuspendTransmission = false;
    inSuspendTransmission = false;
    localRxErrorReported = false;
    sendSignalToPhy(CAN_SIG_WITHDRAW);
    deleteCurrentTxFrame();
    currentFrameAttempts = 0;
    transmissionErrors = 0;
    currentTxRequestedEsi = false;
    txState = MacTxState::IDLE;
    busBusy = false;
    MacProtocolBase::handleStopOperation(operation);
}

void CanMac::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(suspendTimer);
    cancelEvent(rxDrainTimer);
    clearRxBuffer();
    txAttemptInfo.clear();
    biddingQueuePacketId = -1;
    pendingSuspendTransmission = false;
    inSuspendTransmission = false;
    localRxErrorReported = false;
    sendSignalToPhy(CAN_SIG_WITHDRAW);
    deleteCurrentTxFrame();
    currentFrameAttempts = 0;
    transmissionErrors = 0;
    currentTxRequestedEsi = false;
    txState = MacTxState::IDLE;
    busBusy = false;
    MacProtocolBase::handleCrashOperation(operation);
}

void CanMac::refreshDisplay() const
{
    MacProtocolBase::refreshDisplay();
    const char *stateStr = "ACTIVE";
    if (errorState == CAN_ERROR_PASSIVE)
        stateStr = "PASSIVE";
    else if (errorState == CAN_BUS_OFF)
        stateStr = "BUS_OFF";
    char buf[64];
    snprintf(buf, sizeof(buf), "%s T:%d R:%d", stateStr, tec, rec);
    getDisplayString().setTagArg("t", 0, buf);
}

} // namespace can
} // namespace inet
