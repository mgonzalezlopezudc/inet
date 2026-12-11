// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritimejanus/MarineJanusUdpForwarder.h"

#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet::maritimejanus {

Define_Module(MarineJanusUdpForwarder);

static const simsignal_t localSubmittedSignal = cComponent::registerSignal("localSubmitted");
static const simsignal_t socketErrorSignal = cComponent::registerSignal("socketError");

void MarineJanusUdpForwarder::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_APPLICATION_LAYER) {
        auto localAddress = L3AddressResolver().resolve(par("localAddress"));
        destination = L3AddressResolver().resolve(par("destAddress"));
        auto localPort = par("localPort").intValue();
        auto remotePort = par("destPort").intValue();
        if (localAddress.getType() != L3Address::IPv4 || localAddress.isUnspecified() ||
            destination.getType() != L3Address::IPv4 || destination.isUnspecified() ||
            localPort <= 0 || localPort > 65535 || remotePort <= 0 || remotePort > 65535)
            throw cRuntimeError("Invalid JANUS forwarder IPv4 socket bindings");
        destinationPort = remotePort;
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(localAddress, localPort);
    }
}

void MarineJanusUdpForwarder::handleMessage(cMessage *message)
{
    if (message->arrivedOn("localIn")) {
        auto packet = check_and_cast<Packet *>(message);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        socket.sendTo(packet, destination, destinationPort);
        emit(localSubmittedSignal, 1L);
    }
    else
        socket.processMessage(message);
}

void MarineJanusUdpForwarder::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
    emit(socketErrorSignal, 1L);
}

} // namespace inet::maritimejanus
