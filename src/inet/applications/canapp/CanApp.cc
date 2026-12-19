//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/canapp/CanApp.h"

#include <algorithm>
#include <cstring>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanProtocol.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/transportlayer/contract/isotp/IsoTpProtocol.h"
#include "inet/transportlayer/contract/isotp/IsoTpTag_m.h"

namespace inet {
namespace can {

Define_Module(CanApp);

simsignal_t CanApp::packetSentSignal = registerSignal("packetSent");
simsignal_t CanApp::packetReceivedSignal = registerSignal("packetReceived");
simsignal_t CanApp::canDeadlineMissedSignal = registerSignal("canDeadlineMissed");

CanApp::~CanApp()
{
    cancelAndDeleteClockEvent(sendTimer);
    cancelPendingRtrTimers();
}

void CanApp::cancelPendingRtrTimers()
{
    for (auto *evt : pendingRtrTimers)
        cancelAndDeleteClockEvent(evt);
    pendingRtrTimers.clear();
}

CanFrameFormat CanApp::parseFrameFormat(const char *str)
{
    if (strcmp(str, "cbff") == 0)
        return CAN_CBFF;
    if (strcmp(str, "ceff") == 0)
        return CAN_CEFF;
    if (strcmp(str, "fbff") == 0)
        return CAN_FBFF;
    if (strcmp(str, "feff") == 0)
        return CAN_FEFF;
    if (strcmp(str, "xl") == 0)
        return CAN_XL;
    throw cRuntimeError("Invalid CanApp frameFormat '%s' (expected cbff|ceff|fbff|feff|xl)", str);
}

CanApp::PayloadPattern CanApp::parsePayloadPattern(const char *str)
{
    if (strcmp(str, "constant") == 0)
        return PayloadPattern::CONSTANT;
    if (strcmp(str, "alternating") == 0)
        return PayloadPattern::ALTERNATING;
    if (strcmp(str, "worstCaseStuffing") == 0)
        return PayloadPattern::WORST_CASE_STUFFING;
    if (strcmp(str, "counter") == 0)
        return PayloadPattern::COUNTER;
    if (strcmp(str, "prbs") == 0)
        return PayloadPattern::PRBS;
    throw cRuntimeError("Invalid CanApp payloadPattern '%s'", str);
}

CanApp::TrafficMode CanApp::parseTrafficMode(const char *str)
{
    if (strcmp(str, "periodic") == 0)
        return TrafficMode::PERIODIC;
    if (strcmp(str, "sporadic") == 0)
        return TrafficMode::SPORADIC;
    throw cRuntimeError("Invalid CanApp trafficMode '%s' (expected periodic|sporadic)", str);
}

void CanApp::initialize(int stage)
{
    ClockUserModuleMixin<ApplicationBase>::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        frameFormat = parseFrameFormat(par("frameFormat"));
        canId = static_cast<uint32_t>(par("canId").intValue());
        rtr = par("rtr");
        brs = par("brs");
        sec = par("sec");
        vcid = static_cast<uint8_t>(par("vcid").intValue());
        sdt = static_cast<uint8_t>(par("sdt").intValue());
        af = static_cast<uint32_t>(par("af").intValue());
        payloadLength = par("payloadLength");
        fillByte = static_cast<uint8_t>(par("fillByte").intValue());
        payloadPattern = parsePayloadPattern(par("payloadPattern"));
        includeFreshnessCounter = par("includeFreshnessCounter");
        explicitDlc = par("dlc");
        trafficMode = parseTrafficMode(par("trafficMode"));
        startTime = par("startTime");
        stopTime = par("stopTime");
        minInterArrivalTime = par("minInterArrivalTime");
        deadline = par("deadline");
        rtrReplyDelay = par("rtrReplyDelay");
        sendCount = par("sendCount");
        receiveEnabled = par("receiveEnabled");
        autoReplyRtr = par("autoReplyRtr");
        useIsoTp = par("useIsoTp");
        isotpRxCanId = static_cast<uint32_t>(par("isotpRxCanId").intValue());
        isotpExtendedAddressing = par("isotpExtendedAddressing");
        isotpTargetAddress = static_cast<uint8_t>(par("isotpTargetAddress").intValue());
        interfaceName = par("interfaceName").stdstringValue();
        sendTimer = new ClockEvent("canAppSendTimer");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        auto ift = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
        if (auto ie = ift->findInterfaceByName(interfaceName.c_str()))
            interfaceId = ie->getInterfaceId();
        if (receiveEnabled) {
            if (useIsoTp)
                registerProtocol(isotp::protocol, gate("socketOut"), gate("socketIn"));
            else
                registerProtocol(can::protocol, gate("socketOut"), gate("socketIn"));
        }
    }
}

void CanApp::handleStartOperation(LifecycleOperation *operation)
{
    if (sendCount > 0 && numSent >= sendCount)
        return;
    if (sendCount != 0 && startTime >= CLOCKTIME_ZERO && (stopTime < CLOCKTIME_ZERO || startTime <= stopTime)) {
        clocktime_t now = getClockTime();
        nextPeriodicBaseTime = std::max(now, startTime);
        clocktime_t jitter = par("releaseJitter");
        clocktime_t firstTime = std::max(now, nextPeriodicBaseTime + jitter);
        if (stopTime < CLOCKTIME_ZERO || firstTime <= stopTime)
            scheduleClockEventAt(firstTime, sendTimer);
    }
}

void CanApp::handleStopOperation(LifecycleOperation *operation)
{
    cancelClockEvent(sendTimer);
    cancelPendingRtrTimers();
}

void CanApp::handleCrashOperation(LifecycleOperation *operation)
{
    cancelClockEvent(sendTimer);
    cancelPendingRtrTimers();
}

void CanApp::scheduleNextSend()
{
    if (sendCount > 0 && numSent >= sendCount)
        return;
    clocktime_t next;
    clocktime_t interval = par("sendInterval");
    if (trafficMode == TrafficMode::PERIODIC) {
        nextPeriodicBaseTime += interval;
        clocktime_t jitter = par("releaseJitter");
        next = std::max(getClockTime(), nextPeriodicBaseTime + jitter);
    }
    else {
        next = getClockTime() + minInterArrivalTime + interval;
    }
    if (stopTime >= CLOCKTIME_ZERO && next > stopTime)
        return;
    scheduleClockEventAt(next, sendTimer);
}

std::vector<uint8_t> CanApp::buildPayloadBytes(uint16_t len, CanFrameFormat fmt, uint16_t dlc)
{
    std::vector<uint8_t> data;
    if (len == 0)
        return data;

    switch (payloadPattern) {
        case PayloadPattern::CONSTANT:
            data.assign(len, fillByte);
            break;
        case PayloadPattern::ALTERNATING:
            data.resize(len);
            for (uint16_t i = 0; i < len; ++i)
                data[i] = (i & 1U) ? 0x55U : 0xAAU;
            break;
        case PayloadPattern::WORST_CASE_STUFFING: {
            CanFrameHeader tmpHdr;
            tmpHdr.setFrameFormat(fmt);
            tmpHdr.setCanId(canId);
            tmpHdr.setIde(fmt == CAN_CEFF || fmt == CAN_FEFF);
            tmpHdr.setFdf(fmt == CAN_FBFF || fmt == CAN_FEFF || fmt == CAN_XL);
            tmpHdr.setBrs(brs);
            tmpHdr.setSec(sec);
            tmpHdr.setDlc(dlc);
            tmpHdr.setPayloadLength(len);
            data = CanBitTiming::makeWorstCaseStuffingPayload(tmpHdr, len);
            break;
        }
        case PayloadPattern::COUNTER:
            data.resize(len);
            for (uint16_t i = 0; i < len; ++i)
                data[i] = static_cast<uint8_t>((numSent + i) & 0xFFU);
            break;
        case PayloadPattern::PRBS:
            data.resize(len);
            for (uint16_t i = 0; i < len; ++i) {
                uint8_t byte = 0;
                for (int b = 0; b < 8; ++b) {
                    uint16_t bit = ((prbsState >> 0) ^ (prbsState >> 2) ^ (prbsState >> 3) ^ (prbsState >> 5)) & 1U;
                    prbsState = static_cast<uint16_t>((prbsState >> 1) | (bit << 15));
                    byte = static_cast<uint8_t>((byte << 1) | (prbsState & 1U));
                }
                data[i] = byte;
            }
            break;
    }

    if (includeFreshnessCounter) {
        uint16_t seq = static_cast<uint16_t>(numSent & 0xFFFF);
        if (len >= 2) {
            data[len - 2] = static_cast<uint8_t>((seq >> 8) & 0xFFU);
            data[len - 1] = static_cast<uint8_t>(seq & 0xFFU);
        }
        else {
            data[0] = static_cast<uint8_t>(seq & 0xFFU);
        }
    }

    return data;
}

void CanApp::sendCanFrame(bool overrideRtr, bool rtrVal, int overrideLen, int overrideDlc, int overrideFormat)
{
    bool isRtr = overrideRtr ? rtrVal : rtr;
    CanFrameFormat fmt = overrideFormat >= 0 ? static_cast<CanFrameFormat>(overrideFormat) : frameFormat;
    uint16_t len = static_cast<uint16_t>(overrideLen >= 0 ? overrideLen : payloadLength);
    uint16_t effectiveDlc = 0;
    if (!useIsoTp) {
        if (overrideDlc >= 0)
            effectiveDlc = static_cast<uint16_t>(overrideDlc);
        else if (explicitDlc >= 0)
            effectiveDlc = static_cast<uint16_t>(explicitDlc);
        else
            effectiveDlc = isRtr ? len : CanBitTiming::lengthToDlc(fmt, len);
    }

    // A signal source can reject its current sample. Validate and pack it
    // before allocating a packet so a failed release leaves no owned object.
    std::vector<uint8_t> data;
    if (!isRtr && len > 0)
        data = buildPayloadBytes(len, fmt, effectiveDlc);

    char name[64];
    snprintf(name, sizeof(name), "can-0x%x-%d", canId, numSent);
    auto packet = new Packet(name);

    if (!isRtr && len > 0) {
        auto payload = makeShared<BytesChunk>(data);
        payload->addTag<CreationTimeTag>()->setCreationTime(simTime());
        packet->insertAtBack(payload);
    }
    packet->addTagIfAbsent<CreationTimeTag>()->setCreationTime(simTime());

    if (useIsoTp) {
        auto tpReq = packet->addTag<isotp::IsoTpReq>();
        tpReq->setTxCanId(canId);
        tpReq->setRxCanId(isotpRxCanId);
        tpReq->setExtendedAddressing(isotpExtendedAddressing);
        tpReq->setTargetAddress(isotpTargetAddress);
        packet->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(&isotp::protocol);
    }
    else {
        auto req = packet->addTag<CanReq>();
        req->setFrameFormat(fmt);
        req->setCanId(canId);
        req->setRtr(isRtr);
        req->setBrs(brs);
        req->setSec(sec);
        req->setVcid(vcid);
        req->setSdt(sdt);
        req->setAf(af);
        req->setDlc(effectiveDlc);

        auto dispatchReq = packet->addTagIfAbsent<DispatchProtocolReq>();
        dispatchReq->setProtocol(&can::protocol);
        dispatchReq->setServicePrimitive(SP_REQUEST);
        packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&can::protocol);
        if (interfaceId != -1)
            packet->addTagIfAbsent<InterfaceReq>()->setInterfaceId(interfaceId);
    }

    ++numSent;
    emit(packetSentSignal, packet);
    send(packet, "socketOut");
}

void CanApp::handleMessageWhenUp(cMessage *msg)
{
    if (msg == sendTimer) {
        sendCanFrame(false, false);
        scheduleNextSend();
        return;
    }

    if (auto *rtrEvt = dynamic_cast<ClockEvent *>(msg)) {
        if (pendingRtrTimers.erase(rtrEvt) > 0) {
            int encoded = rtrEvt->getKind();
            CanFrameFormat reqFmt = static_cast<CanFrameFormat>((encoded >> 8) & 0xFF);
            uint16_t reqDlc = static_cast<uint16_t>(encoded & 0xFF);
            uint16_t reqLen = CanBitTiming::dlcToLength(reqFmt, reqDlc);
            delete rtrEvt;
            sendCanFrame(true, false, reqLen, reqDlc, static_cast<int>(reqFmt));
            return;
        }
    }

    auto packet = check_and_cast<Packet *>(msg);
    ++numReceived;
    if (deadline >= SIMTIME_ZERO) {
        const auto& ctag = packet->findTag<CreationTimeTag>();
        simtime_t created = SIMTIME_ZERO;
        bool hasCreation = false;
        if (ctag != nullptr) {
            created = ctag->getCreationTime();
            hasCreation = true;
        }
        else if (packet->getDataLength() > b(0)) {
            if (const auto& chunkTag = packet->peekData()->findTag<CreationTimeTag>()) {
                created = chunkTag->getCreationTime();
                hasCreation = true;
            }
        }
        if (hasCreation) {
            simtime_t latency = simTime() - created;
            if (latency > deadline)
                emit(canDeadlineMissedSignal, latency);
        }
    }
    emit(packetReceivedSignal, packet);

    if (autoReplyRtr) {
        if (auto ind = packet->findTag<CanInd>()) {
            CanFrameFormat reqFmt = ind->getFrameFormat();
            if (ind->getRtr() && ind->getCanId() == canId && (reqFmt == CAN_CBFF || reqFmt == CAN_CEFF)) {
                uint16_t reqDlc = ind->getDlc();
                uint16_t reqLen = CanBitTiming::dlcToLength(reqFmt, reqDlc);
                if (rtrReplyDelay <= CLOCKTIME_ZERO) {
                    sendCanFrame(true, false, reqLen, reqDlc, static_cast<int>(reqFmt));
                }
                else {
                    auto *evt = new ClockEvent("canRtrReply");
                    evt->setKind((static_cast<int>(reqFmt) << 8) | static_cast<int>(reqDlc & 0xFFU));
                    pendingRtrTimers.insert(evt);
                    scheduleClockEventAfter(rtrReplyDelay, evt);
                }
            }
        }
    }
    delete packet;
}

} // namespace can
} // namespace inet
