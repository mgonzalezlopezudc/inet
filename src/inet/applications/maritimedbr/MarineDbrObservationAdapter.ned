//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.maritimedbr;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Passes unique local DBR sink deliveries to a colocated observation gateway.
simple MarineDbrObservationAdapter extends SimpleModule like IApp
{
    parameters:
        string gatewayModule; // Relative path to the colocated observation gateway.
        string interfaceTableModule = default("^.interfaceTable");
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineDbrObservationAdapter);
        @lifecycleSupport;
        @display("i=block/app");
        @signal[observationHandoff](type=inet::Packet);
    gates:
        input observationIn;
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
