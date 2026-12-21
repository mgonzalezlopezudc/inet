// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeTerDataFragment_m.h"

namespace inet::vdes::sat {

class VdeSatProtocolPrinter : public ProtocolPrinter
{
  public:
    void print(const Ptr<const Chunk>& chunk, const Protocol *, const cMessagePrinter::Options *, Context& context) const override
    {
        if (const auto message = dynamicPtrCast<const VdeSatMessage>(chunk)) {
            if (const auto uplink = dynamicPtrCast<const VdeSatShortUplink>(message)) {
                context.typeColumn << "Short uplink";
                context.sourceColumn << uplink->getSourceId();
                context.destinationColumn << uplink->getDestinationId();
            }
            else if (const auto downlink = dynamicPtrCast<const VdeSatShortDownlink>(message)) {
                context.typeColumn << "Short downlink";
                context.sourceColumn << downlink->getSourceId();
                context.destinationColumn << downlink->getShipId();
            }
            else
                context.typeColumn << message->getClassName();
            context.infoColumn << "Message " << unsigned(message->getMessageType());
        }
        else if (const auto delivery = dynamicPtrCast<const VdeSatShortDelivery>(chunk)) {
            context.typeColumn << "Short data";
            context.sourceColumn << delivery->getSourceId();
            context.destinationColumn << delivery->getDestinationId();
        }
        else if (const auto segment = dynamicPtrCast<const ter::VdeTerSegmentData>(chunk)) {
            context.typeColumn << "Segment";
            context.sourceColumn << segment->getSourceId();
            context.destinationColumn << segment->getDestinationId();
            context.infoColumn << "Transaction " << segment->getTransactionSequence();
        }
    }
};

Register_Protocol_Printer(&vdeSatProtocol, VdeSatProtocolPrinter);

} // namespace inet::vdes::sat
