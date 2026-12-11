// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationSource.h"

#include <limits>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet {

Define_Module(MarineObservationSource);

static simsignal_t generatedSignal = cComponent::registerSignal("generated");

MarineObservationSource::~MarineObservationSource()
{
    cancelAndDelete(sendTimer);
}

void MarineObservationSource::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto configuredSourceId = par("sourceId").intValue();
        if (configuredSourceId <= 0 || configuredSourceId > std::numeric_limits<uint32_t>::max())
            throw cRuntimeError("sourceId must be a nonzero 32-bit unsigned integer");
        sourceId = configuredSourceId;
        auto lengthLimit = par("maxPayloadBytes").intValue();
        auto bytes = par("payload").stdstringValue();
        if (lengthLimit < 0 || lengthLimit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES ||
            bytes.size() > static_cast<uint64_t>(lengthLimit))
            throw cRuntimeError("Observation payload exceeds the configured IPv4 payload budget");
        if (!bytes.empty())
            payload = makeShared<BytesChunk>(std::vector<uint8_t>(bytes.begin(), bytes.end()));
        startTime = par("startTime");
        sendInterval = par("sendInterval");
        remaining = par("recordCount").intValue();
        if (startTime < SIMTIME_ZERO || sendInterval <= SIMTIME_ZERO || remaining < 0)
            throw cRuntimeError("Invalid observation start time, send interval or record count");
        sendTimer = new cMessage("send observation");
    }
}

void MarineObservationSource::handleStartOperation(LifecycleOperation *)
{
    auto address = L3AddressResolver().resolve(par("localAddress"));
    destination = L3AddressResolver().resolve(par("destAddress"));
    auto localPort = par("localPort").intValue();
    auto remotePort = par("destPort").intValue();
    if (address.getType() != L3Address::IPv4 || address.isUnspecified() ||
        destination.getType() != L3Address::IPv4 || destination.isUnspecified() ||
        localPort <= 0 || localPort > 65535 || remotePort <= 0 || remotePort > 65535)
        throw cRuntimeError("Invalid observation source IPv4 socket bindings");
    destinationPort = remotePort;
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(address, localPort);
    if (remaining > 0)
        scheduleAt(std::max(startTime, simTime()), sendTimer);
}

void MarineObservationSource::handleMessageWhenUp(cMessage *message)
{
    if (message != sendTimer) {
        socket.processMessage(message);
        return;
    }
    auto creationTime = MarineObservationCodec::encodeTimestamp(simTime());
    if (!creationTime || nextSequence == std::numeric_limits<uint64_t>::max())
        throw cRuntimeError("Observation creation time or next sequence is outside the wire format");
    auto header = makeShared<MarineObservationHeader>();
    header->setSourceId(sourceId);
    header->setSequence(nextSequence++);
    header->setCreationTimeNs(*creationTime);
    header->setPayloadLength(payload ? payload->getChunkLength().get<B>() : 0);
    auto packet = new Packet("observation", header);
    if (payload)
        packet->insertAtBack(payload);
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    emit(packetSentSignal, packet);
    socket.sendTo(packet, destination, destinationPort);
    emit(generatedSignal, 1L);
    remaining--;
    if (remaining > 0 && sendInterval <= SimTime::getMaxTime() - simTime())
        scheduleAfter(sendInterval, sendTimer);
}

void MarineObservationSource::handleStopOperation(LifecycleOperation *)
{
    cancelEvent(sendTimer);
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationSource::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(sendTimer);
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineObservationSource::socketDataArrived(UdpSocket *, Packet *packet)
{
    delete packet;
}

void MarineObservationSource::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
}

void MarineObservationSource::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineObservationSource::finish()
{
    ApplicationBase::finish();
    recordScalar("generated", nextSequence);
}

} // namespace inet
