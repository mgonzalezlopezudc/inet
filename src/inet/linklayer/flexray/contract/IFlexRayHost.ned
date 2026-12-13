//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray.contract;

//
// Module interface for a host application endpoint attached to a FlexRay interface.
//
// Defines the bidirectional gate contract between an ECU host module (such as
// ~FlexRayDemoApp) and ~FlexRayInterface / ~FlexRayController for exchanging
// ~FlexRayReq buffer writes, ~FlexRayCommandReq control requests, ~FlexRayInd
// payload indications, and ~FlexRayStatusInd status notifications.
//
// @see ~FlexRayDemoApp, ~FlexRayNode, ~FlexRayInterface, ~FlexRayController
//
moduleinterface IFlexRayHost
{
    gates:
        input flexrayIn; // Receives FlexRay frame indications (~FlexRayInd) and controller status indications (~FlexRayStatusInd).
        output flexrayOut; // Sends FlexRay buffer writes (~FlexRayReq) and controller commands (~FlexRayCommandReq).
}
