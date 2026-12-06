//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPPROTOCOL_H
#define __INET_BTPPROTOCOL_H

#include "inet/common/Protocol.h"

namespace inet {

class ProtocolGroup;

class INET_API BtpProtocol
{
  public:
    static const Protocol btpA;
    static const Protocol btpB;
    static ProtocolGroup *getBtpBPortProtocolGroup();
};

} // namespace inet

#endif
