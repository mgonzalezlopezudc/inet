//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSINFRASTRUCTUREPROTOCOL_H
#define __INET_ITSINFRASTRUCTUREPROTOCOL_H

#include "inet/common/Protocol.h"

namespace inet::its {

class INET_API InfrastructureProtocol
{
  public:
    static const Protocol mapem;
    static const Protocol spatem;
};

} // namespace inet::its

#endif
