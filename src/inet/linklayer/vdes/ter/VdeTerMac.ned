// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.vdes.ter;

import inet.common.SimpleModule;

// Runs the terrestrial VDE service at a ship or shore station. Shore bulletins define
// coverage, access limits and slot use. A ship needs an applicable bulletin permitting
// transmission. The fixture role accepts scripted traffic for isolated tests.
//
simple VdeTerMac extends SimpleModule
{
    parameters:
        string role @enum("fixture", "ship", "shore") = default("fixture"); // Select scripted test operation, vessel access or shore control.
        int utcEpochSeconds = default(0); // Unix seconds at simulation time zero. Use a common value across stations.
        int stationId = default(0); // Local station identifier used in VDE exchanges.
        string reportingModule = default(""); // Path to the local IAisMotionProvider, normally AisReporting.
        string transmissionCoordinatorModule = default(""); // Path to the station coordinator that arbitrates shared radio equipment.
        string radioPortModule = default(""); // Path to the service's transmitter and receiver assembly.
        double maximumArrivalMargin @unit(s) = default(1ms); // Allowance for propagation and reception timing beyond a scheduled transmission.
        bool protectBbsc = default(true); // Protect bulletin board signaling reception during channel access.
        string bulletinLeg @enum("lower", "upper") = default("lower"); // Frequency band on which the shore controller advertises the bulletin.
        int bulletinIntervalFrames = default(25); // Number of terrestrial frames between bulletin broadcasts, at least two.
        int bulletinFrameOffset = default(-1); // Frame offset within the broadcast period. Use -1 to leave the phase unconstrained.
        int bulletinFirstPosition = default(2); // First bulletin slot position within the TDMA channel, from 0 to 2.
        int firstAscPosition = default(3); // First permitted announcement slot position, from 3 to 14.
        int lastAscPosition = default(14); // Last permitted announcement slot position, inclusive.
        int controllerId = default(1); // Controller identity advertised by this shore station.
        int bulletinVersion = default(1); // Version identifying the advertised terrestrial channel plan.
        int bulletinStartSeconds = default(-1); // UTC seconds since 2000-01-01. Use -1 for the current modeled UTC second.
        int bulletinLifetimeMinutes = default(5); // Duration of bulletin validity in minutes from its start time.
        int bulletinRacInterval = default(0); // Lower-band random access interval in groups of six slots. Zero selects the default.
        int bulletinShortDataLimit = default(8); // Advertised lower-band short data quota, from 0 to 127.
        bool bulletinMobileTransmit = default(true); // Allow mobile transmissions on the lower band.
        bool duplex = default(false); // Advertise separate lower and upper band resources.
        bool sharingSimplex = default(false); // Select the simplex layout supporting shared channel use.
        bool monitorForSatelliteSharing = default(false); // Track terrestrial occupancy for satellite access decisions.
        bool adaptiveMode = default(false); // Enable link quality feedback for data mode selection.
        int bulletinUpperRacInterval = default(0); // Upper-band random access interval in groups of six slots. Zero selects the default.
        int bulletinUpperShortDataLimit = default(8); // Advertised upper-band short data quota, from 0 to 127.
        bool bulletinUpperMobileTransmit = default(true); // Allow mobile transmissions on the upper band.
        int bulletinWest = default(-108000); // Western longitude limit in units of 1/600 degree, east positive.
        int bulletinEast = default(108000); // Eastern longitude limit in units of 1/600 degree, east positive.
        int bulletinSouth = default(-54000); // Southern latitude limit in units of 1/600 degree, north positive.
        int bulletinNorth = default(54000); // Northern latitude limit in units of 1/600 degree, north positive.
        int bulletinPriority = default(0); // Priority field for selecting among overlapping bulletins, from 0 to 3.
        int allocationDelay = default(1); // Frames from a grant to activation of the assigned resources, from 1 to 255.
        int uplinkLanes = default(5); // Number of terrestrial TDMA lanes available for uplink assignment.
        int firstAllocationLane = default(1); // First uplink lane considered by the shore allocator, numbered from one.
        bool reuseFreeDataForRac = default(true); // Permit random access in eligible unoccupied data slots.
        double transmitPower @unit(W) @mutable = default(12.5W); // RF power requested for outgoing frames.
        @signal[relayOutcome](type=long); // VDE service result code for a relayed segment.
        @class(vdes::ter::VdeTerMac);
        @display("i=maritime/tdma_mac");
    gates:
        input appIn; // Local application binding and transmission requests.
        output appOut; // Return service results and incoming application data.
        input scriptedIn; // Inject transmissions from a scenario driver.
        input radioIn[]; // Ship and shore stations connect lower and upper data radios at 0 and 1, followed by bulletin radios.
        output radioOut; // Packets submitted for radio transmission.
        output decodedOut; // Decoded terrestrial messages for external observation.
}
