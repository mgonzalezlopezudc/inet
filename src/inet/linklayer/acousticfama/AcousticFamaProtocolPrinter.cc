// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/linklayer/acousticfama/AcousticFamaFrameCodec.h"

namespace inet {

class AcousticFamaProtocolPrinter : public ProtocolPrinter
{
  public:
    void print(const Ptr<const Chunk>& chunk, const Protocol *, const cMessagePrinter::Options *, Context& context) const override
    {
        if (const auto header = dynamicPtrCast<const AcousticFamaHeader>(chunk)) {
            context.sourceColumn << header->getSourceAddress();
            context.destinationColumn << header->getDestinationAddress();
            switch (header->getFrameType()) {
                case ACOUSTIC_FAMA_RTS: context.typeColumn << "RTS"; break;
                case ACOUSTIC_FAMA_CTS: context.typeColumn << "CTS"; break;
                case ACOUSTIC_FAMA_DATA: context.typeColumn << "DATA"; break;
                case ACOUSTIC_FAMA_ACK: context.typeColumn << "ACK"; break;
                case ACOUSTIC_FAMA_NACK: context.typeColumn << "NACK"; break;
                default: context.typeColumn << "Unknown"; break;
            }
            context.infoColumn << "Exchange " << header->getExchangeSequence();
        }
        else if (const auto trailer = dynamicPtrCast<const AcousticFamaTrailer>(chunk))
            context.infoColumn << "FCS " << trailer->getFcs();
        else
            context.infoColumn << "Invalid acoustic FAMA frame";
    }
};

Register_Protocol_Printer(&acousticFamaProtocol, AcousticFamaProtocolPrinter);

} // namespace inet
