//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray;

import inet.common.SimpleModule;

// Validates the shared cycle geometry and the per-channel transmit schedule.
simple FlexRayClusterConfiguration extends SimpleModule
{
    parameters:
        xml schedule;
        @class(flexray::FlexRayClusterConfiguration);
}
