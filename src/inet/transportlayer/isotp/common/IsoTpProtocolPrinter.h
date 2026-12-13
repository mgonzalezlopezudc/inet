//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ISOTPPROTOCOLPRINTER_H
#define __INET_ISOTPPROTOCOLPRINTER_H

#include "inet/common/packet/printer/ProtocolPrinter.h"

namespace inet {
namespace isotp {

/**
 * Formats ISO 15765-2 (ISO-TP) PCI headers into human-readable summary strings
 * for packet printing and GUI inspection.
 */
class INET_API IsoTpProtocolPrinter : public ProtocolPrinter
{
  public:
    /**
     * Prints a summary of an ISO-TP chunk (SF, FF, CF, or FC fields) into the
     * printer's info column.
     *
     * @param chunk Chunk to format (typically an IsoTpHeader).
     * @param protocol Protocol associated with the chunk.
     * @param options Message printer formatting options.
     * @param context Printer output context containing the target columns.
     */
    virtual void print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const override;
};

} // namespace isotp
} // namespace inet

#endif
