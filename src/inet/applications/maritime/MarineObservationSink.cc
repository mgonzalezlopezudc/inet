// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationSink.h"

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet {

Define_Module(MarineObservationSink);

static simsignal_t uniqueSignal = cComponent::registerSignal("unique");
static simsignal_t duplicatesSignal = cComponent::registerSignal("duplicates");
static simsignal_t conflictsSignal = cComponent::registerSignal("conflicts");
static simsignal_t malformedSignal = cComponent::registerSignal("malformed");
static simsignal_t uniquePayloadBytesSignal = cComponent::registerSignal("uniquePayloadBytes");
static simsignal_t observationDelaySignal = cComponent::registerSignal("observationDelay");

void MarineObservationSink::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto limit = par("maxPayloadBytes").intValue();
        if (limit < 0 || limit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES)
            throw cRuntimeError("Invalid maxPayloadBytes");
        maxPayloadBytes = limit;
    }
}

void MarineObservationSink::handleStartOperation(LifecycleOperation *)
{
    const char *address = par("localAddress");
    auto port = par("localPort").intValue();
    auto localAddress = *address ? L3AddressResolver().resolve(address) : L3Address();
    if ((*address && (localAddress.getType() != L3Address::IPv4 || localAddress.isUnspecified())) ||
        port <= 0 || port > 65535)
        throw cRuntimeError("Invalid observation sink IPv4 socket binding");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(localAddress, port);
    accepting = true;
}

void MarineObservationSink::handleMessageWhenUp(cMessage *message)
{
    socket.processMessage(message);
}

void MarineObservationSink::handleStopOperation(LifecycleOperation *)
{
    accepting = false;
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationSink::handleCrashOperation(LifecycleOperation *operation)
{
    accepting = false;
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineObservationSink::socketDataArrived(UdpSocket *, Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    if (!accepting)
        return;
    simtime_t creationTime;
    auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), creationTime);
    Ptr<const BytesChunk> bytes;
    if (header != nullptr) {
        try {
            bytes = packet->peekDataAsBytes();
        }
        catch (const cRuntimeError&) {
            // The data could not be represented as an observation wire record.
        }
    }
    if (bytes == nullptr) {
        malformed++;
        emit(malformedSignal, 1L);
        return;
    }

    received++;
    auto identity = std::make_pair(header->getSourceId(), header->getSequence());
    auto [first, inserted] = firstRecords.try_emplace(identity, bytes);
    if (inserted) {
        auto payloadBytes = header->getPayloadLength();
        uniquePayloadBytes += payloadBytes;
        emit(uniqueSignal, 1L);
        emit(uniquePayloadBytesSignal, static_cast<intval_t>(payloadBytes));
        emit(observationDelaySignal, simTime() - creationTime);
    }
    else {
        duplicates++;
        bool conflict = bytes->getBytes() != first->second->getBytes();
        if (conflict)
            conflicts++;
        emit(duplicatesSignal, 1L);
        if (conflict)
            emit(conflictsSignal, 1L);
    }
    emit(packetReceivedSignal, packet);
}

void MarineObservationSink::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
}

void MarineObservationSink::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineObservationSink::finish()
{
    ApplicationBase::finish();
    recordScalar("received", received);
    recordScalar("unique", firstRecords.size());
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("malformed", malformed);
    recordScalar("uniquePayloadBytes", uniquePayloadBytes);
    ASSERT(received == static_cast<int64_t>(firstRecords.size()) + duplicates);
}

} // namespace inet
