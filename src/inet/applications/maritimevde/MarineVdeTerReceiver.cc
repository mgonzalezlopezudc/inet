// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritimevde/MarineVdeTerProfile.h"
#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/vdes/ter/VdeSocket.h"

namespace inet {

using namespace vdes::ter;

/**
 * @ingroup maritime_observations
 *
 * Accepts acknowledged terrestrial short data from the configured ship for onward observation
 * delivery.
 */
class MarineVdeTerReceiver : public cSimpleModule, public VdeSocket::Callback
{
  private:
    VdeSocket socket;
    cGate *udpEgress = nullptr;
    uint32_t source = 0;
    uint32_t station = 0;
    int64_t malformed = 0;
    int64_t handedOff = 0;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override { socket.processMessage(message); }
    virtual void finish() override;
    virtual void socketBound(VdeServiceResult result) override;
    virtual void socketClosed() override {}
    virtual void sendCompleted(uint64_t, VdeServiceResult) override {}
    virtual void shortDataReceived(const VdeTerShortData& data) override;
};

Define_Module(MarineVdeTerReceiver);

static const simsignal_t malformedSignal = cComponent::registerSignal("malformed");

void MarineVdeTerReceiver::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        source = maritimevde::readStationId(par("shipStationId"));
        station = maritimevde::readStationId(getParentModule()->par("mmsi"));
        auto target = getModuleByPath(par("udpEgressModule"));
        if (!target || !target->hasGate("localIn"))
            throw cRuntimeError("Invalid TER receiver UDP egress module");
        udpEgress = target->gate("localIn");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind();
    }
}

void MarineVdeTerReceiver::socketBound(VdeServiceResult result)
{
    if (result != VDE_SUCCESS)
        throw cRuntimeError("TER receiver binding failed with result %d", result);
}

void MarineVdeTerReceiver::shortDataReceived(const VdeTerShortData& data)
{
    if (data.getMessageType() == 92 && data.getSourceId() == source &&
        data.getDestinationId() == station && data.getPayloadArraySize() <= maritimevde::MAX_TER_RECORD_BYTES) {
        std::vector<uint8_t> bytes(data.getPayloadArraySize());
        for (size_t i = 0; i < bytes.size(); i++)
            bytes[i] = data.getPayload(i);
        auto packet = std::make_unique<Packet>("observation", makeShared<BytesChunk>(std::move(bytes)));
        simtime_t creationTime;
        if (MarineObservationCodec::readHeader(*packet, maritimevde::MAX_TER_PAYLOAD_BYTES, simTime(), creationTime)) {
            handedOff++;
            emit(packetReceivedSignal, packet.get());
            sendDirect(packet.release(), udpEgress);
            return;
        }
    }
    malformed++;
    emit(malformedSignal, 1L);
}

void MarineVdeTerReceiver::finish()
{
    recordScalar("malformed", malformed);
    recordScalar("handedOff", handedOff);
}

} // namespace inet
