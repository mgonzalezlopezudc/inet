// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.wireless.maritimepropagation;

import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Records minimum desired signal power at the end of each reception for comparing
// propagation models.
//
module MaritimeLinkRadio extends GenericRadio
{
    parameters:
        @statistic[desiredSignalPower](source=receptionMinSignalPower(receptionEnded); record=vector; unit=W); // Minimum desired signal power in watts during the completed reception.
}

// Compares surface propagation models on a direct link between independently positioned
// antennas. The geographic coordinate system supplies the Earth reference.
//
network MaritimePropagation
{
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem;
        radioMedium: ScalarRadioMedium;
        transmitterMobility: StationaryMobility;
        receiverMobility: StationaryMobility;
        source: ActivePacketSource;
        transmitter: MaritimeLinkRadio;
        receiver: MaritimeLinkRadio;
        sink: PassivePacketSink;
    connections allowunconnected:
        source.out --> transmitter.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
