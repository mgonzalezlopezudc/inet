// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.ais;

import inet.common.SimpleModule;

// Schedules AIS position reports, reservations and binary broadcasts on two VHF
// channels. The profile selects scripted traffic, Class A, self-organizing or
// carrier-sense Class B, or a shore station. Use the local reporting module for vessel
// data and the radio port for channel access.
//
simple AisMac extends SimpleModule
{
    parameters:
        string profile @enum("scripted","classA","classBSo","classBCs","shore"); // Station access profile controlling report scheduling and channel use.
        string reportingModule = default("^.reporting"); // Path to the local AIS reporting module.
        string radioPortModule = default("^.radio"); // Scripted stations resolve listening radios through this port's receiveOut gates.
        string transmissionCoordinatorModule = default(""); // Optional path to the coordinator. Empty selects standalone AIS operation.
        bool directUtc = default(true); // Derive slot boundaries from UTC except in the carrier-sense Class B profile.
        bool receiveBinaryBroadcasts = default(false); // Enable optional Message 8 delivery for Class B CS.
        bool preferReservedBroadcastAccess = default(false); // Use announced FATDMA or ITDMA capacity for Message 8 when eligible.
        double initialPhase @unit(s) = default(0s); // Simulation time corresponding to initialSlot without direct UTC synchronization.
        int initialSlot = default(0); // Local slot index at initialPhase before synchronization.
        double utcEpoch @unit(s) = default(0s); // Unix time at simulation time zero, in seconds.
        int shoreSlot = default(0); // First fixed synchronization slot in the frame.
        xml shoreReservations = default(xml("<reservations/>")); // Additional channel, slot, count, increment and lifetime blocks.
        xml shoreCommands = default(xml("<commands/>")); // Command time, channel and logical AIS payload.
        @class(ais::AisMac);
        @display("i=maritime/tdma_mac");
        @signal[reportTransmitted](type=inet::Packet); // Local AIS report submitted for transmission.
        @signal[aisBaseStationObserved](type=long); // MMSI of a base station identified from a received report.
        @signal[frameRejected](type=long); // Incoming frame rejected by the AIS MAC.
        @signal[carrierBusy](type=long); // Candidate period rejected because carrier sensing found activity.
        @signal[candidateSetEvaluated](type=object); // Borrowed snapshot of eligible slots, reuse priorities and the optional selection.
        @signal[candidateCount](type=long); // Number of candidates at the current slot selection step.
        @signal[evaluatedFrequency](type=long); // Center frequency in hertz of the channel under evaluation.
        @signal[selectedFrequency](type=long); // Center frequency in hertz of the chosen channel.
        @signal[selectedReusePriority](type=long); // Reuse priority assigned to the selected slot.
        @signal[selectedFrequencyOccupied](type=bool); // Whether the chosen span was already occupied on the selected frequency.
        @signal[evaluatedFrame](type=long); // Index of the completed AIS frame used for occupancy accounting.
        @signal[occupancyFrequencyA](type=long); // Frequency in hertz used as channel A in the occupancy measurement.
        @signal[occupancyFrequencyB](type=long); // Frequency in hertz used as channel B in the occupancy measurement.
        @signal[knownOccupiedSlotCount](type=long); // Slots known to be occupied across both AIS channels in the evaluated frame.
        @signal[congestionStateChanged](type=bool); // New local congestion state, emitted only on transitions.
        @statistic[candidateCount](record=vector?); // Number of candidates at the current slot selection step.
        @statistic[evaluatedFrequency](record=vector?; unit=Hz); // Center frequency in hertz of the channel under evaluation.
        @statistic[selectedFrequency](record=vector?; unit=Hz); // Center frequency in hertz of the chosen channel.
        @statistic[selectedReusePriority](record=vector?); // Reuse priority assigned to the selected slot.
        @statistic[selectedFrequencyOccupied](record=vector?); // Whether the chosen span was already occupied on the selected frequency.
        @statistic[evaluatedFrame](record=vector?); // Index of the completed AIS frame used for occupancy accounting.
        @statistic[occupancyFrequencyA](record=vector?; unit=Hz); // Frequency in hertz used as channel A in the occupancy measurement.
        @statistic[occupancyFrequencyB](record=vector?; unit=Hz); // Frequency in hertz used as channel B in the occupancy measurement.
        @statistic[knownOccupiedSlotCount](record=vector?); // Slots known to be occupied across both AIS channels in the evaluated frame.
        @statistic[congestionStateChanged](record=vector?); // New local congestion state, emitted only on transitions.
        @statistic[reportsTransmitted](source=reportTransmitted; record=count); // Number of local report transmissions, independent of receiver outcomes.
        @statistic[framesRejected](source=frameRejected; record=count); // Number of incoming frames rejected at the MAC.
        @statistic[busyCandidatePeriods](source=carrierBusy; record=count); // Number of candidate periods excluded by carrier sensing.
    gates:
        input appIn; // Local application binding and transmission requests.
        output appOut; // Return service results and incoming application data.
        input scriptedIn; // Inject transmissions from a scenario driver.
        input receiveIn[2]; // Paths from tunable AIS radios A and B, respectively. Scripted stations also accept injected frames.
        output radioOut; // Packets submitted for radio transmission.
        output reportOut; // Decoded reports for the local AIS reporting module.
}
