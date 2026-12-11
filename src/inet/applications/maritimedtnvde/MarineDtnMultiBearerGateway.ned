// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedtnvde;

import inet.applications.maritimevde.MarineMultiBearerGateway;

simple MarineDtnMultiBearerGateway extends MarineMultiBearerGateway
{
    parameters:
        string dtnProducerId;
        string dtnDestination;
        string dtnAvailability = default("");
        bool preferDtn = default(true); // Give eligible DTN handoff priority over both original bearers.
        int maxDtnAduBytes @unit(B) = default(1449B); // Complete serialized observation, including its header.
        @class(MarineDtnMultiBearerGateway);
        @signal[dtnHandoff](type=inet::Packet);
        @signal[dtnAdmitted](type=long);
        @signal[dtnRejected](type=long);
        @signal[dtnUnknown](type=long);
    gates:
        output dtnRequestOut;
        input dtnResultIn;
}
