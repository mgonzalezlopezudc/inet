// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimeswarm;

import inet.applications.maritime.MarineObservationRecorder;
import inet.mobility.single.TurtleMobility;
import inet.node.inet.StandardHost;
import inet.power.consumer.SurveyPropulsionEnergyConsumer;
import inet.power.generator.AlternatingEpEnergyGenerator;

// The paired experiment follows two straight tracks at constant depth.
simple CollectionMobility extends TurtleMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear);
}

// Reuse the scheduled acoustic collection path with a second station and AUV.
network CooperativeCollection extends MaritimeSwarmNetwork
{
    submodules:
        eastSensor: StandardHost {
            @display("p=570,310;i=maritime/sensor");
        }
        eastMule: StandardHost {
            @display("p=500,240;i=maritime/auv");
        }
        drive[2]: SurveyPropulsionEnergyConsumer {
            energySourceModule = index == 0 ? "^.dataMule.energyStorage" : "^.eastMule.energyStorage";
        }
        dock[2]: AlternatingEpEnergyGenerator {
            energySinkModule = index == 0 ? "^.dataMule.energyStorage" : "^.eastMule.energyStorage";
        }
        recorder: MarineObservationRecorder {
            sourceModules = "^.sensor.app[0] ^.eastSensor.app[0]";
            sinkModule = "^.shore.app[1]";
            relayModules = "^.dataMule.app[0] ^.eastMule.app[0] ^.buoy.app[0]";
        }
}
