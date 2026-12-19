//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// Experimental VAM (vulnerable road user awareness) and CPM (collective
// perception) traffic for a common Cartesian simulation scene. Each instance
// binds one private BTP-B port. The application bytes use an INET-specific
// layout, incompatible with ETSI VAM and CPM encodings.
//
// VAM reports the local pedestrian or cyclist. CPM reports visible targets
// using an ideal circular sensor, including an empty report when none qualify.
// The sensor samples the listed mobility modules directly without occlusion
// or noise. A report contains at most 48 objects.
//
simple PerceptionService extends SimpleModule
{
    parameters:
        string service @enum("vam","cpm");
        int stationId; // Originating station identifier.
        int port = default(service == "vam" ? 60001 : 60002); // Private simulation port, also listed in Btp.localPorts.
        bool generationEnabled = default(false); // Receive only by default.
        double startDelay @unit(s) = default(0s); // Time from initialization to first sample.
        double interval @unit(s) = default(500ms);
        string mobilityModule = default("^.mobility");
        string observedMobilityModules = default(""); // Space-separated paths, in stable local object ID order, for CPM.
        double sensorRange @unit(m) = default(60m); // Inclusive 3D range for CPM.
        @class(PerceptionService);
        @display("i=block/app");
        @signal[reportSubmitted](type=inet::Packet);
        @signal[reportReceived](type=inet::Packet);
        @signal[reportAge](type=simtime_t);
        @signal[reportedObjects](type=long);
        @signal[objectId](type=long);
        @signal[objectX](type=double);
        @signal[objectY](type=double);
        @signal[objectSpeed](type=double);
        @statistic[reportSubmitted](record=count);
        @statistic[reportReceived](record=count);
        @statistic[reportAge](record=vector,max; unit=s);
        @statistic[reportedObjects](record=vector,sum,max);
        @statistic[objectId](record=vector);
        @statistic[objectX](record=vector,min,max; unit=m);
        @statistic[objectY](record=vector,min,max; unit=m);
        @statistic[objectSpeed](record=vector,min,max; unit=mps);
    gates:
        input lowerLayerIn;
        output lowerLayerOut;
}
