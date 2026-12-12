// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acousticfama;

import inet.linklayer.base.MacProtocolBase;
import inet.linklayer.contract.IMacProtocol;

// Ideal-clock reservation MAC for the private FAMA frame.
simple AcousticFamaMac extends MacProtocolBase like IMacProtocol
{
    parameters:
        string address = default("auto");
        int mtu @unit(B) = default(220B);
        double bitrate @unit(bps);
        double epoch @unit(s) = default(0s);
        double slotDuration @unit(s) = default(1s);
        double maxPropagation @unit(s) = default(0.5s);
        double guard @unit(s) = default(0.25s);
        double controlDuration @unit(s) = default(0.25s);
        bool protectedIdentity = default(false);
        bool negativeAcknowledgments = default(false); // Requires protected DATA identity on both peers.
        double maxDataDuration @unit(s) = default(protectedIdentity ? 0.81s : 0.8s);
        double maxExchangeAge @unit(s) = default(60s);
        int historyCapacity = default(128);
        int maxRetries = default(3);
        int backoffWindow = default(4);
        int backoffRng = default(0);
        @class(AcousticFamaMac);
        @signal[linkBroken](type=inet::Packet);
        @signal[reservationSucceeded](type=inet::Packet);
        @signal[reservationFailed](type=inet::Packet);
        @signal[corruptGrantIdentity](type=inet::Packet);
        @signal[backoffSlots](type=long);
        @statistic[reservationSucceeded](source=count(reservationSucceeded); record=last);
        @statistic[reservationFailed](source=count(reservationFailed); record=last);
}
