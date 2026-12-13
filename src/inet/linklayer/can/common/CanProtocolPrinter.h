//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANPROTOCOLPRINTER_H
#define __INET_CANPROTOCOLPRINTER_H

#include "inet/common/packet/printer/ProtocolPrinter.h"

namespace inet {
namespace can {

/**
 * Formats CAN frame headers into human-readable summary strings for packet
 * printing and GUI inspection.
 */
class INET_API CanProtocolPrinter : public ProtocolPrinter
{
  public:
    /**
     * Prints a summary of a CAN chunk into the printer's info column.
     *
     * @param chunk Chunk to format (typically a CanFrameHeader).
     * @param protocol Protocol associated with the chunk.
     * @param options Message printer formatting options.
     * @param context Printer output context containing the target columns.
     */
    virtual void print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const override;
};

} // namespace can
} // namespace inet

#endif
