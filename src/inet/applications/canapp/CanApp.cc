//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/canapp/CanApp.h"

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

CanApp::~CanApp()
{
    cancelAndDelete(sendTimer);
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

void CanApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        frameFormat = parseFrameFormat(par("frameFormat"));
        canId = static_cast<uint32_t>(par("canId").intValue());
        rtr = par("rtr");
        brs = par("brs");
        vcid = static_cast<uint8_t>(par("vcid").intValue());
        sdt = static_cast<uint8_t>(par("sdt").intValue());
        af = static_cast<uint32_t>(par("af").intValue());
        payloadLength = par("payloadLength");
        fillByte = static_cast<uint8_t>(par("fillByte").intValue());
        startTime = par("startTime");
        stopTime = par("stopTime");
        sendCount = par("sendCount");
        receiveEnabled = par("receiveEnabled");
        autoReplyRtr = par("autoReplyRtr");
        useIsoTp = par("useIsoTp");
        isotpRxCanId = static_cast<uint32_t>(par("isotpRxCanId").intValue());
        isotpExtendedAddressing = par("isotpExtendedAddressing");
        isotpTargetAddress = static_cast<uint8_t>(par("isotpTargetAddress").intValue());
        interfaceName = par("interfaceName").stdstringValue();
        sendTimer = new cMessage("canAppSendTimer");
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
    if (sendCount != 0 && (stopTime < SIMTIME_ZERO || startTime <= stopTime))
        scheduleAt(std::max(simTime(), startTime), sendTimer);
}

void CanApp::handleStopOperation(LifecycleOperation *operation)
{
    cancelEvent(sendTimer);
}

void CanApp::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(sendTimer);
}

void CanApp::scheduleNextSend()
{
    if (sendCount > 0 && numSent >= sendCount)
        return;
    simtime_t next = simTime() + par("sendInterval").doubleValue();
    if (stopTime >= SIMTIME_ZERO && next > stopTime)
        return;
    scheduleAt(next, sendTimer);
}

void CanApp::sendCanFrame(bool overrideRtr, bool rtrVal)
{
    bool isRtr = overrideRtr ? rtrVal : rtr;
    char name[64];
    snprintf(name, sizeof(name), "can-0x%x-%d", canId, numSent);
    auto packet = new Packet(name);

    if (!isRtr && payloadLength > 0) {
        std::vector<uint8_t> data(payloadLength, fillByte);
        auto payload = makeShared<BytesChunk>(data);
        payload->addTag<CreationTimeTag>()->setCreationTime(simTime());
        packet->insertAtBack(payload);
    }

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
        req->setFrameFormat(frameFormat);
        req->setCanId(canId);
        req->setRtr(isRtr);
        req->setBrs(brs);
        req->setVcid(vcid);
        req->setSdt(sdt);
        req->setAf(af);
        req->setDlc(isRtr ? static_cast<uint16_t>(payloadLength) : CanBitTiming::lengthToDlc(frameFormat, static_cast<uint16_t>(payloadLength)));

        packet->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(&can::protocol);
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

    auto packet = check_and_cast<Packet *>(msg);
    ++numReceived;
    emit(packetReceivedSignal, packet);

    if (autoReplyRtr) {
        if (auto ind = packet->findTag<CanInd>()) {
            if (ind->getRtr() && ind->getCanId() == canId)
                sendCanFrame(true, false);
        }
    }
    delete packet;
}

} // namespace can
} // namespace inet
