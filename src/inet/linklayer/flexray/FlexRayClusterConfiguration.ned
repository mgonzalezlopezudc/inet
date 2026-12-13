//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray;

import inet.common.SimpleModule;

//
// Parses and validates the shared FlexRay cluster cycle geometry, node timing parameters, and per-channel transmit schedule.
//
// Reads an XML `<cluster>` specification at initialization, enforces FlexRay
// Protocol Specification v3.0.1 timing constraints (10 Mbit/s bit rate, 25 ns
// microtick, 1 us macrotick, TT-D synchronization, and internal clock
// correction), verifies segment extents and static frame duration bounds,
// checks key-slot uniqueness and non-overlapping `<transmit>` assignments across
// all `<node>` entries, and serves the validated configuration to
// ~FlexRayController and ~FlexRayDemoApp modules.
//
// @see ~FlexRayController, ~FlexRayNode, ~FlexRayDemoApp
//
simple FlexRayClusterConfiguration extends SimpleModule
{
    parameters:
        xml schedule; // XML `<cluster>` configuration document defining global cycle parameters, `<node>` settings, and `<transmit>` buffer assignments.
        @class(flexray::FlexRayClusterConfiguration);
}
