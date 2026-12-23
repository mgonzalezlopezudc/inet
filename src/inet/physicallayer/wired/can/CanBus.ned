//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// Event-driven shared wired CAN bus implementing ISO 11898-1:2024 CSMA/CR
// priority arbitration, wired-AND ACK aggregation, and Error/Overload frame
// superposition without per-bit simulation events.
//
// Collects simultaneous ~CanSignal arbitration bids over `arbitrationWindow`,
// resolves bitwise CSMA/CR priority (detecting post-arbitration collisions on
// tied IDs), enforces 3-bit Intermission (IFS), models active/passive error
// flag superposition and up to two consecutive overload frames, and tracks
// bus-off / protocol-exception 11-bit recessive integration sequences. Optional
// high-fidelity physical checks include propagation-segment validation
// (`enablePropagationDelay`), quantum-grid receiver sampling
// (`enableNominalSampling`), propagation-aware transmitter ACK pulse sampling
// (`enableAckTiming`), and per-receiver ACK/EOF trailer validation
// (`enableReceiverTrailerSampling`).
//
// @see ~ICanBus, ~CanPhy, ~CanMac, ~CanSignal
//
simple CanBus extends SimpleModule like ICanBus
{
    parameters:
        @class(CanBus);
        @display("i=misc/node_vs");
        double arbitrationWindow @unit(s) = default(0s); // coincidence window for simultaneous arbitration bids (<= half nominal bit time)
        double nominalBitrate @unit(bps) = default(500kbps); // bus-wide nominal bit rate used for arbitration, IFS, error/overload timing, and occupancy
        bool enablePropagationDelay = default(false); // enable analytical propagation-segment budget checks and propagation-delayed ACK/delivery timing
        bool enableNominalSampling = default(false); // enable quantum-grid waveform sampling at compatible receivers across nominal and data phases
        bool enableAckTiming = default(false); // sample propagated receiver ACK pulses on each transmitter's nominal bit clock
        bool enableReceiverTrailerSampling = default(false); // sample ACK and EOF bits on each receiver's clock for trailer checks (implies enableAckTiming)
        double busLength @unit(m) = default(0m); // default cable length used when nodePositions is empty
        double propagationSpeed @unit(mps) = default(2e8mps); // signal propagation speed along the wired CAN bus
        string nodePositions = default(""); // optional comma-separated linear bus offsets in meters, one per port[] index
        bool reportArbitrationLossAtBitTime = default(false); // delay CAN_SIG_ARB_LOST notifications until the exact losing bit time
        @signal[canReceiverSample](type=long); // Analytical samples emitted in calculation order, 2 * port index + level
        @signal[canReceiverSampleTime](type=simtime_t); // Analytical offset from SOF, immediately after canReceiverSample
        @signal[canReceiverXlAckSample](type=long); // Calculated XL receiver validation sample, 2 * port + dominant level
        @signal[canReceiverEofFault](type=long); // Calculated dominant fault sample, 2 * port + 1 for final EOF or + 0 for penultimate EOF
        @signal[canReceiverOverload](type=long); // Receiver port reacting to a dominant final EOF bit
        @signal[canReceiverAckDelimiter](type=long); // Analytical receiver delimiter sample: 2 * port index + dominant level
        @signal[canAckPulseScheduled](type=long); // Receiver port, with the local interval in CanAckPulse details
        @signal[canReceiverResync](type=long); // Nonzero correction in time quanta, after the corresponding canReceiverSample
        @signal[canProtocolException](type=long); // 2 * port index + 1 on entry, + 0 after reintegration
        @signal[canWireValidationError](type=long); // Error type found by the shared wire bitstream validator
        @signal[canAckContributor](type=long); // Each contributing receiver port at a transmitter sample or untimed ACK decision
        @signal[canAckSample](type=long); // ACK sample: 2 * observing port index + 1 for dominant, + 0 for recessive
        @signal[packetReceived](type=cPacket); // emitted with each delivered CanSignal upon successful frame reception
        @signal[canBusArbitrationTime](type=simtime_t); // emitted with the elapsed duration of each arbitration phase
        @signal[canBusDataTime](type=simtime_t); // emitted with the elapsed duration of each active frame data phase
        @signal[canBusErrorTime](type=simtime_t); // emitted with the elapsed duration of each error-frame phase
        @signal[canBusOverloadTime](type=simtime_t); // emitted with the elapsed duration of each overload-frame phase
        @signal[canBusIfsTime](type=simtime_t); // emitted with the elapsed duration of each Intermission (IFS) phase
        @signal[canBusNominalTime](type=simtime_t); // emitted with bus occupancy time spent at nominal bit rate
        @signal[canBusDataRateTime](type=simtime_t); // emitted with bus occupancy time spent at fast FD or XL data bit rate
        @statistic[packetReceived](title="bus frames"; source=packetReceived; record=count; interpolationmode=none); // total count of frames delivered by the bus
        @statistic[canBusArbitrationTime](title="bus arbitration phase time"; record=sum; unit=s; interpolationmode=none); // cumulative bus time spent in arbitration
        @statistic[canBusDataTime](title="bus data phase time"; record=sum; unit=s; interpolationmode=none); // cumulative bus time spent in frame transmission
        @statistic[canBusErrorTime](title="bus error phase time"; record=sum; unit=s; interpolationmode=none); // cumulative bus time spent in error frames
        @statistic[canBusOverloadTime](title="bus overload phase time"; record=sum; unit=s; interpolationmode=none); // cumulative bus time spent in overload frames
        @statistic[canBusIfsTime](title="bus IFS phase time"; record=sum; unit=s; interpolationmode=none); // cumulative bus time spent in Intermission (IFS)
        @statistic[canBusNominalTime](title="bus nominal-bitrate occupancy time"; record=sum; unit=s; interpolationmode=none); // cumulative occupancy at nominal bit rate
        @statistic[canBusDataRateTime](title="bus data-bitrate occupancy time"; record=sum; unit=s; interpolationmode=none); // cumulative occupancy at fast FD/XL data bit rate
    gates:
        inout port[]; // bidirectional bus port vector connecting attached CanPhy transceivers
}
