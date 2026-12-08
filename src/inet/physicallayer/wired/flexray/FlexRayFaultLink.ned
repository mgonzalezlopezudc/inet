//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.physicallayer.wired.common.WireJunction;

// Optional 2-port wired link fault injector preserving WireJunction tx tracking.
simple FlexRayFaultLink extends WireJunction
{
    parameters:
        bool initiallyEnabled = default(true);
        @class(::inet::flexray::FlexRayFaultLink);
        @signal[linkStateChanged](type=long);
        @signal[frameCorrupted](type=long);
        @statistic[linkStateChanged](record=vector?);
        @statistic[frameCorrupted](record=vector?);
}
