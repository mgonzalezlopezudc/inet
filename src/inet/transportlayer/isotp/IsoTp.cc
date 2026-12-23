//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/isotp/IsoTp.h"

#include <algorithm>
#include <cstring>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanProtocol.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/transportlayer/contract/isotp/IsoTpProtocol.h"

namespace inet {
namespace isotp {

using namespace inet::can;

Define_Module(IsoTp);

simsignal_t IsoTp::canTransmissionConfirmedSignal = registerSignal("canTransmissionConfirmed");
simsignal_t IsoTp::isotpErrorSignal = registerSignal("isotpError");

IsoTp::~IsoTp()
{
    if (signalHost != nullptr)
        signalHost->unsubscribe(canTransmissionConfirmedSignal, this);
    clearTxQueue();
    cancelAndDelete(stMinTimer);
    cancelAndDelete(nBsTimer);
    cancelAndDelete(nCrTimer);
    cancelAndDelete(rxWaitTimer);
}

void IsoTp::initialize(int stage)
{
    LayeredProtocolBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const char *fmt = par("frameFormat");
        if (strcmp(fmt, "cbff") == 0) frameFormat = CAN_CBFF;
        else if (strcmp(fmt, "ceff") == 0) frameFormat = CAN_CEFF;
        else if (strcmp(fmt, "fbff") == 0) frameFormat = CAN_FBFF;
        else if (strcmp(fmt, "feff") == 0) frameFormat = CAN_FEFF;
        else if (strcmp(fmt, "xl") == 0) frameFormat = CAN_XL;
        else throw cRuntimeError("Invalid IsoTp frameFormat '%s'", fmt);

        brs = par("brs");
        defaultTxCanId = static_cast<uint32_t>(par("txCanId").intValue());
        defaultRxCanId = static_cast<uint32_t>(par("rxCanId").intValue());
        txDl = par("txDl");
        if (txDl < 8)
            throw cRuntimeError("Invalid IsoTp txDl %d (must be >= 8)", txDl);
        if ((frameFormat == CAN_CBFF || frameFormat == CAN_CEFF) && txDl > 8)
            throw cRuntimeError("Invalid IsoTp txDl %d for Classical CAN (max 8)", txDl);
        if ((frameFormat == CAN_FBFF || frameFormat == CAN_FEFF) && txDl > 64)
            throw cRuntimeError("Invalid IsoTp txDl %d for CAN FD (max 64)", txDl);
        if (frameFormat == CAN_XL && txDl > 2048)
            throw cRuntimeError("Invalid IsoTp txDl %d for CAN XL (max 2048)", txDl);
        extendedAddressing = par("extendedAddressing");
        targetAddress = static_cast<uint8_t>(par("targetAddress").intValue());
        paddingEnabled = par("paddingEnabled");
        paddingByte = static_cast<uint8_t>(par("paddingByte").intValue());
        blockSize = static_cast<uint8_t>(par("blockSize").intValue());
        stMin = static_cast<uint8_t>(par("stMin").intValue());
        nWftMax = par("nWftMax");
        rxMaxBufferSize = static_cast<uint32_t>(par("rxMaxBufferSize").intValue());
        rxFcWaitCount = par("rxFcWaitCount");
        rxFcWaitInterval = par("rxFcWaitInterval");
        nAsTimeout = par("nAsTimeout");
        nArTimeout = par("nArTimeout");
        if (nAsTimeout <= SIMTIME_ZERO || nArTimeout <= SIMTIME_ZERO)
            throw cRuntimeError("ISO-TP confirmation timeouts must be positive");
        nBsTimeout = par("nBsTimeout");
        nCrTimeout = par("nCrTimeout");
        interfaceName = par("interfaceName").stdstringValue();

        stMinTimer = new cMessage("isotpStMin");
        nBsTimer = new cMessage("isotpNBs");
        nCrTimer = new cMessage("isotpNCr");
        rxWaitTimer = new cMessage("isotpRxWait");
    }
    else if (stage == INITSTAGE_TRANSPORT_LAYER) {
        signalHost = getContainingNode(this);
        signalHost->subscribe(canTransmissionConfirmedSignal, this);
        auto ift = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
        if (auto ie = ift->findInterfaceByName(interfaceName.c_str()))
            interfaceId = ie->getInterfaceId();
        // Register ISO-TP service + pass-through CAN service upward, and CAN consumer downward
        registerService(isotp::protocol, gate("upperLayerIn"), gate("upperLayerOut"));
        registerService(can::protocol, gate("upperLayerIn"), gate("upperLayerOut"));
        registerProtocol(can::protocol, gate("lowerLayerOut"), gate("lowerLayerIn"));
    }
}

bool IsoTp::isUpperMessage(cMessage *message) const
{
    return message->arrivedOn("upperLayerIn");
}

bool IsoTp::isLowerMessage(cMessage *message) const
{
    return message->arrivedOn("lowerLayerIn");
}

simtime_t IsoTp::decodeStMin(uint8_t stMinByte)
{
    if (stMinByte <= 0x7F)
        return SimTime(stMinByte, SIMTIME_MS);
    if (stMinByte >= 0xF1 && stMinByte <= 0xF9)
        return SimTime((stMinByte - 0xF0) * 100, SIMTIME_US);
    return SimTime(127, SIMTIME_MS); // ISO 15765-2 reserved values -> max STmin (127 ms)
}

int IsoTp::roundToValidCanLength(int rawLen) const
{
    if (frameFormat == CAN_CBFF || frameFormat == CAN_CEFF)
        return paddingEnabled ? 8 : std::min(rawLen, 8);
    if (frameFormat == CAN_FBFF || frameFormat == CAN_FEFF) {
        if (rawLen <= 8)
            return paddingEnabled ? 8 : rawLen;
        static constexpr int fdLens[] = { 12, 16, 20, 24, 32, 48, 64 };
        for (int len : fdLens) {
            if (rawLen <= len)
                return len;
        }
        return 64;
    }
    return std::max(1, std::min(rawLen, 2048));
}

long IsoTp::sendCanPdu(uint32_t canId, const Ptr<IsoTpHeader>& hdr, const std::vector<uint8_t>& data)
{
    auto pkt = new Packet("isotp-pdu");
    pkt->insertAtFront(hdr);

    int hdrBytes = static_cast<int>(hdr->getChunkLength().get<B>());
    int rawTotal = hdrBytes + static_cast<int>(data.size());
    int paddedTotal = roundToValidCanLength(rawTotal);
    std::vector<uint8_t> body = data;
    if (paddedTotal > rawTotal)
        body.resize(paddedTotal - hdrBytes, paddingByte);
    if (!body.empty())
        pkt->insertAtBack(makeShared<BytesChunk>(body));

    auto req = pkt->addTag<CanReq>();
    req->setFrameFormat(frameFormat);
    req->setCanId(canId);
    req->setBrs(brs && (frameFormat == CAN_FBFF || frameFormat == CAN_FEFF));
    req->setDlc(CanBitTiming::lengthToDlc(frameFormat, static_cast<uint16_t>(paddedTotal)));

    pkt->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&isotp::protocol);
    pkt->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(&can::protocol);
    if (interfaceId != -1)
        pkt->addTagIfAbsent<InterfaceReq>()->setInterfaceId(interfaceId);

    long treeId = pkt->getTreeId();
    emit(packetSentToLowerSignal, pkt);
    send(pkt, "lowerLayerOut");
    return treeId;
}

void IsoTp::handleUpperPacket(Packet *packet)
{
    // Pass-through raw CAN packets not targeting ISO-TP
    auto dispatchReq = packet->findTag<DispatchProtocolReq>();
    if (dispatchReq != nullptr && dispatchReq->getProtocol() != nullptr && *dispatchReq->getProtocol() == can::protocol) {
        send(packet, "lowerLayerOut");
        return;
    }

    if (txState != TxState::IDLE) {
        txPendingQueue.push_back(packet);
        return;
    }
    startNextTx(packet);
}

void IsoTp::startNextTx(Packet *packet)
{
    auto req = packet->removeTagIfPresent<IsoTpReq>();
    activeTxCanId = (req && req->getTxCanId() != 0) ? req->getTxCanId() : defaultTxCanId;
    activeRxCanId = (req && req->getRxCanId() != 0) ? req->getRxCanId() : defaultRxCanId;
    activeTxExtAddr = req ? req->getExtendedAddressing() : extendedAddressing;
    activeTxTargetAddr = (req && req->getExtendedAddressing()) ? req->getTargetAddress() : targetAddress;

    txBuf = packet->getByteLength() > 0 ? packet->peekDataAsBytes()->getBytes() : std::vector<uint8_t>();
    if (txBuf.empty()) {
        PacketDropDetails details;
        details.setReason(INCORRECTLY_RECEIVED);
        emit(packetDroppedSignal, packet, &details);
        delete packet;
        resetTx();
        return;
    }
    delete packet;

    int extBytes = activeTxExtAddr ? 1 : 0;
    int maxSfPayload = (txDl <= 8) ? (7 - extBytes) : (txDl - 2 - extBytes);

    if (static_cast<int>(txBuf.size()) <= maxSfPayload) {
        auto hdr = makeShared<IsoTpHeader>();
        hdr->setPciType(ISOTP_SF);
        hdr->setExtendedAddressing(activeTxExtAddr);
        hdr->setTargetAddress(activeTxTargetAddr);
        hdr->setDataLength(static_cast<uint32_t>(txBuf.size()));
        int pciLen = (txBuf.size() <= 7 && !(activeTxExtAddr && txBuf.size() == 7)) ? 1 : 2;
        hdr->setChunkLength(B(pciLen + extBytes));
        sendCanPdu(activeTxCanId, hdr, txBuf);
        resetTx();
        return;
    }

    // Multi-frame: send First Frame (FF)
    auto hdr = makeShared<IsoTpHeader>();
    hdr->setPciType(ISOTP_FF);
    hdr->setExtendedAddressing(activeTxExtAddr);
    hdr->setTargetAddress(activeTxTargetAddr);
    hdr->setDataLength(static_cast<uint32_t>(txBuf.size()));
    int ffPciLen = (txBuf.size() <= 4095) ? 2 : 6;
    hdr->setChunkLength(B(ffPciLen + extBytes));

    size_t firstChunkLen = std::min<size_t>(txBuf.size(), static_cast<size_t>(txDl - ffPciLen - extBytes));
    std::vector<uint8_t> firstData(txBuf.begin(), txBuf.begin() + firstChunkLen);
    txOffset = firstChunkLen;
    txSn = 1;
    txWaitCount = 0;
    txState = TxState::WAIT_FC;

    txConfirmationIsCf = false;
    txConfirmationTreeId = sendCanPdu(activeTxCanId, hdr, firstData);
    cancelEvent(nBsTimer);
    scheduleAfter(nAsTimeout, nBsTimer);
}

void IsoTp::scheduleNextCf()
{
    simtime_t due = haveCfCompletion ? lastCfCompletion + txStMinDelay : simTime();
    cancelEvent(stMinTimer);
    scheduleAt(std::max(simTime(), due), stMinTimer);
}

void IsoTp::receiveSignal(cComponent *, simsignal_t signal, intval_t treeId, cObject *)
{
    if (signal != canTransmissionConfirmedSignal)
        return;
    if (treeId != txConfirmationTreeId && treeId != rxConfirmationTreeId)
        return;
    Enter_Method_Silent();
    if (treeId == txConfirmationTreeId) {
        txConfirmationTreeId = -1;
        if (txConfirmationIsCf) {
            haveCfCompletion = true;
            lastCfCompletion = simTime();
        }
        cancelEvent(nBsTimer);
        if (txState == TxState::WAIT_FC)
            scheduleAfter(nBsTimeout, nBsTimer);
        else if (txState == TxState::SEND_CF && !stMinTimer->isScheduled())
            scheduleNextCf();
    }
    if (treeId == rxConfirmationTreeId) {
        rxConfirmationTreeId = -1;
        cancelEvent(nCrTimer);
        if (rxState == RxState::WAIT_CF)
            scheduleAfter(nCrTimeout, nCrTimer);
    }
}

void IsoTp::sendNextCf()
{
    if (txState != TxState::SEND_CF || txOffset >= txBuf.size())
        return;

    int extBytes = activeTxExtAddr ? 1 : 0;
    auto hdr = makeShared<IsoTpHeader>();
    hdr->setPciType(ISOTP_CF);
    hdr->setExtendedAddressing(activeTxExtAddr);
    hdr->setTargetAddress(activeTxTargetAddr);
    hdr->setSequenceNumber(txSn);
    hdr->setChunkLength(B(1 + extBytes));

    size_t maxCfPayload = static_cast<size_t>(txDl - 1 - extBytes);
    size_t chunkLen = std::min(txBuf.size() - txOffset, maxCfPayload);
    std::vector<uint8_t> chunk(txBuf.begin() + txOffset, txBuf.begin() + txOffset + chunkLen);

    txOffset += chunkLen;
    txSn = static_cast<uint8_t>((txSn + 1) & 0x0FU);
    ++txCfSentInBlock;

    txConfirmationIsCf = true;
    txConfirmationTreeId = sendCanPdu(activeTxCanId, hdr, chunk);

    if (txOffset >= txBuf.size()) {
        resetTx();
        return;
    }

    if (txRemoteBs > 0 && txCfSentInBlock >= txRemoteBs) {
        txState = TxState::WAIT_FC;
        txWaitCount = 0;
        cancelEvent(nBsTimer);
        scheduleAfter(nAsTimeout, nBsTimer);
    }
    else if (txStMinDelay == SIMTIME_ZERO) {
        scheduleAfter(SIMTIME_ZERO, stMinTimer);
    }
    else {
        cancelEvent(nBsTimer);
        scheduleAfter(nAsTimeout, nBsTimer); // Guard against a missing confirmation.
    }
}

long IsoTp::sendFlowControl(uint32_t canId, IsoTpFlowStatus fs)
{
    int extBytes = extendedAddressing ? 1 : 0;
    auto hdr = makeShared<IsoTpHeader>();
    hdr->setPciType(ISOTP_FC);
    hdr->setExtendedAddressing(extendedAddressing);
    hdr->setTargetAddress(targetAddress);
    hdr->setFlowStatus(fs);
    hdr->setBlockSize(blockSize);
    hdr->setStMin(stMin);
    hdr->setChunkLength(B(3 + extBytes));
    return sendCanPdu(canId, hdr, {});
}

void IsoTp::handleLowerPacket(Packet *packet)
{
    auto canInd = packet->findTag<CanInd>();
    uint32_t canId = canInd ? canInd->getCanId() : 0;

    // Pass through non-ISO-TP CAN frames directly to upperLayerOut (CanApp)
    bool matchesChannel = (canId == defaultRxCanId) || (txState != TxState::IDLE && canId == activeRxCanId);
    if (!matchesChannel) {
        send(packet, "upperLayerOut");
        return;
    }

    emit(packetReceivedFromLowerSignal, packet);
    Ptr<const IsoTpHeader> hdr = nullptr;
    if (!extendedAddressing || (packet->getDataLength() > b(0) && dynamicPtrCast<const IsoTpHeader>(packet->peekAtFront<Chunk>()) != nullptr))
        hdr = packet->popAtFront<IsoTpHeader>(b(-1), Chunk::PF_ALLOW_NULLPTR);
    if (hdr == nullptr) {
        // Deserialize from raw bytes if needed
        auto bytes = packet->peekDataAsBytes()->getBytes();
        delete packet;
        if (bytes.empty())
            return;
        size_t pos = 0;
        auto parsed = makeShared<IsoTpHeader>();
        if (extendedAddressing) {
            parsed->setExtendedAddressing(true);
            parsed->setTargetAddress(bytes[pos++]);
            if (pos >= bytes.size())
                return;
        }
        uint8_t b0 = bytes[pos++];
        uint8_t pci = (b0 >> 4) & 0x0FU;
        uint8_t low = b0 & 0x0FU;
        if (pci == 0) {
            parsed->setPciType(ISOTP_SF);
            parsed->setDataLength(low != 0 ? low : (pos < bytes.size() ? bytes[pos++] : 0));
        }
        else if (pci == 1 && pos < bytes.size()) {
            parsed->setPciType(ISOTP_FF);
            uint32_t len12 = (static_cast<uint32_t>(low) << 8) | bytes[pos++];
            if (len12 != 0)
                parsed->setDataLength(len12);
            else if (pos + 4 <= bytes.size()) {
                uint32_t len32 = (uint32_t(bytes[pos]) << 24) | (uint32_t(bytes[pos + 1]) << 16)
                               | (uint32_t(bytes[pos + 2]) << 8) | uint32_t(bytes[pos + 3]);
                pos += 4;
                parsed->setDataLength(len32);
            }
        }
        else if (pci == 2) {
            parsed->setPciType(ISOTP_CF);
            parsed->setSequenceNumber(low);
        }
        else if (pci == 3 && pos + 2 <= bytes.size()) {
            parsed->setPciType(ISOTP_FC);
            parsed->setFlowStatus(static_cast<IsoTpFlowStatus>(low));
            parsed->setBlockSize(bytes[pos++]);
            parsed->setStMin(bytes[pos++]);
        }
        else {
            return;
        }
        if (extendedAddressing && parsed->getTargetAddress() != targetAddress)
            return;
        std::vector<uint8_t> payload(bytes.begin() + pos, bytes.end());
        switch (parsed->getPciType()) {
            case ISOTP_SF: handleIncomingSf(parsed, payload, canId); break;
            case ISOTP_FF: handleIncomingFf(parsed, payload, canId); break;
            case ISOTP_CF: handleIncomingCf(parsed, payload, canId); break;
            case ISOTP_FC: handleIncomingFc(parsed, canId); break;
        }
        return;
    }

    std::vector<uint8_t> payload = packet->getByteLength() > 0 ? packet->peekDataAsBytes()->getBytes() : std::vector<uint8_t>();
    delete packet;

    if (extendedAddressing && (!hdr->getExtendedAddressing() || hdr->getTargetAddress() != targetAddress))
        return;

    switch (hdr->getPciType()) {
        case ISOTP_SF: handleIncomingSf(hdr, payload, canId); break;
        case ISOTP_FF: handleIncomingFf(hdr, payload, canId); break;
        case ISOTP_CF: handleIncomingCf(hdr, payload, canId); break;
        case ISOTP_FC: handleIncomingFc(hdr, canId); break;
    }
}

void IsoTp::handleIncomingSf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId)
{
    if (rxState != RxState::IDLE)
        resetRx();
    uint32_t len = std::min<uint32_t>(hdr->getDataLength(), static_cast<uint32_t>(payload.size()));
    std::vector<uint8_t> sdu(payload.begin(), payload.begin() + len);
    deliverSdu(sdu, canId, hdr->getExtendedAddressing(), hdr->getTargetAddress());
}

void IsoTp::handleIncomingFf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId)
{
    resetRx();
    rxActiveCanId = canId;
    rxReplyCanId = defaultTxCanId;
    rxExpectedLen = hdr->getDataLength();

    if (rxExpectedLen > rxMaxBufferSize) {
        sendFlowControl(rxReplyCanId, ISOTP_FS_OVFLW);
        reportError(ISOTP_N_BUFFER_OVFLW, canId);
        return;
    }

    size_t copyLen = std::min<size_t>(payload.size(), rxExpectedLen);
    rxBuf.assign(payload.begin(), payload.begin() + copyLen);
    rxExpectedSn = 1;
    rxCfInBlock = 0;
    rxState = RxState::WAIT_CF;

    if (rxFcWaitCount > 0) {
        rxPendingWaits = rxFcWaitCount;
        sendFlowControl(rxReplyCanId, ISOTP_FS_WAIT);
        --rxPendingWaits;
        cancelEvent(rxWaitTimer);
        scheduleAfter(rxFcWaitInterval, rxWaitTimer);
    }
    else {
        rxConfirmationTreeId = sendFlowControl(rxReplyCanId, ISOTP_FS_CTS);
        cancelEvent(nCrTimer);
        scheduleAfter(nArTimeout, nCrTimer);
    }
}

void IsoTp::handleIncomingCf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId)
{
    if (rxState != RxState::WAIT_CF || rxWaitTimer->isScheduled() || canId != rxActiveCanId)
        return;
    cancelEvent(nCrTimer);
    rxConfirmationTreeId = -1;

    if (hdr->getSequenceNumber() != rxExpectedSn) {
        reportError(ISOTP_N_WRONG_SN, canId);
        resetRx();
        return;
    }

    size_t remaining = rxExpectedLen - rxBuf.size();
    size_t copyLen = std::min(payload.size(), remaining);
    rxBuf.insert(rxBuf.end(), payload.begin(), payload.begin() + copyLen);
    rxExpectedSn = static_cast<uint8_t>((rxExpectedSn + 1) & 0x0FU);
    ++rxCfInBlock;

    if (rxBuf.size() >= rxExpectedLen) {
        auto completed = rxBuf;
        resetRx();
        deliverSdu(completed, canId, hdr->getExtendedAddressing(), hdr->getTargetAddress());
        return;
    }

    if (blockSize > 0 && rxCfInBlock >= blockSize) {
        rxCfInBlock = 0;
        rxConfirmationTreeId = sendFlowControl(rxReplyCanId, ISOTP_FS_CTS);
    }
    scheduleAfter(rxConfirmationTreeId == -1 ? nCrTimeout : nArTimeout, nCrTimer);
}

void IsoTp::handleIncomingFc(const Ptr<const IsoTpHeader>& hdr, uint32_t canId)
{
    if (txState != TxState::WAIT_FC || canId != activeRxCanId)
        return;
    // A receiver can respond before the local MAC confirms transmission.
    // Remember its grant or WAIT without moving the local N_As deadline.
    bool confirmed = txConfirmationTreeId == -1;
    if (confirmed)
        cancelEvent(nBsTimer);

    switch (hdr->getFlowStatus()) {
        case ISOTP_FS_CTS:
            txRemoteBs = hdr->getBlockSize();
            txStMinDelay = decodeStMin(hdr->getStMin());
            txCfSentInBlock = 0;
            txWaitCount = 0;
            txState = TxState::SEND_CF;
            if (confirmed)
                scheduleNextCf();
            break;

        case ISOTP_FS_WAIT:
            ++txWaitCount;
            if (txWaitCount > nWftMax) {
                reportError(ISOTP_N_WFT_OVRN, canId);
                resetTx();
            }
            else if (confirmed) {
                scheduleAfter(nBsTimeout, nBsTimer);
            }
            break;

        case ISOTP_FS_OVFLW:
            reportError(ISOTP_N_BUFFER_OVFLW, canId);
            resetTx();
            break;

        default:
            reportError(ISOTP_N_INVALID_FS, canId);
            resetTx();
            break;
    }
}

void IsoTp::deliverSdu(const std::vector<uint8_t>& data, uint32_t canId, bool extAddr, uint8_t ta)
{
    auto pkt = new Packet("isotp-sdu", makeShared<BytesChunk>(data));
    auto ind = pkt->addTag<IsoTpInd>();
    ind->setRxCanId(canId);
    ind->setExtendedAddressing(extAddr);
    ind->setTargetAddress(ta);
    auto dispatch = pkt->addTagIfAbsent<DispatchProtocolReq>();
    dispatch->setProtocol(&isotp::protocol);
    dispatch->setServicePrimitive(SP_INDICATION);
    emit(packetSentToUpperSignal, pkt);
    send(pkt, "upperLayerOut");
}

void IsoTp::reportError(IsoTpResult result, uint32_t canId)
{
    emit(isotpErrorSignal, static_cast<long>(result));
}

void IsoTp::clearTxQueue()
{
    while (!txPendingQueue.empty()) {
        delete txPendingQueue.front();
        txPendingQueue.pop_front();
    }
}

void IsoTp::resetTx(bool drainQueue)
{
    cancelEvent(stMinTimer);
    cancelEvent(nBsTimer);
    txState = TxState::IDLE;
    txConfirmationTreeId = -1;
    haveCfCompletion = false;
    txBuf.clear();
    txOffset = 0;
    txCfSentInBlock = 0;
    txWaitCount = 0;

    if (drainQueue && operationalState == OPERATING && !txPendingQueue.empty()) {
        Packet *next = txPendingQueue.front();
        txPendingQueue.pop_front();
        startNextTx(next);
    }
}

void IsoTp::resetRx()
{
    cancelEvent(nCrTimer);
    cancelEvent(rxWaitTimer);
    rxState = RxState::IDLE;
    rxConfirmationTreeId = -1;
    rxBuf.clear();
    rxExpectedLen = 0;
    rxExpectedSn = 1;
    rxCfInBlock = 0;
    rxPendingWaits = 0;
}

void IsoTp::handleSelfMessage(cMessage *message)
{
    if (message == stMinTimer) {
        sendNextCf();
    }
    else if (message == nBsTimer) {
        reportError(txConfirmationTreeId != -1 ? ISOTP_N_TIMEOUT_A : ISOTP_N_TIMEOUT_BS, activeTxCanId);
        resetTx();
    }
    else if (message == nCrTimer) {
        reportError(rxConfirmationTreeId != -1 ? ISOTP_N_TIMEOUT_A : ISOTP_N_TIMEOUT_CR, rxActiveCanId);
        resetRx();
    }
    else if (message == rxWaitTimer) {
        if (rxPendingWaits > 0) {
            sendFlowControl(rxReplyCanId, ISOTP_FS_WAIT);
            --rxPendingWaits;
            scheduleAfter(rxFcWaitInterval, rxWaitTimer);
        }
        else {
            rxConfirmationTreeId = sendFlowControl(rxReplyCanId, ISOTP_FS_CTS);
            cancelEvent(nCrTimer);
            scheduleAfter(nArTimeout, nCrTimer);
        }
    }
    else {
        delete message;
    }
}

void IsoTp::handleStartOperation(LifecycleOperation *operation)
{
    clearTxQueue();
    resetTx(false);
    resetRx();
}

void IsoTp::handleStopOperation(LifecycleOperation *operation)
{
    clearTxQueue();
    resetTx(false);
    resetRx();
}

void IsoTp::handleCrashOperation(LifecycleOperation *operation)
{
    clearTxQueue();
    resetTx(false);
    resetRx();
}

} // namespace isotp
} // namespace inet
