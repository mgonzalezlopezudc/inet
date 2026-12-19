//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <memory>

#include "inet/applications/automotive/gateway/CanGateway.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanTag_m.h"

namespace inet::automotive {

// Strip the previous hop's tags and padding. Each replica starts with
// independent link metadata and shares the immutable application bytes.
class VehicleCommandAdapter : public SimpleModule
{
  protected:
    bool canInput = false;

    void initialize() override
    {
        SimpleModule::initialize();
        canInput = par("canInput");
        getGatewayPayloadProtocol();
    }

    void handleMessage(cMessage *message) override
    {
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
        if (canInput) {
            const auto& ind = packet->getTag<can::CanInd>();
            if (ind->getCanId() != 0x100 || ind->getRtr() || packet->getDataLength() != B(8) ||
                    (ind->getFrameFormat() != can::CAN_CBFF && ind->getFrameFormat() != can::CAN_FBFF))
                return;
        }
        if (packet->getDataLength() < B(8))
            throw cRuntimeError("Truncated brake command");
        const auto& data = packet->peekAtFront<BytesChunk>(B(8));
        for (int i = 0; i < gateSize("out"); ++i) {
            auto outgoing = new Packet("BrakeCommand", data);
            outgoing->addTag<PacketProtocolTag>()->setProtocol(&getGatewayPayloadProtocol());
            EV_INFO << "Platform " << (canInput ? "CAN" : "Ethernet") << formatGatewayPayload(*outgoing)
                    << " port=" << i << endl;
            send(outgoing, "out", i);
        }
    }
};

Define_Module(VehicleCommandAdapter);

class LinTelemetry : public SimpleModule, public cListener
{
  protected:
    opp_component_ptr<cModule> source;

    void initialize() override
    {
        SimpleModule::initialize();
        source = getModuleFromPar<cModule>(par("sourceModule"), this);
        source->subscribe("linFrame", this);
        getGatewayPayloadProtocol();
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        auto frame = check_and_cast<const Packet *>(value);
        auto packet = new Packet("LinTelemetry", frame->peekData());
        packet->addTag<PacketProtocolTag>()->setProtocol(&getGatewayPayloadProtocol());
        send(packet, "out");
    }

  public:
    ~LinTelemetry() override
    {
        if (source)
            source->unsubscribe("linFrame", this);
    }
};

Define_Module(LinTelemetry);

} // namespace inet::automotive
