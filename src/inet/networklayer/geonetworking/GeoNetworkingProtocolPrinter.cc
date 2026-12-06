//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworkingProtocolPrinter.h"

#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

Register_Protocol_Printer(&GeoNetworking::protocol, GeoNetworkingProtocolPrinter);

void GeoNetworkingProtocolPrinter::print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const
{
    if (const auto basic = dynamicPtrCast<const GeoNetworkingBasicHeader>(chunk))
        context.infoColumn << "GeoNetworking version:" << (int)basic->getVersion()
                           << " remaining hops:" << (int)basic->getRemainingHopLimit();
    else if (const auto common = dynamicPtrCast<const GeoNetworkingCommonHeader>(chunk)) {
        context.infoColumn << "GeoNetworking type:" << (int)common->getHeaderType()
                           << " subtype:" << (int)common->getHeaderSubtype()
                           << " next header:" << (int)common->getNextHeader()
                           << " payload:" << common->getPayloadLength() << " B";
        if (common->getHeaderType() == GEO_NETWORKING_GEOBROADCAST && common->getHeaderSubtype() <= GEO_NETWORKING_ELLIPSE) {
            const char *shapes[] = {"circle", "rectangle", "ellipse"};
            context.infoColumn << " area:" << shapes[common->getHeaderSubtype()];
        }
    }
    else if (const auto beacon = dynamicPtrCast<const GeoNetworkingBeaconHeader>(chunk)) {
        context.sourceColumn << beacon->getSourcePosition().address;
        context.infoColumn << "GeoNetworking Beacon";
    }
    else if (const auto shb = dynamicPtrCast<const GeoNetworkingShbHeader>(chunk)) {
        context.sourceColumn << shb->getSourcePosition().address;
        context.infoColumn << "GeoNetworking single-hop broadcast";
    }
    else if (const auto gbc = dynamicPtrCast<const GeoNetworkingGbcHeader>(chunk)) {
        context.sourceColumn << gbc->getSourcePosition().address;
        context.infoColumn << "GeoNetworking GeoBroadcast sequence:" << gbc->getSequenceNumber()
                           << " a:" << gbc->getDistanceA() << " m b:" << gbc->getDistanceB()
                           << " m angle:" << gbc->getAngle() << " deg";
    }
    else
        context.infoColumn << "(GeoNetworking) " << chunk;
}

} // namespace inet
