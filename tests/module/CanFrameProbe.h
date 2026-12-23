// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_TEST_CANFRAMEPROBE_H
#define __INET_TEST_CANFRAMEPROBE_H

#include "inet/common/packet/Packet.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet::can {

// Check the frames as received by the opposite MAC, before decapsulation.
class CanFrameProbe : public cSimpleModule, public cListener
{
  protected:
    using cListener::finish;

    struct Expected {
        const char *receiver;
        uint32_t identifier;
        CanFrameFormat format;
        std::vector<uint8_t> payload;
    };
    std::vector<Expected> frames;
    size_t index = 0;

    void initialize() override {
        for (auto& frame : frames) {
            auto mac = getParentModule()->getModuleByPath(frame.receiver);
            if (!mac->isSubscribed("packetReceivedFromLower", this))
                mac->subscribe("packetReceivedFromLower", this);
        }
    }

    void receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *) override {
        auto packet = check_and_cast<Packet *>(value);
        auto header = packet->peekAtFront<CanFrameHeader>();
        if (index >= frames.size())
            throw cRuntimeError("Unexpected additional CAN frame");
        const auto& expected = frames[index++];
        if (source != getParentModule()->getModuleByPath(expected.receiver) ||
            header->getCanId() != expected.identifier || header->getFrameFormat() != expected.format ||
            header->getIde() != (expected.format == CAN_CEFF) || header->getPayloadLength() != expected.payload.size() ||
            packet->peekDataAt<BytesChunk>(header->getChunkLength(), B(expected.payload.size()))->getBytes() != expected.payload)
            throw cRuntimeError("Unexpected CAN header, receiver or bytes in frame %zu", index);
    }

    void finish() override {
        if (index != frames.size())
            throw cRuntimeError("Only %zu of %zu CAN frames arrived", index, frames.size());
    }
};

} // namespace inet::can

#endif
