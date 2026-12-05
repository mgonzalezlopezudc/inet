//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet::ieee80211;

enum ItsG5PpduFormat
{
    ITS_G5_NGV = 0;
    ITS_G5_NON_NGV_10 = 1;
}

// ETSI EN 303 797 V2.1.1 Table 6. The profile 2 LLC resolves this request
// before encapsulation and normalizes it for the receiver address and format.
class ItsG5TransmissionReq extends TagBase
{
    ItsG5PpduFormat format = ITS_G5_NGV;
    int repetitions = 0;
    int midamblePeriodicity = 8;
}

// Local transmit accounting. The original PPDU has index zero.
class ItsG5RepetitionTag extends TagBase
{
    int copyIndex = 0;
}
