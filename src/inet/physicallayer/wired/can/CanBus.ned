//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// Event-driven shared wired CAN bus implementing ISO 11898-1:2024 non-destructive
// CSMA/CR priority arbitration, wired-AND ACK aggregation, and Error/Overload
// frame superposition without per-bit simulation events.
//
simple CanBus extends SimpleModule like ICanBus
{
    parameters:
        @class(CanBus);
        @display("i=misc/node_vs");
        double arbitrationWindow @unit(s) = default(0s); // <= half nominal bit time; folded into T_frame
        double nominalBitrate @unit(bps) = default(500kbps);
        bool enablePropagationDelay = default(false);    // opt-in analytical propagation-delay check
        bool enableNominalSampling = default(false);     // opt-in receiver sampling through nominal and data phases
        bool enableAckTiming = default(false);           // sample propagated ACK pulses on each transmitter's nominal clock with exact timing
        bool enableReceiverTrailerSampling = default(false); // sample ACK and EOF on receiver clocks, implies ACK timing
        double busLength @unit(m) = default(0m);         // cable length used when nodePositions is empty
        double propagationSpeed @unit(mps) = default(2e8mps);
        string nodePositions = default("");              // optional comma-separated per-port meter offsets
        bool reportArbitrationLossAtBitTime = default(false); // delay CAN_SIG_ARB_LOST to actual losing bit time
        @signal[packetReceived](type=cPacket);
        @signal[canBusArbitrationTime](type=simtime_t);
        @signal[canBusDataTime](type=simtime_t);
        @signal[canBusErrorTime](type=simtime_t);
        @signal[canBusOverloadTime](type=simtime_t);
        @signal[canBusIfsTime](type=simtime_t);
        @signal[canBusNominalTime](type=simtime_t);
        @signal[canBusDataRateTime](type=simtime_t);
        @statistic[packetReceived](title="bus frames"; source=packetReceived; record=count; interpolationmode=none);
        @statistic[canBusArbitrationTime](title="bus arbitration phase time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusDataTime](title="bus data phase time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusErrorTime](title="bus error phase time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusOverloadTime](title="bus overload phase time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusIfsTime](title="bus IFS phase time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusNominalTime](title="bus nominal-bitrate occupancy time"; record=sum; unit=s; interpolationmode=none);
        @statistic[canBusDataRateTime](title="bus data-bitrate occupancy time"; record=sum; unit=s; interpolationmode=none);
    gates:
        inout port[];
}
