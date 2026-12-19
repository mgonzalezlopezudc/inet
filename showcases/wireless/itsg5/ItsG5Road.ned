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
        @display("bgb=248,150,#f5f8f6,#f5f8f6,0");
        @figure[margin](type=rectangle; pos=-32,0; size=32,150; fillColor=#f5f8f6; lineOpacity=0);
        @figure[frame](type=rectangle; pos=-32,0; size=280,150; lineColor=#c9d6d0);
        @figure[supportPanel](type=rectangle; pos=-20,17; size=256,38; cornerRadius=6; fillColor=#e9f1ed; lineColor=#d4dfd9);
        @figure[roadsidePad](type=rectangle; pos=-21,79; size=42,56; cornerRadius=6; fillColor=#dfeae3; lineColor=#b8cdbf);
        @figure[road](type=rectangle; pos=26,62; size=210,73; cornerRadius=5; fillColor=#a3b2bd; lineColor=#8194a2);
        @figure[roadNorthEdge](type=line; points=32,67,230,67; lineColor=#dfe7ec);
        @figure[roadSouthEdge](type=line; points=32,130,230,130; lineColor=#dfe7ec);
        @figure[laneDivider](type=line; points=32,86,230,86; lineStyle=dashed; lineColor=#f6f8fa);
        @figure[submodules];
    submodules:
        coordinateSystem: SimpleGeographicCoordinateSystem {
            sceneLatitude = 42deg;
            sceneLongitude = -8deg;
            @display("p=154,31;is=vs");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=44,31;is=vs");
        }
        roadside: ItsStation {
            stationId = 100;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside;is=s");
        }
        relay: ItsStation {
            stationId = 200;
            @display("i=automotive/realistic/vehicle,#20807e,46;is=s");
        }
        vehicle: ItsStation {
            stationId = 300;
            @display("i=automotive/realistic/vehicle,#e53935,65;is=s");
        }
        receiver: ItsStation {
            stationId = 400;
            @display("i=automotive/realistic/vehicle;is=s");
        }
}

network ItsG5CamLoad extends ItsG5Road
{
    submodules:
        background: ItsG5LoadStation {
            @display("i=automotive/realistic/vehicle,#20807e,65;is=vs");
        }
}
