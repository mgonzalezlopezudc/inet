//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPPROTOCOLPRINTER_H
#define __INET_BTPPROTOCOLPRINTER_H

#include "inet/common/packet/printer/ProtocolPrinter.h"

namespace inet {

/**
 * Formats BTP-A and BTP-B header chunks for Qtenv packet-log display.
 */
class INET_API BtpProtocolPrinter : public ProtocolPrinter
{
  public:
    /**
     * Appends a concise summary of a BTP header chunk (ports and port info) to the printer context.
     *
     * @param chunk BTP header chunk to format.
     * @param protocol BTP protocol descriptor.
     * @param options Formatting options.
     * @param context Output printer context.
     */
    virtual void print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const override;
};

} // namespace inet

#endif
