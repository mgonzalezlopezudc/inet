// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwatermobility.livepropulsion;

import inet.mobility.single.UnderwaterMissionMobility;
import inet.power.consumer.SurveyPropulsionEnergyConsumer;
import inet.power.storage.SimpleEpEnergyStorage;

simple UnderwaterSampleCompletionTimer
{
    parameters:
        double completionDelay @unit(s);
        @class(UnderwaterSampleCompletionTimer);
}

network LivePropulsionSurvey
{
    parameters:
        bool completeEarly;
        @display("bgb=300,180");
    submodules:
        propulsion: SurveyPropulsionEnergyConsumer {
            missionModule = "^.survey";
            movingPower = 4W;
            dwellPower = 1W;
            @display("p=185,48");
        }
        energyStorage: SimpleEpEnergyStorage {
            nominalCapacity = 500J;
            @display("p=250,48");
        }
        survey: UnderwaterMissionMobility {
            subjectModule = ".";
            constraintAreaMinZ = -100m;
            constraintAreaMaxZ = 0m;
            startPosition = [50, 50, -10];
            samplePosition = [70, 50, -10];
            completedPosition = [70, 60, -10];
            timedOutPosition = [70, 40, -10];
            approachDuration = 10s;
            dwellDuration = 3s;
            completedLegDuration = 5s;
            timedOutLegDuration = 5s;
            @statistic[missionPhase](source=underwaterMissionPhaseChanged; record=vector; interpolationmode=sample-hold);
            @display("i=misc/sensor;p=50,50");
        }
        sampler: UnderwaterSampleCompletionTimer if completeEarly {
            completionDelay = 2s;
            @display("p=185,108");
        }
}
