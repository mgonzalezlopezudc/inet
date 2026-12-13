//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

//
// Fixed 10 Mbit/s wired transmission channel for FlexRay bus and active star links.
//
// Extends `ned.DatarateChannel` at `10Mbps`. Because ~FlexRayPhy supplies the
// encoded bit-stream duration (incorporating local oscillator drift and
// optional dynamic transmission shortening), this channel models the physical
// propagation `delay` between connected FlexRay node ports, ~WireJunction taps,
// ~FlexRayActiveStar branches, and ~FlexRayFaultLink segments.
//
// @see ~FlexRayPhy, ~FlexRayActiveStar, ~FlexRayFaultLink, ~WireJunction
//
channel FlexRayWire extends ned.DatarateChannel
{
    datarate = 10Mbps; // Fixed 10 Mbit/s FlexRay physical-layer bit rate.
}
