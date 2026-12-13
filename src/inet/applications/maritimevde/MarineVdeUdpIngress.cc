// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/applications/maritimevde/MarineVdeUdpBinding.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Hands each incoming UDP datagram to the colocated terrestrial VDE gateway.
 */
class MarineVdeUdpIngress : public cSimpleModule, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    cGate *terGateway = nullptr;
    int64_t transferred = 0;
    int64_t socketErrors = 0;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override { socket.processMessage(message); }
    virtual void finish() override;
    virtual void socketDataArrived(UdpSocket *, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *, Indication *indication) override;
    virtual void socketClosed(UdpSocket *) override {}
};

Define_Module(MarineVdeUdpIngress);

void MarineVdeUdpIngress::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        auto target = getModuleByPath(par("terGatewayModule"));
        if (!target || !target->hasGate("localIn"))
            throw cRuntimeError("Invalid UDP ingress TER gateway module");
        terGateway = target->gate("localIn");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(maritimevde::resolveIpv4(par("localAddress")), maritimevde::readPort(par("localPort")));
    }
}

void MarineVdeUdpIngress::socketDataArrived(UdpSocket *, Packet *packet)
{
    emit(packetReceivedSignal, packet);
    sendDirect(packet, terGateway);
    transferred++;
}

void MarineVdeUdpIngress::socketErrorArrived(UdpSocket *, Indication *indication)
{
    socketErrors++;
    delete indication;
}

void MarineVdeUdpIngress::finish()
{
    recordScalar("transferred", transferred);
    recordScalar("socketErrors", socketErrors);
}

} // namespace inet
