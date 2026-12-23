//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.common.SimpleModule;

//
// Digital 10 Mbit/s physical layer for one FlexRay channel driven by the node's local oscillator.
//
// Bridges ~FlexRayController and a 10 Mbit/s ~FlexRayWire medium with
// multi-transmission `txUpdate` support. Encodes and transmits frames (TSS, FSS,
// 10-bit BSS-framed bytes, FES, and optional DTS for dynamic frames) as well as
// driven-low intervals (wakeup symbols and CAS), tracks concurrent wire
// receptions for overlap corruption, samples the BSS reference strobe against
// the local ~OscillatorBasedClock, detects 80-bit frame thresholds, CAS pulses,
// 11-bit idle delimiters, and wakeup patterns/collisions, and reports
// physical-layer event indications back to ~FlexRayController.
//
// @see ~FlexRayController, ~FlexRayInterface, ~FlexRayWire, ~FlexRayActiveStar, ~OscillatorBasedClock
//
simple FlexRayPhy extends SimpleModule
{
    parameters:
        string clockModule; // Path to the node's ~OscillatorBasedClock module used for bit timing and reference strobe capture.
        bool initiallyAwake; // Whether the bus driver starts enabled (`true`) or asleep listening for remote wakeup (`false`).
        @class(::inet::flexray::FlexRayPhy);
        @signal[wireTransmissionStarted](type=cPacket);
        @signal[wireTransmissionEnded](type=long);
        @signal[wireReceptionStarted](type=cPacket);
        @signal[wireReceptionUpdated](type=cPacket);
        @signal[packetReceivedFromLower](type=inet::Packet);
        @signal[channelIdle](type=simtime_t);
        @signal[remoteWakeup](type=long);
        @signal[collisionWireLow](type=bool); // Combined incoming level while monitoring a wakeup collision.
        @signal[frameTransmissionStarted](type=long);
        @statistic[frameTransmissionStarted](record=vector);
    gates:
        input controllerIn; // Receives transmission, abort, driver-enable, and wakeup-configuration commands from ~FlexRayController.
        output controllerOut; // Sends physical-layer event indications (start, reference strobe, header, decoded frame, error, idle, CAS, wakeup) to ~FlexRayController.
        inout wire; // Bidirectional 10 Mbit/s wired interface connected to a ~FlexRayWire channel.
}
