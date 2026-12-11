//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet;

class BtpPortTag extends TagBase
{
    bool interactive = false;
    uint16_t sourcePort = 0;
    uint16_t destinationPort = 0;
    uint16_t destinationPortInfo = 0;
}

class BtpReq extends BtpPortTag
{
}

class BtpInd extends BtpPortTag
{
}
