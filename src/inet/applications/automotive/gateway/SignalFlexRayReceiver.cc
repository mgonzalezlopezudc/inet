//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/flexray/FlexRayDemoApp.h"
#include "inet/common/packet/Packet.h"

namespace inet::automotive {

/** Records the unpadded CAN signal bytes after a FlexRay host receives a valid slot. */
class SignalFlexRayReceiver : public flexray::FlexRayDemoApp
{
  protected:
    void handleMessageWhenUp(cMessage *message) override
    {
        if (auto packet = dynamic_cast<Packet *>(message)) {
            const auto& ind = packet->getTag<flexray::FlexRayInd>();
            if (ind->getChannel() == 0 && ind->getSlotId() == par("gatewaySlot").intValue()) {
                const auto payload = packet->peekDataAsBytes();
                const auto& bytes = payload->getBytes();
                if (bytes.size() < 8)
                    throw cRuntimeError("Expected at least eight bytes in the signal slot");
                emit(registerSignal("signalFrameReceived"), packet);
                std::string hex;
                for (int i = 0; i < 8; i++)
                    hex += opp_stringf("%02x", static_cast<unsigned>(bytes[i]));
                EV_INFO << "FlexRay monitor payload=" << hex << endl;
            }
        }
        FlexRayDemoApp::handleMessageWhenUp(message);
    }
};

Define_Module(SignalFlexRayReceiver);

} // namespace inet::automotive
