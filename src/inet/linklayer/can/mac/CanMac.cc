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
simsignal_t CanMac::canErrorStateChangedSignal = registerSignal("canErrorStateChanged");
simsignal_t CanMac::canTecChangedSignal = registerSignal("canTecChanged");
simsignal_t CanMac::canRecChangedSignal = registerSignal("canRecChanged");

CanMac::CanMac()
{
}

CanMac::~CanMac()
{
    cancelAndDelete(suspendTimer);
    cancelAndDelete(busOffRecoveryTimer);
}

void CanMac::initialize(int stage)
{
    MacProtocolBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bitrate = bps(par("bitrate"));
        oneShotMode = par("oneShotMode");
        acceptanceFilter.parseRules(par("acceptanceFilter"));
        txQueue = getQueue(gate(upperLayerInGateId));
        suspendTimer = new cMessage("canSuspendTx");
        busOffRecoveryTimer = new cMessage("canBusOffRecovery");
    }
    else if (stage == INITSTAGE_LINK_LAYER) {
        registerService(can::protocol, gate(upperLayerInGateId), gate(upperLayerOutGateId));
    }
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

void CanMac::handleUpperPacket(Packet *packet)
{
    // Normally pulled from txQueue; if pushed directly, accept into currentTxFrame if idle
    if (currentTxFrame == nullptr) {
        currentTxFrame = packet;
        encapsulate(currentTxFrame);
        tryStartArbitration();
    }
    else {
        PacketDropDetails details;
        details.setReason(QUEUE_OVERFLOW);
        emit(packetDroppedSignal, packet, &details);
        delete packet;
    }
}

void CanMac::encapsulate(Packet *packet)
{
    const auto& req = packet->removeTagIfPresent<CanReq>();
    auto header = makeShared<CanFrameHeader>();

    CanFrameFormat fmt = req ? req->getFrameFormat() : CAN_CBFF;
    bool isExt = (fmt == CAN_CEFF || fmt == CAN_FEFF);
    bool isFd = (fmt == CAN_FBFF || fmt == CAN_FEFF);
    bool isXl = (fmt == CAN_XL);
    bool isRtr = req ? req->getRtr() : false;

    if ((isFd || isXl) && isRtr)
        throw cRuntimeError("ISO 11898-1 forbids Remote frames (RTR=1) with CAN FD / CAN XL");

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
    header->setEsi(isFd && ((req && req->getEsi()) || errorState == CAN_ERROR_PASSIVE));
    header->setXlf(isXl);
    header->setSec(isXl && req && req->getSec());
    header->setRrs(isXl && req && req->getRrs());
    header->setSdt(isXl && req ? req->getSdt() : 0);
    header->setVcid(isXl && req ? req->getVcid() : 0);
    header->setAf(isXl && req ? req->getAf() : 0);
    header->setPayloadLength(isRtr && req && req->getDlc() > 0 ? req->getDlc() : payloadLen);
    header->setDlc(isRtr && req && req->getDlc() > 0 ? req->getDlc() : CanBitTiming::lengthToDlc(fmt, payloadLen));

    packet->insertAtFront(header);
    packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&can::protocol);
}

void CanMac::tryStartArbitration()
{
    if (operationalState != OPERATING || busBusy || errorState == CAN_BUS_OFF || inSuspendTransmission)
        return;
    if (txState == MacTxState::BIDDING || txState == MacTxState::TRANSMITTING)
        return;

    if (currentTxFrame == nullptr) {
        if (txQueue != nullptr && txQueue->canPullSomePacket(gate(upperLayerInGateId)->getPathStartGate())) {
            currentTxFrame = txQueue->pullPacket(gate(upperLayerInGateId)->getPathStartGate());
            take(currentTxFrame);
            encapsulate(currentTxFrame);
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
            bool wantEsi = (errorState == CAN_ERROR_PASSIVE);
            if (hdr->getEsi() != wantEsi) {
                auto mutableHdr = currentTxFrame->removeAtFront<CanFrameHeader>();
                mutableHdr->setEsi(wantEsi);
                currentTxFrame->insertAtFront(mutableHdr);
            }
        }
    }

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
            txState = MacTxState::TRANSMITTING;
            if (currentTxFrame != nullptr)
                emit(packetSentToLowerSignal, currentTxFrame);
            break;

        case CAN_SIG_ARB_LOST:
            busBusy = true;
            emit(canArbitrationLostSignal, 1L);
            if (oneShotMode) {
                PacketDropDetails details;
                details.setReason(RETRY_LIMIT_REACHED);
                dropCurrentTxFrame(details);
                txState = MacTxState::IDLE;
            }
            else {
                txState = MacTxState::WAITING_BUS_IDLE;
            }
            break;

        case CAN_SIG_DATA_FRAME: {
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

        case CAN_SIG_TX_ACKED:
            deleteCurrentTxFrame();
            txState = MacTxState::IDLE;
            onTxSuccess();
            break;

        case CAN_SIG_ACK_ERROR:
            if (txState == MacTxState::TRANSMITTING || txState == MacTxState::BIDDING) {
                onTxError(true);
                if (errorState != CAN_BUS_OFF) {
                    if (oneShotMode) {
                        PacketDropDetails details;
                        details.setReason(RETRY_LIMIT_REACHED);
                        dropCurrentTxFrame(details);
                        txState = MacTxState::IDLE;
                    }
                    else {
                        txState = MacTxState::WAITING_BUS_IDLE;
                    }
                }
            }
            break;

        case CAN_SIG_ERROR_FRAME:
            busBusy = true;
            if (txState == MacTxState::TRANSMITTING || txState == MacTxState::BIDDING) {
                onTxError(false);
                if (errorState != CAN_BUS_OFF) {
                    if (oneShotMode) {
                        PacketDropDetails details;
                        details.setReason(RETRY_LIMIT_REACHED);
                        dropCurrentTxFrame(details);
                        txState = MacTxState::IDLE;
                    }
                    else {
                        txState = MacTxState::WAITING_BUS_IDLE;
                    }
                }
            }
            else if (errorState != CAN_BUS_OFF) {
                onRxError();
            }
            break;

        case CAN_SIG_OVERLOAD_FRAME:
            busBusy = true;
            break;

        case CAN_SIG_BUS_IDLE:
            busBusy = false;
            if (txState == MacTxState::WAITING_BUS_IDLE)
                txState = MacTxState::IDLE;
            tryStartArbitration();
            break;

        default:
            break;
    }
    delete sig;
}

void CanMac::handleReceivedFrame(Packet *frame, bps rxBitrate)
{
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
    frame->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(&can::protocol);
    frame->addTagIfAbsent<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());

    sendUp(frame);
}

void CanMac::onTxError(bool isAckError)
{
    // ISO 11898-1:2024 Clause 12.1.4.2 Exception 1: an Error Passive transmitter
    // does NOT increment TEC on an ACK error (lone node remains Error Passive).
    if (!(isAckError && errorState == CAN_ERROR_PASSIVE)) {
        tec += 8;
        emit(canTecChangedSignal, static_cast<long>(tec));
        updateErrorState();
    }
}

void CanMac::onTxSuccess()
{
    if (tec > 0) {
        --tec;
        emit(canTecChangedSignal, static_cast<long>(tec));
        updateErrorState();
    }
    if (errorState == CAN_ERROR_PASSIVE) {
        // ISO 11898-1:2024 Clause 10.4.6.3: 8-bit Suspend Transmission after Error Passive TX
        inSuspendTransmission = true;
        cancelEvent(suspendTimer);
        scheduleAfter(SimTime(8.0 / bitrate.get()), suspendTimer);
    }
}

void CanMac::onRxError()
{
    // ISO 11898-1:2024 Clause 12.1.4.2 Rule 1 / Bosch CAN 2.0 Part B Section 7:
    // receiver detecting a bus error increments REC by 1.
    ++rec;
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

    if (errorState == CAN_BUS_OFF) {
        sendSignalToPhy(CAN_SIG_WITHDRAW);
        cancelEvent(suspendTimer);
        inSuspendTransmission = false;
        if (currentTxFrame != nullptr) {
            PacketDropDetails details;
            details.setReason(INTERFACE_DOWN);
            dropCurrentTxFrame(details);
        }
        txState = MacTxState::IDLE;
        // ISO 11898-1:2024 Clause 12.1.4.4: recover after 128 occurrences of 11 recessive bits
        cancelEvent(busOffRecoveryTimer);
        scheduleAfter(SimTime(128.0 * 11.0 / bitrate.get()), busOffRecoveryTimer);
    }
}

void CanMac::handleSelfMessage(cMessage *message)
{
    if (message == suspendTimer) {
        inSuspendTransmission = false;
        tryStartArbitration();
    }
    else if (message == busOffRecoveryTimer) {
        tec = 0;
        rec = 0;
        errorState = CAN_ERROR_ACTIVE;
        emit(canTecChangedSignal, 0L);
        emit(canRecChangedSignal, 0L);
        emit(canErrorStateChangedSignal, static_cast<long>(errorState));
        busBusy = false;
        sendSignalToPhy(CAN_SIG_REJOIN);
        tryStartArbitration();
    }
    else {
        delete message;
    }
}

void CanMac::handleStartOperation(LifecycleOperation *operation)
{
    MacProtocolBase::handleStartOperation(operation);
    busBusy = false;
    txState = MacTxState::IDLE;
    inSuspendTransmission = false;
    if (errorState != CAN_BUS_OFF)
        sendSignalToPhy(CAN_SIG_REJOIN);
    tryStartArbitration();
}

void CanMac::handleStopOperation(LifecycleOperation *operation)
{
    cancelEvent(suspendTimer);
    cancelEvent(busOffRecoveryTimer);
    inSuspendTransmission = false;
    sendSignalToPhy(CAN_SIG_WITHDRAW);
    deleteCurrentTxFrame();
    txState = MacTxState::IDLE;
    busBusy = false;
    MacProtocolBase::handleStopOperation(operation);
}

void CanMac::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(suspendTimer);
    cancelEvent(busOffRecoveryTimer);
    inSuspendTransmission = false;
    sendSignalToPhy(CAN_SIG_WITHDRAW);
    deleteCurrentTxFrame();
    txState = MacTxState::IDLE;
    busBusy = false;
    MacProtocolBase::handleCrashOperation(operation);
}

} // namespace can
} // namespace inet
