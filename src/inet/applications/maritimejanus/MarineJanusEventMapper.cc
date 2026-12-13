// SPDX-License-Identifier: LGPL-3.0-or-later

#include <limits>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritimejanus/MarineJanusUdpForwarder.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/janus/JanusHeaderSerializer.h"

namespace inet::maritimejanus {

namespace {

const simsignal_t baselineReceivedSignal = cComponent::registerSignal("baselineReceived");
const simsignal_t unsupportedEventSignal = cComponent::registerSignal("unsupportedEvent");
const simsignal_t unrepresentableTimeSignal = cComponent::registerSignal("unrepresentableTime");
const simsignal_t generatedSignal = cComponent::registerSignal("generated");
} // namespace

/**
 * @ingroup maritime_observations
 *
 * Converts a validated JANUS event into a locally timestamped observation.
 */
class MarineJanusEventMapper : public SimpleModule
{
  private:
    cGate *forwarderInput = nullptr;
    uint32_t sourceId = 0;
    uint64_t nextSequence = 0;

  protected:
    void initialize(int stage) override;
    void handleMessage(cMessage *message) override;
};

Define_Module(MarineJanusEventMapper);

void MarineJanusEventMapper::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto configuredSourceId = par("sourceId").intValue();
        if (configuredSourceId <= 0 || configuredSourceId > std::numeric_limits<uint32_t>::max())
            throw cRuntimeError("sourceId must be a nonzero 32-bit unsigned integer");
        sourceId = configuredSourceId;
        auto forwarder = check_and_cast<MarineJanusUdpForwarder *>(getModuleByPath(par("forwarderModule").stringValue()));
        forwarderInput = forwarder->gate("localIn");
    }
}

void MarineJanusEventMapper::handleMessage(cMessage *message)
{
    auto packet = std::unique_ptr<Packet>(check_and_cast<Packet *>(message));
    emit(baselineReceivedSignal, packet.get());
    // The connected JanusMac has already checked protocol, packet integrity, version and CRC.
    auto header = janus::decodeJanusHeader(*packet);
    if (header == nullptr || header->getVersion() != 3 || header->getMobilityFlag() ||
        header->getScheduleFlag() || !header->getTxRxFlag() || header->getForwardingFlag() ||
        header->getClassUserId() != 1 || header->getApplicationType() != 0 ||
        header->getApplicationData() != 0x200000000ULL) {
        emit(unsupportedEventSignal, 1L);
        return;
    }
    auto creationTime = MarineObservationCodec::encodeTimestamp(simTime());
    if (!creationTime) {
        emit(unrepresentableTimeSignal, 1L);
        return;
    }
    if (nextSequence == std::numeric_limits<uint64_t>::max())
        throw cRuntimeError("JANUS observation sequence exhausted the wire format");

    auto baseline = packet->peekDataAsBytes()->getBytes();
    std::vector<uint8_t> payload{0x01};
    payload.insert(payload.end(), baseline.begin(), baseline.end());
    auto recordHeader = makeShared<MarineObservationHeader>();
    recordHeader->setSourceId(sourceId);
    recordHeader->setSequence(nextSequence);
    recordHeader->setCreationTimeNs(*creationTime);
    recordHeader->setPayloadLength(payload.size());
    auto record = std::make_unique<Packet>("JANUS observation", recordHeader);
    record->insertAtBack(makeShared<BytesChunk>(payload));
    nextSequence++;
    sendDirect(record.release(), forwarderInput);
    emit(generatedSignal, 1L);
}

} // namespace inet::maritimejanus
