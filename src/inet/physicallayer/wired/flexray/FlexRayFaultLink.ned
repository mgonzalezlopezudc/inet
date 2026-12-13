//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.physicallayer.wired.common.WireJunction;

//
// Two-port wired FlexRay link fault injector extending ~WireJunction with scripted outages and single-bit frame corruption.
//
// Inserts transparently between two ~FlexRayWire segments (requiring both
// `port[0]` and `port[1]` to be connected) while preserving ~WireJunction
// transmission tracking and `txUpdate` shortening propagation. Implements
// ~ScenarioManager `IScriptable` commands `<set-link-state module="..." enabled="true|false"/>`
// to drop or restore new transmissions, and
// `<corrupt-next-frame module="..." ingressPort="0|1" bitIndex="..."/>` to flip
// a single encoded wire bit on the next frame arriving at the armed port.
//
// @see ~WireJunction, ~FlexRayWire, ~FlexRayActiveStar, ~FlexRayPhy, ~ScenarioManager
//
simple FlexRayFaultLink extends WireJunction
{
    parameters:
        bool initiallyEnabled = default(true); // Initial link forwarding state (`true` forwards signals; `false` drops new transmissions).
        @class(::inet::flexray::FlexRayFaultLink);
        @signal[linkStateChanged](type=long);
        @signal[frameCorrupted](type=long);
        @statistic[linkStateChanged](record=vector?);
        @statistic[frameCorrupted](record=vector?);
}
