//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <memory>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/someip/SomeIpMessage.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::someip {

class SomeIpApp : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    UdpSocket discoverySocket;
    UdpSocket methodSocket;
    int closingSockets = 0;
    bool provider = false;
    int discoveryPort = 0;
    int localPort = 0;
    L3Address peer;
    int methodPort = 0;
    SomeIpMessage settings;
    uint16_t discoverySession = 0;
    uint16_t rpcSession = 0;
    bool reboot = true;
    simtime_t requestedAt;
    cMessage *findTimer = nullptr;
    cMessage *expireTimer = nullptr;
    cMessage *timeoutTimer = nullptr;
    const simsignal_t availableSignal = registerSignal("serviceAvailable");
    const simsignal_t roundTripSignal = registerSignal("rpcRoundTripTime");
    const simsignal_t timeoutSignal = registerSignal("rpcTimeout");

    uint32_t readPositive(const char *name, uint32_t maximum)
    {
        auto value = par(name).intValue();
        if (value <= 0 || value > maximum)
            throw cRuntimeError("Expected %s between 1 and %u", name, maximum);
        return value;
    }

    void transmit(UdpSocket& socket, const char *name, const SomeIpMessage& message, const L3Address& address, int port)
    {
        auto packet = new Packet(name);
        packet->insertAtBack(makeShared<BytesChunk>(message.encode()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, address, port);
    }

    void sendDiscovery(const L3Address& address, Ipv4Address endpoint = Ipv4Address())
    {
        if (++discoverySession == 0) {
            discoverySession = 1;
            reboot = false;
        }
        auto message = settings;
        message.kind = provider ? SomeIpMessage::OFFER : SomeIpMessage::FIND;
        message.session = discoverySession;
        message.reboot = reboot;
        message.endpoint = endpoint;
        message.port = localPort;
        transmit(discoverySocket, provider ? "OfferService" : "FindService", message, address, discoveryPort);
    }

    void callMethod(int port)
    {
        methodPort = port;
        auto request = settings;
        request.kind = SomeIpMessage::REQUEST;
        if (++rpcSession == 0)
            rpcSession = 1;
        request.session = rpcSession;
        requestedAt = simTime();
        transmit(methodSocket, "SOME-IP-request", request, peer, methodPort);
        scheduleAfter(par("rpcTimeout"), timeoutTimer);
    }

    void processDiscovery(const SomeIpMessage& message, const L3Address& source, const L3Address& destination)
    {
        if (message.instance != settings.instance)
            return;
        if (provider && message.kind == SomeIpMessage::FIND)
            sendDiscovery(source, destination.toIpv4());
        else if (!provider && message.kind == SomeIpMessage::OFFER && source == peer &&
                 source.toIpv4() == message.endpoint && findTimer->isScheduled())
        {
            cancelEvent(findTimer);
            scheduleAfter(SimTime(message.ttl, SIMTIME_S), expireTimer);
            emit(availableSignal, true);
            callMethod(message.port);
        }
    }

    void processMethod(SomeIpMessage& message, const L3Address& source, int port)
    {
        if (message.method != settings.method)
            return;
        if (provider && message.kind == SomeIpMessage::REQUEST && !par("suppressResponse").boolValue()) {
            message.kind = SomeIpMessage::RESPONSE;
            transmit(methodSocket, "SOME-IP-response", message, source, port);
        }
        else if (!provider && message.kind == SomeIpMessage::RESPONSE && timeoutTimer->isScheduled() &&
                 source == peer && port == methodPort && message.session == rpcSession &&
                 message.client == settings.client && message.argument == settings.argument)
        {
            cancelEvent(timeoutTimer);
            emit(roundTripSignal, simTime() - requestedAt);
        }
    }

    void cancelTimers()
    {
        cancelEvent(findTimer);
        cancelEvent(timeoutTimer);
        if (expireTimer->isScheduled()) {
            cancelEvent(expireTimer);
            emit(availableSignal, false);
        }
    }

  protected:
    virtual void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            provider = par("provider");
            discoveryPort = readPositive("discoveryPort", 65535);
            localPort = readPositive("localPort", 65535);
            settings.service = readPositive("serviceId", 0xFFFD);
            settings.instance = readPositive("instanceId", 0xFFFE);
            settings.method = readPositive("methodId", 0x7FFE);
            settings.client = readPositive("clientId", 65535);
            settings.ttl = readPositive("ttlSeconds", 0xFFFFFE);
            auto argument = par("argument").intValue();
            if (argument < 0 || argument > UINT32_MAX || localPort == discoveryPort)
                throw cRuntimeError("SOME/IP requires a uint32 argument and distinct discovery and method ports");
            settings.argument = argument;
            if (par("startDelay").doubleValue() < 0 || SimTime(par("findInterval")) <= SIMTIME_ZERO ||
                SimTime(par("rpcTimeout")) <= SIMTIME_ZERO)
                throw cRuntimeError("Expected nonnegative start delay and positive discovery and RPC timer intervals");
            findTimer = new cMessage("findService");
            expireTimer = new cMessage("offerExpiry");
            timeoutTimer = new cMessage("rpcTimeout");
        }
    }

    virtual void handleStartOperation(LifecycleOperation *operation) override
    {
        for (auto socket : {&discoverySocket, &methodSocket}) {
            socket->setOutputGate(gate("socketOut"));
            socket->setCallback(this);
            socket->bind(socket == &discoverySocket ? discoveryPort : localPort);
        }
        // Keep the RPC counter across restarts so an in-flight reply to
        // the previous call cannot complete the first call after startup.
        discoverySession = 0;
        reboot = true;
        if (!provider)
            scheduleAfter(par("startDelay"), findTimer);
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override
    {
        cancelTimers();
        closingSockets = 2;
        discoverySocket.close();
        methodSocket.close();
        delayActiveOperationFinish(par("stopOperationTimeout"));
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        cancelTimers();
        for (auto socket : {&discoverySocket, &methodSocket}) {
            if (operation->getRootModule() != getContainingNode(this))
                socket->destroy();
            socket->setCallback(nullptr);
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == findTimer) {
            peer = L3AddressResolver().resolve(par("discoveryAddress"), L3AddressResolver::ADDR_IPv4);
            if (peer.isUnspecified() || peer.isMulticast() || peer.isBroadcast())
                throw cRuntimeError("SOME/IP discovery requires an IPv4 unicast peer");
            sendDiscovery(peer);
            scheduleAfter(par("findInterval"), findTimer);
        }
        else if (message == expireTimer) {
            emit(availableSignal, false);
            if (timeoutTimer->isScheduled()) {
                cancelEvent(timeoutTimer);
                emit(timeoutSignal, static_cast<long>(rpcSession));
            }
            scheduleAt(simTime(), findTimer);
        }
        else if (message == timeoutTimer)
            emit(timeoutSignal, static_cast<long>(rpcSession));
        else if (discoverySocket.belongsToSocket(message))
            discoverySocket.processMessage(message);
        else
            methodSocket.processMessage(message);
    }

    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override
    {
        std::unique_ptr<Packet> owned(packet);
        if (operationalState != State::OPERATING)
            return;
        emit(packetReceivedSignal, packet);
        const auto& addresses = packet->getTag<L3AddressInd>();
        const auto& source = addresses->getSrcAddress();
        int port = packet->getTag<L4PortInd>()->getSrcPort();
        auto size = packet->getDataLength();
        if (source.getType() != L3Address::IPv4 || (size != B(20) && size != B(44) && size != B(56)))
            return;
        SomeIpMessage message;
        if (!message.decode(packet->peekDataAsBytes()->getBytes()) || message.service != settings.service)
            return;
        if (socket == &discoverySocket && port == discoveryPort)
            processDiscovery(message, source, addresses->getDestAddress());
        else if (socket == &methodSocket)
            processMethod(message, source, port);
    }

    virtual void socketErrorArrived(UdpSocket *, Indication *indication) override
    {
        EV_WARN << "UDP error during SOME/IP transaction: " << indication->getName() << endl;
        delete indication;
    }

    virtual void socketClosed(UdpSocket *) override
    {
        if (operationalState == State::STOPPING_OPERATION && --closingSockets == 0)
            startActiveOperationExtraTimeOrFinish(par("stopOperationExtraTime"));
    }

  public:
    virtual ~SomeIpApp()
    {
        cancelAndDelete(findTimer);
        cancelAndDelete(expireTimer);
        cancelAndDelete(timeoutTimer);
    }
};

Define_Module(SomeIpApp);

} // namespace inet::someip
