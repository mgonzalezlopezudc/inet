// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwatermobility.livepropulsion;

import inet.mobility.single.UnderwaterMissionMobility;
import inet.power.consumer.SurveyPropulsionEnergyConsumer;
import inet.power.storage.SimpleEpEnergyStorage;

// Answers a sampling request after a configured delay so the mission can leave the
// sampling waypoint early.
//
simple UnderwaterSampleCompletionTimer
{
    parameters:
        double completionDelay @unit(s); // Time from a sampling request to its completion indication.
        @class(UnderwaterSampleCompletionTimer);
        @display("i=block/timer");
}

// Drives propulsion power from mission phase changes. Compare a completed sample with a
// dwell timeout to see how the departure path changes energy use.
//
network LivePropulsionSurvey
{
    parameters:
        bool completeEarly; // Enable the timer that completes sampling before the dwell timeout.
        @display("bgb=360,220,#bfe3f6");
        @figure[waterDeep](type=rectangle; pos=0,115; size=360,105; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
    submodules:
        propulsion: SurveyPropulsionEnergyConsumer {
            missionModule = "^.survey";
            movingPower = 4W;
            dwellPower = 1W;
            @display("p=205,48;is=s");
        }
        energyStorage: SimpleEpEnergyStorage {
            nominalCapacity = 500J;
            @display("p=295,48;is=s");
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
            @statistic[missionPhase](source=underwaterMissionPhaseChanged; record=vector; interpolationmode=sample-hold); // Mission phase held until the next transition, from approach through parking.
            @display("i=maritime/auv;p=50,50");
        }
        sampler: UnderwaterSampleCompletionTimer if completeEarly {
            completionDelay = 2s;
            @display("p=185,108");
        }
}
