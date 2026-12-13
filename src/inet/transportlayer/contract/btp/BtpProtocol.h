//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPPROTOCOL_H
#define __INET_BTPPROTOCOL_H

#include "inet/common/Protocol.h"

namespace inet {

class ProtocolGroup;

/**
 * Protocol definitions and port-to-protocol registry for ETSI Basic Transport Protocol (BTP).
 */
class INET_API BtpProtocol
{
  public:
    static const Protocol btpA; ///< Interactive BTP-A protocol descriptor (source and destination ports).
    static const Protocol btpB; ///< Non-interactive BTP-B protocol descriptor (destination port and port info).

    /**
     * Returns the ProtocolGroup mapping BTP-B destination port numbers to ITS facilities protocols.
     *
     * @return Shared BTP-B port-to-protocol ProtocolGroup instance.
     */
    static ProtocolGroup *getBtpBPortProtocolGroup();
};

} // namespace inet

#endif
