//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationGateway.h"
#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Passes unique local depth-based routing deliveries to a colocated observation gateway.
 */
class MarineDbrObservationAdapter : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    int gatewayModuleId = -1;
    L3Address gatewayAddress;
    int gatewayPort = -1;
    int maxPayloadBytes = 0;
    simtime_t maxAge;
    bool accepting = false;
    int64_t handedOff = 0;
    int64_t refused = 0;
    int64_t discardedWhileDown = 0;

  protected:
    void initialize(int stage) override;
    void handleStartOperation(LifecycleOperation *) override;
    void handleStopOperation(LifecycleOperation *) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void handleMessageWhenUp(cMessage *message) override;
    void handleMessageWhenDown(cMessage *message) override;
    void socketDataArrived(UdpSocket *, Packet *packet) override { delete packet; }
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void socketClosed(UdpSocket *) override;
    void finish() override;
};

Define_Module(MarineDbrObservationAdapter);

static const simsignal_t observationHandoffSignal = cComponent::registerSignal("observationHandoff");

void MarineDbrObservationAdapter::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage != INITSTAGE_LOCAL)
        return;
    const auto start = gate("observationIn")->getPathStartGate();
    const auto forwarder = dynamic_cast<UnderwaterForwarder *>(start->getOwnerModule());
    const auto gateway = dynamic_cast<MarineObservationGateway *>(getModuleByPath(par("gatewayModule").stringValue()));
    if (!forwarder || !gateway || start != forwarder->gate("observationOut") ||
        getContainingNode(forwarder) != getContainingNode(this) || getContainingNode(gateway) != getContainingNode(this))
        throw cRuntimeError("DBR observation adapter requires a colocated sink and gateway");
    gatewayModuleId = gateway->getId();
    for (auto path = start; path != gate("observationIn"); path = path->getNextGate())
        if (path->getChannel())
            throw cRuntimeError("DBR observation handoff must be a direct zero-delay path");
    maxAge = forwarder->par("maxAge");
    const simtime_t gatewayAge = gateway->par("maxRecordAge");
    if (maxAge <= SIMTIME_ZERO || gatewayAge != maxAge || !forwarder->par("sink").boolValue() ||
        std::string(forwarder->par("algorithm").stringValue()) != "dbr")
        throw cRuntimeError("DBR sink and observation gateway must have matching finite age limits");
    maxPayloadBytes = gateway->par("maxPayloadBytes").intValue();
    gatewayPort = gateway->par("localPort").intValue();
    if (maxPayloadBytes < 0 || gatewayPort <= 0 || gatewayPort > 65535)
        throw cRuntimeError("Invalid local observation gateway configuration");
}

void MarineDbrObservationAdapter::handleStartOperation(LifecycleOperation *)
{
    const auto gateway = check_and_cast<MarineObservationGateway *>(getSimulation()->getModule(gatewayModuleId));
    gatewayAddress = L3AddressResolver().resolve(gateway->par("localAddress").stringValue());
    const auto interfaceTable = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
    if (getContainingNode(check_and_cast<cModule *>(interfaceTable)) != getContainingNode(this) ||
        gatewayAddress.getType() != L3Address::IPv4 || gatewayAddress.isUnspecified() ||
        gatewayAddress.isMulticast() || gatewayAddress.isBroadcast() || !interfaceTable->isLocalAddress(gatewayAddress))
        throw cRuntimeError("DBR observation gateway requires an IPv4 address local to this node");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(gatewayAddress, -1);
    accepting = true;
}

void MarineDbrObservationAdapter::handleStopOperation(LifecycleOperation *)
{
    accepting = false;
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineDbrObservationAdapter::handleCrashOperation(LifecycleOperation *operation)
{
    accepting = false;
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineDbrObservationAdapter::handleMessageWhenUp(cMessage *message)
{
    if (!message->arrivedOn("observationIn")) {
        socket.processMessage(message);
        return;
    }
    const std::unique_ptr<cMessage> owner(message);
    const auto indication = check_and_cast<UnderwaterObservationIndication *>(message);
    if (!accepting || indication->expiry <= simTime() || indication->created > simTime() ||
        indication->created < SIMTIME_ZERO || maxAge > SimTime::getMaxTime() - indication->created ||
        indication->created + maxAge != indication->expiry) {
        ++refused;
        return;
    }
    auto packet = std::make_unique<Packet>("DBR observation handoff", makeShared<BytesChunk>(indication->payload));
    simtime_t creation;
    const auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), creation);
    if (!header || header->getSourceId() != indication->originId || header->getSequence() != indication->sequence ||
        creation != indication->created) {
        ++refused;
        return;
    }
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    std::unique_ptr<Packet> observation(hasListeners(observationHandoffSignal) ? packet->dup() : nullptr);
    socket.sendTo(packet.release(), gatewayAddress, gatewayPort);
    ++handedOff;
    if (observation)
        emit(observationHandoffSignal, observation.get());
}

void MarineDbrObservationAdapter::handleMessageWhenDown(cMessage *message)
{
    if (message->arrivedOn("observationIn"))
        ++discardedWhileDown;
    delete message;
}

void MarineDbrObservationAdapter::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineDbrObservationAdapter::finish()
{
    ApplicationBase::finish();
    recordScalar("handedOff", handedOff);
    recordScalar("refused", refused);
    recordScalar("discardedWhileDown", discardedWhileDown);
}

} // namespace inet
