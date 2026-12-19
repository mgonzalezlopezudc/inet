//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5;

import inet.common.geometry.common.SimpleGeographicCoordinateSystem;
import inet.node.its.ItsStation;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.automotive.ItsPacketExchangeCanvasVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

network ItsG5Road
{
    parameters:
        @display("bgb=830,431,#edf4f4");
        @figure[header](type=rectangle; pos=0,0; size=830,59; fillColor=#17344a; lineOpacity=0);
        @figure[title](type=text; pos=22,16; text="ITS-G5   /   Roadside communication"; font=Sans,15,bold; color=#ffffff);
        @figure[key](type=text; pos=481,22; text="Ring   Submission       Arrow   Accepted message"; font=Sans,10; color=#bce9e5);
        @figure[verge](type=rectangle; pos=0,176; size=830,129; fillColor=#dae9df; lineOpacity=0);
        @figure[roadsidePad](type=rectangle; pos=27,199; size=112,82; cornerRadius=12; fillColor=#f3f8f4; lineColor=#b4cfc5);
        @figure[road](type=rectangle; pos=155,186; size=675,108; cornerRadius=6; fillColor=#a8bac3; lineColor=#90a5b3);
        @figure[roadNorthEdge](type=line; points=161,192,824,192; lineColor=#ffffff; lineWidth=2);
        @figure[roadSouthEdge](type=line; points=161,288,824,288; lineColor=#ffffff; lineWidth=2);
        @figure[laneDivider](type=line; points=161,211,824,211; lineStyle=dashed; lineWidth=2; lineColor=#f6f8fa);
        @figure[scale](type=polyline; points=37,151,37,158,142,158,142,151; lineColor=#456575; lineWidth=2);
        @figure[scaleText](type=text; pos=89,141; anchor=c; text="30 m"; font=Sans,9; color=#456575);
        @figure[supportPanel](type=rectangle; pos=420,319; size=400,102; cornerRadius=8; fillColor=#e2ebef; lineOpacity=0);
        @figure[submodules];
    submodules:
        coordinateSystem: SimpleGeographicCoordinateSystem {
            sceneLatitude = 42deg;
            sceneLongitude = -8deg;
            @display("p=692,338;is=vs");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=508,338;is=vs");
        }
        roadside: ItsStation {
            stationId = 100;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside");
        }
        relay: ItsStation {
            stationId = 200;
            @display("i=automotive/realistic/vehicle,#20807e,46");
        }
        vehicle: ItsStation {
            stationId = 300;
            @display("i=automotive/realistic/vehicle,#e53935,65");
        }
        receiver: ItsStation {
            stationId = 400;
            @display("i=automotive/realistic/vehicle");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            viewScale = "3.5 3.5";
            viewTranslation = "83 -110";
            animationSpeed = default(0.25);
            @display("p=508,385;is=vs");
        }
        exchangeVisualizer: ItsPacketExchangeCanvasVisualizer {
            panelPosition = "20 329";
            displayDelays = default(true);
            @display("p=692,385;is=vs");
        }
}

network ItsG5CamLoad extends ItsG5Road
{
    submodules:
        background: ItsG5LoadStation {
            @display("i=automotive/realistic/vehicle,#20807e,65;is=vs");
        }
}
