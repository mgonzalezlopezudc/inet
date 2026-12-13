//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSINFRASTRUCTUREPROTOCOL_H
#define __INET_ITSINFRASTRUCTUREPROTOCOL_H

#include "inet/common/Protocol.h"

namespace inet::its {

/**
 * Protocol descriptors registered for ITS infrastructure facilities messages (MAPEM and SPATEM).
 */
class INET_API InfrastructureProtocol
{
  public:
    static const Protocol mapem;  ///< Protocol descriptor for MAPEM (BTP port 2003).
    static const Protocol spatem; ///< Protocol descriptor for SPATEM (BTP port 2004).
};

} // namespace inet::its

#endif
