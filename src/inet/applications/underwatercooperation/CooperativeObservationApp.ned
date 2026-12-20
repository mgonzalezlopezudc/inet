// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Synchronized position beacons, static multilateration and target following.
simple CooperativeObservationApp extends UdpBasicApp
{
    parameters:
        string role; // beacon, localizer or tracker
        string sources = default(""); // Space-separated authorized source node names.
        object beaconWaypoint = default([]); // Optional destination for a moving beacon.
        double maxReportAge @unit(s) = default(3s);
        double serializationDelay @unit(s) = default(176ms); // Calibrated non-propagation delay.
        double soundSpeed @unit(mps) = default(1500mps);
        double maxRangeResidual @unit(m) = default(0.1m);
        bool extrapolate = default(true);
        double lookahead @unit(s) = default(1s);
        object trackingOffset = default([0,0,0]); // Desired Cartesian offset from the reported target.
        messageLength = 32B;
        @class(CooperativeObservationApp);
        @signal[estimateValid](type=bool);
        @statistic[estimateValid](source=estimateValid; record=vector);
        @signal[estimateX](type=double);
        @statistic[estimateX](source=estimateX; unit=m; record=vector);
        @signal[estimateY](type=double);
        @statistic[estimateY](source=estimateY; unit=m; record=vector);
        @signal[estimateZ](type=double);
        @statistic[estimateZ](source=estimateZ; unit=m; record=vector);
        @signal[rangeResidual](type=double);
        @statistic[rangeResidual](source=rangeResidual; unit=m; record=vector);
        @signal[reportAge](type=double);
        @statistic[reportAge](source=reportAge; unit=s; record=vector);
        @display("i=maritime/fleet_autonomy");
}
