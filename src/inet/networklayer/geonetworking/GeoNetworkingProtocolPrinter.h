//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGPROTOCOLPRINTER_H
#define __INET_GEONETWORKINGPROTOCOLPRINTER_H

#include "inet/common/packet/printer/ProtocolPrinter.h"

namespace inet {

/**
 * Formats ETSI GeoNetworking header chunks for Qtenv packet-log display.
 */
class INET_API GeoNetworkingProtocolPrinter : public ProtocolPrinter
{
  public:
    /**
     * Appends a concise summary of a GeoNetworking header chunk to the printer context.
     *
     * @param chunk GeoNetworking header chunk to format.
     * @param protocol GeoNetworking protocol descriptor.
     * @param options Formatting options.
     * @param context Output printer context.
     */
    virtual void print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const override;
};

} // namespace inet

#endif
