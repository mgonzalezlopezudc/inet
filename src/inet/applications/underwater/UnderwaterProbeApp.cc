// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>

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
    simtime_t inductionTimeout;
    int probePort = -1;
    uint32_t sequence = 0;
    int probing = 0;
    int selected = 0;
    simsignal_t selectionSignal = SIMSIGNAL_NULL;
    simsignal_t bearerSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            timeout = par("probeTimeout");
            inductionTimeout = par("inductionProbeTimeout");
            auto port = par("probePort").intValue();
            if (timeout <= SIMTIME_ZERO || inductionTimeout < SIMTIME_ZERO || port < 1 || port > 65535 || port == destPort)
                throw cRuntimeError("Expected positive probeTimeout and a separate valid probePort");
            probePort = port;
            deadline = new cMessage("probeDeadline");
            selectionSignal = registerSignal("opticalSelected");
            bearerSignal = registerSignal("bearerSelected");
        }
    }

    virtual void processStart() override
    {
        destAddresses.clear();
        destAddressStr.clear();
        auto count = cStringTokenizer(par("destAddresses").stringValue()).asVector().size();
        if (count != (inductionTimeout > SIMTIME_ZERO ? 3 : 2))
            throw cRuntimeError("Expected optical, acoustic and optionally induction destinations in that order");
        UdpBasicApp::processStart();
    }

    virtual void sendPacket() override
    {
        for (size_t i = 0; i < destAddresses.size(); ++i)
            if (destAddresses[i].isUnspecified() ||
                std::find(destAddresses.begin(), destAddresses.begin() + i, destAddresses[i]) != destAddresses.begin() + i)
                throw cRuntimeError("Expected distinct resolved destinations");
        if (deadline->isScheduled())
            throw cRuntimeError("Observation intervals must exceed the combined probe timeouts");
        if (++sequence == 0)
            throw cRuntimeError("Optical probe sequence exhausted");
        sendProbe(0, timeout);
    }

    void sendProbe(int bearer, simtime_t probeTimeout)
    {
        probing = bearer;
        auto probe = new Packet(bearer == 0 ? "opticalProbe" : "inductionProbe");
        auto token = makeShared<ApplicationPacket>();
        token->setChunkLength(B(8));
        token->setSequenceNumber(sequence);
        probe->insertAtBack(token);
        scheduleAfter(probeTimeout, deadline);
        socket.sendTo(probe, destAddresses[bearer], probePort);
    }

    virtual L3Address chooseDestAddr() override { return destAddresses[selected]; }

    void sendObservation(int bearer)
    {
        selected = bearer;
        emit(selectionSignal, selected == 0);
        emit(bearerSignal, static_cast<intval_t>(selected));
        UdpBasicApp::sendPacket();
    }

    virtual void processPacket(Packet *packet) override
    {
        if (deadline->isScheduled() && simTime() < deadline->getArrivalTime() &&
            packet->getTag<L3AddressInd>()->getSrcAddress() == destAddresses[probing] &&
            packet->getTag<L4PortInd>()->getSrcPort() == probePort && packet->getDataLength() == B(8)) {
            auto token = packet->peekAtFront<ApplicationPacket>(B(8), Chunk::PF_ALLOW_NULLPTR);
            if (token && token->getSequenceNumber() == sequence) {
                cancelEvent(deadline);
                sendObservation(probing);
            }
        }
        delete packet;
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == deadline) {
            if (probing == 0 && inductionTimeout > SIMTIME_ZERO)
                sendProbe(2, inductionTimeout);
            else
                sendObservation(1);
        }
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
