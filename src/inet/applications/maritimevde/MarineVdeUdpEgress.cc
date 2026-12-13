// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/applications/maritimevde/MarineVdeUdpBinding.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Sends records received over terrestrial VDE to the final UDP observation sink.
 */
class MarineVdeUdpEgress : public cSimpleModule, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    L3Address destination;
    int destinationPort = -1;
    int64_t submitted = 0;
    int64_t socketErrors = 0;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void finish() override;
    virtual void socketDataArrived(UdpSocket *, Packet *packet) override { delete packet; }
    virtual void socketErrorArrived(UdpSocket *, Indication *indication) override;
    virtual void socketClosed(UdpSocket *) override {}
};

Define_Module(MarineVdeUdpEgress);

void MarineVdeUdpEgress::initialize(int stage)
{
    if (stage == INITSTAGE_APPLICATION_LAYER) {
        destination = maritimevde::resolveIpv4(par("destAddress"));
        destinationPort = maritimevde::readPort(par("destPort"));
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(maritimevde::resolveIpv4(par("outputAddress")), maritimevde::readPort(par("outputPort")));
    }
}

void MarineVdeUdpEgress::handleMessage(cMessage *message)
{
    if (message->arrivedOn("localIn")) {
        auto packet = check_and_cast<Packet *>(message);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        emit(packetSentSignal, packet);
        socket.sendTo(packet, destination, destinationPort);
        submitted++;
    }
    else
        socket.processMessage(message);
}

void MarineVdeUdpEgress::socketErrorArrived(UdpSocket *, Indication *indication)
{
    socketErrors++;
    delete indication;
}

void MarineVdeUdpEgress::finish()
{
    recordScalar("submitted", submitted);
    recordScalar("socketErrors", socketErrors);
}

} // namespace inet
