//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>

#include "inet/applications/automotive/gateway/CanGateway.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::automotive {

class GatewayPayloadVerifier : public SimpleModule
{
  protected:
    simsignal_t verifiedSignal = -1;
    int expectedByte = -1;

    void initialize() override
    {
        expectedByte = par("expectedByte");
        if (expectedByte < -1 || expectedByte > 255)
            throw cRuntimeError("expectedByte must be -1 or in [0, 255]");
        verifiedSignal = registerSignal("payloadVerified");
    }

    void handleMessage(cMessage *message) override
    {
        auto packet = check_and_cast<Packet *>(message);
        const auto payload = packet->peekDataAsBytes();
        const auto& bytes = payload->getBytes();
        // Ethernet II does not carry the original length; the MAC pads short
        // frames to its 46-byte minimum payload size.
        if (bytes.size() != 46)
            throw cRuntimeError("Expected a padded 46-byte Ethernet payload, received %zu bytes", bytes.size());
        if (std::any_of(bytes.begin() + 8, bytes.end(), [](uint8_t byte) { return byte != 0; }))
            throw cRuntimeError("Nonzero Ethernet padding after gateway payload");
        if (expectedByte >= 0)
            for (size_t i = 0; i < 8; i++)
                if (bytes[i] != expectedByte)
                    throw cRuntimeError("Gateway payload byte %zu is %u, expected %d", i, static_cast<unsigned>(bytes[i]), expectedByte);
        EV_INFO << "Ethernet monitor time=" << simTime() << formatGatewayPayload(*packet) << endl;
        emit(verifiedSignal, 1L, packet);
        delete packet;
    }
};

Define_Module(GatewayPayloadVerifier);

} // namespace inet::automotive
