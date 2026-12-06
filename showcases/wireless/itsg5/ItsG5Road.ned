//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5;

import inet.common.geometry.common.SimpleGeographicCoordinateSystem;
import inet.node.its.ItsStation;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;

network ItsG5Road
{
    parameters:
        @display("bgb=224,142,#f4f7fa,#b8c5d0,1");
        @figure[margin](type=rectangle; pos=-30,0; size=30,142; fillColor=#f4f7fa; lineOpacity=0);
        @figure[road](type=rectangle; pos=-26,80; size=236,50; fillColor=#e0e7ee; lineColor=#bac6d0);
        @figure[submodules];
    submodules:
        coordinateSystem: SimpleGeographicCoordinateSystem {
            sceneLatitude = 42deg;
            sceneLongitude = -8deg;
            @display("p=154,38;is=s");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=44,38;is=s");
        }
        roadside: ItsStation {
            stationId = 100;
            roadsideUnit = true;
            @display("i=device/antennatower;is=s");
        }
        relay: ItsStation {
            stationId = 200;
            @display("i=misc/car;is=s");
        }
        vehicle: ItsStation {
            stationId = 300;
            @display("i=misc/car2;is=s");
        }
        receiver: ItsStation {
            stationId = 400;
            @display("i=misc/car3;is=s");
        }
}

network ItsG5CamLoad extends ItsG5Road
{
    submodules:
        background: ItsG5LoadStation;
}
