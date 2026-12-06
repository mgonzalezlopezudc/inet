//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray.contract;

// Host endpoint for FlexRay request and indication messages.
moduleinterface IFlexRayHost
{
    gates:
        input flexrayIn;
        output flexrayOut;
}
