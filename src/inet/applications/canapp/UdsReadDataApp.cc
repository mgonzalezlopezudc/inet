// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/canapp/UdsReadDataApp.h"

#include <algorithm>
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/isotp/IsoTpProtocol.h"
#include "inet/transportlayer/contract/isotp/IsoTpTag_m.h"

namespace inet {
namespace can {

Define_Module(UdsReadDataApp);

UdsReadDataApp::~UdsReadDataApp() { cancelAndDelete(requestTimer); }

void UdsReadDataApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        txCanId = par("txCanId"); rxCanId = par("rxCanId");
        dataIdentifier = par("dataIdentifier"); valueByte = par("valueByte"); server = par("server");
        if (txCanId <= 0 || txCanId > 0x7ff || rxCanId <= 0 || rxCanId > 0x7ff ||
            dataIdentifier < 0 || dataIdentifier > 0xffff || valueByte < 0 || valueByte > 255)
            throw cRuntimeError("Invalid UDS CAN identifier, DID or value");
        requestTimer = new cMessage("request");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER)
        registerProtocol(isotp::protocol, gate("socketOut"), gate("socketIn"));
}

void UdsReadDataApp::handleStartOperation(LifecycleOperation *)
{
    if (!server)
        scheduleAt(std::max(simTime(), SimTime(par("requestTime"))), requestTimer);
}

void UdsReadDataApp::handleStopOperation(LifecycleOperation *) { cancelEvent(requestTimer); }
void UdsReadDataApp::handleCrashOperation(LifecycleOperation *) { cancelEvent(requestTimer); }

void UdsReadDataApp::sendPayload(const std::vector<uint8_t>& bytes)
{
    auto packet = new Packet("uds");
    packet->insertAtBack(makeShared<BytesChunk>(bytes));
    auto req = packet->addTag<isotp::IsoTpReq>();
    req->setTxCanId(txCanId);
    req->setRxCanId(rxCanId);
    packet->addTag<DispatchProtocolReq>()->setProtocol(&isotp::protocol);
    emit(registerSignal("packetSent"), packet);
    send(packet, "socketOut");
}

void UdsReadDataApp::handleMessageWhenUp(cMessage *message)
{
    if (message == requestTimer) {
        sendPayload({0x22, uint8_t(dataIdentifier >> 8), uint8_t(dataIdentifier)});
        return;
    }
    auto packet = check_and_cast<Packet *>(message);
    auto indication = packet->findTag<isotp::IsoTpInd>();
    if (indication && indication->getRxCanId() == (uint32_t)rxCanId) {
        emit(registerSignal("packetReceived"), packet);
        auto bytes = packet->peekDataAsBytes()->getBytes();
        if (!server && bytes.size() == 4 && bytes[0] == 0x62 &&
            ((bytes[1] << 8) | bytes[2]) == dataIdentifier)
            EV_INFO << "UDS positive response for configured DID, value " << (int)bytes[3] << endl;
        else if (!server && bytes.size() == 3 && bytes[0] == 0x7f && bytes[1] == 0x22)
            EV_INFO << "UDS negative response code " << (int)bytes[2] << endl;
        if (server && !bytes.empty() && bytes[0] == 0x22) {
            if (bytes.size() != 3)
                sendPayload({0x7f, 0x22, 0x13});
            else if (((bytes[1] << 8) | bytes[2]) != dataIdentifier)
                sendPayload({0x7f, 0x22, 0x31});
            else
                sendPayload({0x62, bytes[1], bytes[2], uint8_t(valueByte)});
        }
    }
    delete packet;
}

} // namespace can
} // namespace inet
