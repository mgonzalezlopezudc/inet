// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acousticfama;

import inet.linklayer.base.MacProtocolBase;
import inet.linklayer.contract.IMacProtocol;

// Ideal-clock reservation MAC for the private FAMA frame.
simple AcousticFamaMac extends MacProtocolBase like IMacProtocol
{
    parameters:
        string address = default("auto"); // Link-layer address of this interface. The auto setting allocates one.
        int mtu @unit(B) = default(220B); // Maximum packet size accepted from the upper layer.
        double bitrate @unit(bps); // Data rate used to translate a packet length into airtime.
        double epoch @unit(s) = default(0s); // Simulation time of the common slot origin for all participants.
        double slotDuration @unit(s) = default(1s); // Interval between consecutive slot boundaries.
        double maxPropagation @unit(s) = default(0.5s); // Upper bound on one-way propagation delay between peers.
        double guard @unit(s) = default(0.25s); // Time reserved to separate transmissions in adjacent slots.
        double controlDuration @unit(s) = default(0.25s); // Airtime budget for a control frame.
        bool protectedIdentity = default(false); // Use the DATA format with a separately verifiable identity prefix.
        bool negativeAcknowledgments = default(false); // Requires protected DATA identity on both peers.
        bool allowBroadcast = default(false); // Permit one-hop broadcast DATA transmission on contention slots while honoring reservation deferral.
        double maxDataDuration @unit(s) = default(protectedIdentity ? 0.81s : 0.8s); // Maximum permitted DATA airtime including framing.
        double maxExchangeAge @unit(s) = default(60s); // Maximum time allowed for a pending FAMA exchange.
        int historyCapacity = default(128); // Maximum identities retained for duplicate detection.
        int maxRetries = default(3); // Retransmission limit for a failed exchange.
        bool waitForGrantExpiry = default(false); // After missing CTS, defer retry until the possible receiver grant expires.
        int backoffWindow = default(4); // Size of the random backoff window in slots.
        int backoffRng = default(0); // Local random number stream used to draw backoff values.
        @class(AcousticFamaMac);
        @signal[linkBroken](type=inet::Packet); // Frame dropped after retry exhaustion, excluding exchange expiry.
        @signal[reservationSucceeded](type=inet::Packet); // Frame for which the reservation exchange completed successfully.
        @signal[reservationFailed](type=inet::Packet); // Frame discarded after exchange expiry or retry exhaustion.
        @signal[corruptGrantIdentity](type=inet::Packet); // Damaged frame for which the protected identity can still be examined.
        @signal[backoffSlots](type=long); // Number of slots selected for the next contention delay.
        @statistic[reservationSucceeded](source=count(reservationSucceeded); record=last); // Frame for which the reservation exchange completed successfully.
        @statistic[reservationFailed](source=count(reservationFailed); record=last); // Frame discarded after exchange expiry or retry exhaustion.
        @display("i=maritime/acoustic_mac");
}
