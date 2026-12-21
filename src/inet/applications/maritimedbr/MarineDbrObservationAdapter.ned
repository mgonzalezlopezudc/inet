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
        string interfaceTableModule = default("^.interfaceTable"); // Path to the node's interface table for outgoing interface selection.
        double stopOperationTimeout @unit(s) = default(2s); // Maximum wait for a graceful application stop.
        @class(MarineDbrObservationAdapter);
        @lifecycleSupport;
        @display("i=maritime/protocol_adapter");
        @signal[observationHandoff](type=inet::Packet); // Observation passed from local underwater delivery to the gateway path.
    gates:
        input observationIn; // Local delivery indications from the depth-based routing sink.
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
}
