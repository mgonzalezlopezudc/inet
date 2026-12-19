// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/udpapp/UdpBasicApp.h"

#include "inet/applications/base/ApplicationPacket_m.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Tests two-way optical reachability before choosing the observation subnet.
 */
class UnderwaterProbeApp : public UdpBasicApp
{
  protected:
    cMessage *deadline = nullptr;
    simtime_t timeout;
    int probePort = -1;
    uint32_t sequence = 0;
    bool optical = false;
    simsignal_t selectionSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            timeout = par("probeTimeout");
            auto port = par("probePort").intValue();
            if (timeout <= SIMTIME_ZERO || port < 1 || port > 65535 || port == destPort)
                throw cRuntimeError("Expected positive probeTimeout and a separate valid probePort");
            probePort = port;
            deadline = new cMessage("probeDeadline");
            selectionSignal = registerSignal("opticalSelected");
        }
    }

    virtual void processStart() override
    {
        destAddresses.clear();
        destAddressStr.clear();
        if (cStringTokenizer(par("destAddresses").stringValue()).asVector().size() != 2)
            throw cRuntimeError("Expected optical and acoustic destinations in that order");
        UdpBasicApp::processStart();
    }

    virtual void sendPacket() override
    {
        if (destAddresses[0].isUnspecified() || destAddresses[1].isUnspecified() || destAddresses[0] == destAddresses[1])
            throw cRuntimeError("Expected two distinct resolved destinations");
        if (deadline->isScheduled())
            throw cRuntimeError("Observation intervals must exceed probeTimeout");
        if (++sequence == 0)
            throw cRuntimeError("Optical probe sequence exhausted");
        auto probe = new Packet("opticalProbe");
        auto token = makeShared<ApplicationPacket>();
        token->setChunkLength(B(8));
        token->setSequenceNumber(sequence);
        probe->insertAtBack(token);
        scheduleAfter(timeout, deadline);
        socket.sendTo(probe, destAddresses[0], probePort);
    }

    virtual L3Address chooseDestAddr() override { return destAddresses[optical ? 0 : 1]; }

    void sendObservation(bool useOptical)
    {
        optical = useOptical;
        emit(selectionSignal, optical);
        UdpBasicApp::sendPacket();
    }

    virtual void processPacket(Packet *packet) override
    {
        if (deadline->isScheduled() && simTime() < deadline->getArrivalTime() &&
            packet->getTag<L3AddressInd>()->getSrcAddress() == destAddresses[0] &&
            packet->getTag<L4PortInd>()->getSrcPort() == probePort && packet->getDataLength() == B(8)) {
            auto token = packet->peekAtFront<ApplicationPacket>(B(8), Chunk::PF_ALLOW_NULLPTR);
            if (token && token->getSequenceNumber() == sequence) {
                cancelEvent(deadline);
                sendObservation(true);
            }
        }
        delete packet;
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == deadline)
            sendObservation(false);
        else
            UdpBasicApp::handleMessageWhenUp(msg);
    }

    virtual void processStop() override
    {
        cancelEvent(deadline);
        UdpBasicApp::processStop();
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override
    {
        cancelEvent(deadline);
        UdpBasicApp::handleStopOperation(operation);
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        cancelEvent(deadline);
        UdpBasicApp::handleCrashOperation(operation);
    }

  public:
    virtual ~UnderwaterProbeApp() { cancelAndDelete(deadline); }
};

Define_Module(UnderwaterProbeApp);

} // namespace inet
