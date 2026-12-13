//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayProtocol.h"

#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/linklayer/flexray/FlexRayHeader_m.h"

namespace inet::flexray {

const Protocol flexrayProtocol("flexray", "FlexRay");

/**
 * Packet dissector for FlexRay frames (5-byte header, even-byte payload, and 3-byte CRC trailer).
 */
class FlexRayProtocolDissector : public ProtocolDissector
{
  public:
    /**
     * Dissects a FlexRay frame into its FlexRayHeader, payload sub-packet, and FlexRayTrailer.
     *
     * @param packet Packet containing the FlexRay frame bytes to dissect.
     * @param protocol FlexRay protocol descriptor.
     * @param callback Dissector callback receiving visited chunks, nested payload, and validity status.
     */
    void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override
    {
        callback.startProtocolDataUnit(protocol);
        if (packet->getDataLength() < B(8)) {
            callback.markIncorrect();
            if (packet->getDataLength() > b(0))
                callback.visitChunk(packet->peekData(), protocol);
        }
        else {
            auto header = packet->popAtFront<FlexRayHeader>(B(5));
            auto trailer = packet->popAtBack<FlexRayTrailer>(B(3));
            callback.visitChunk(header, protocol);
            if (packet->getDataLength() != B(2 * header->getPayloadWords()))
                callback.markIncorrect();
            callback.dissectPacket(packet, nullptr);
            callback.visitChunk(trailer, protocol);
        }
        callback.endProtocolDataUnit(protocol);
    }
};

/**
 * Packet printer formatting FlexRay frame headers for inspection and event logs.
 */
class FlexRayProtocolPrinter : public ProtocolPrinter
{
  public:
    /**
     * Formats FlexRayHeader frame ID, cycle count, and null-frame indicator into the printer columns.
     *
     * @param chunk Chunk to print (formatted when it is a FlexRayHeader).
     * @param protocol Associated FlexRay protocol descriptor.
     * @param options Message printer formatting options.
     * @param context Printer output context holding type and info columns.
     */
    void print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const override
    {
        if (auto header = dynamicPtrCast<const FlexRayHeader>(chunk)) {
            context.typeColumn << "FlexRay";
            context.infoColumn << "Frame ID " << header->getFrameId() << ", cycle " << unsigned(header->getCycleCount());
            if (!header->getNonNull())
                context.infoColumn << ", null";
        }
    }
};

Register_Protocol_Dissector(&flexrayProtocol, FlexRayProtocolDissector);
Register_Protocol_Printer(&flexrayProtocol, FlexRayProtocolPrinter);

} // namespace inet::flexray
