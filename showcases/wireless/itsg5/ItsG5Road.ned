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
        @display("bgb=460,220");
    submodules:
        coordinateSystem: SimpleGeographicCoordinateSystem {
            sceneLatitude = 42deg;
            sceneLongitude = -8deg;
        }
        radioMedium: Ieee80211ScalarRadioMedium;
        roadside: ItsStation {
            stationId = 100;
            roadsideUnit = true;
            @display("i=device/antennatower");
        }
        relay: ItsStation {
            stationId = 200;
        }
        vehicle: ItsStation {
            stationId = 300;
        }
        receiver: ItsStation {
            stationId = 400;
        }
}
