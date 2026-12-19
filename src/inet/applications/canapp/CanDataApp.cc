//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/canapp/CanApp.h"

namespace inet::can {

/** Reuses CanApp's transmission schedule, CAN tags, and reception handling. */
class CanDataApp : public CanApp
{
  protected:
    std::vector<uint8_t> payload;

    void initialize(int stage) override
    {
        CanApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            const auto bytes = check_and_cast<cValueArray *>(par("payloadBytes").objectValue());
            if ((frameFormat != CAN_CBFF && frameFormat != CAN_CEFF) ||
                    payloadLength < 0 || payloadLength > 8 || bytes->size() != payloadLength)
                throw cRuntimeError("CanDataApp requires a Classical CAN frame and exactly payloadLength (0..8) bytes");
            for (int i = 0; i < payloadLength; ++i) {
                const auto value = bytes->get(i).intValue();
                if (value < 0 || value > 255)
                    throw cRuntimeError("payloadBytes[%d] must be in the range 0..255", i);
                payload.push_back(static_cast<uint8_t>(value));
            }
        }
    }

    std::vector<uint8_t> buildPayloadBytes(uint16_t len, CanFrameFormat fmt, uint16_t dlc) override
    {
        ASSERT(len == payload.size());
        return payload;
    }
};

Define_Module(CanDataApp);

} // namespace inet::can
