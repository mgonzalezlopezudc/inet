//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/contract/btp/BtpSocket.h"

#include "inet/common/socket/SocketTag_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"
#include "inet/transportlayer/contract/btp/IBtpSocketService.h"

namespace inet {

BtpSocket::BtpSocket() : socketId(getActiveSimulationOrEnvir()->getUniqueNumber())
{
}

BtpSocket::~BtpSocket()
{
    close();
}

void BtpSocket::setOutputGate(cGate *gate)
{
    if (open)
        throw cRuntimeError("Cannot change the output gate of a bound BTP socket");
    outputGate = gate;
}

void BtpSocket::bind(int localPort)
{
    if (open || !outputGate || localPort <= 0 || localPort > UINT16_MAX)
        throw cRuntimeError("BTP socket requires an output gate and an unused valid local port");
    if (wasBound)
        socketId = getActiveSimulationOrEnvir()->getUniqueNumber();
    auto peerGate = outputGate->getPathEndGate();
    auto peer = peerGate->getOwnerModule();
    auto service = check_and_cast<IBtpSocketService *>(peer);
    service->bindSocket(peerGate, localPort, socketId);
    inputGate = peerGate;
    transport = peer;
    open = true;
    wasBound = true;
}

void BtpSocket::sendTo(Packet *packet, int destinationPort, bool interactive, int sourcePort, int destinationPortInfo)
{
    prepareDatagram(packet, destinationPort, interactive, sourcePort, destinationPortInfo);
    send(packet);
}

void BtpSocket::prepareDatagram(Packet *packet, int destinationPort, bool interactive, int sourcePort, int destinationPortInfo)
{
    if (destinationPort <= 0 || destinationPort > UINT16_MAX || sourcePort < 0 || sourcePort > UINT16_MAX ||
        destinationPortInfo < 0 || destinationPortInfo > UINT16_MAX)
        throw cRuntimeError("Invalid BTP port or destination-port information");
    auto request = packet->addTagIfAbsent<BtpReq>();
    request->setInteractive(interactive);
    request->setSourcePort(sourcePort);
    request->setDestinationPort(destinationPort);
    request->setDestinationPortInfo(destinationPortInfo);
}

void BtpSocket::send(Packet *packet)
{
    if (!open || !transport)
        throw cRuntimeError("Cannot send on a closed BTP socket");
    packet->addTagIfAbsent<SocketReq>()->setSocketId(socketId);
    check_and_cast<cSimpleModule *>(outputGate->getOwnerModule())->send(packet, outputGate);
}

bool BtpSocket::belongsToSocket(cMessage *message) const
{
    auto packet = dynamic_cast<Packet *>(message);
    auto indication = packet ? packet->findTag<SocketInd>() : nullptr;
    return indication && indication->getSocketId() == socketId;
}

void BtpSocket::processMessage(cMessage *message)
{
    auto packet = check_and_cast<Packet *>(message);
    if (!packet->findTag<SocketInd>())
        throw cRuntimeError("BTP socket message lacks a socket indication");
    if (!open || !belongsToSocket(message)) {
        delete packet;
        return;
    }
    if (callback) {
        callback->socketDataArrived(this, packet, *packet->getTag<BtpInd>());
    }
    else
        delete message;
}

void BtpSocket::close()
{
    if (open && transport)
        check_and_cast<IBtpSocketService *>(transport.get())->closeSocket(inputGate, socketId);
    open = false;
    inputGate = nullptr;
    transport = nullptr;
}

} // namespace inet
