//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

//
// Vehicle-side closed-loop responder connecting ~DenmService hazards to ~SumoMobility.
//
// Subscribes to `denmReceived` and `denmExpired` on `denmModule` and to
// `mobilityStateChanged` on `mobilityModule`. When an active (non-cancellation)
// DENM is accepted and `respondToHazard` is true, requests `warningSpeed` from
// SUMO via ~SumoMobility. Each originating station and sequence has its own
// release deadline, measured from first acceptance. The last active reaction
// withdraws this application's target. Other applications retain their targets.
//
// @see ~DenmService, ~SumoMobility, ~IntersectionObservationApp
//
simple DenmHazardResponseApp extends SimpleModule
{
    parameters:
        string denmModule = default("^.denm"); // Module path to the local ~DenmService receiving hazard notifications.
        string mobilityModule = default("^.mobility"); // Module path to the bound ~SumoMobility module.
        string positionModule = default("^.position"); // Geographic conversion and ITS time origin.
        bool aheadOnly = default(false); // Accept events ahead of the vehicle at reception, within the lateral tolerance.
        double lateralTolerance @unit(m) = default(5m); // Half-width of the straight approach corridor.
        bool respondToHazard = default(true); // Enables requesting `warningSpeed` in SUMO upon receiving an active DENM.
        double warningSpeed @unit(mps) = default(16.67mps); // Target vehicle speed requested from SUMO while the hazard reaction is active.
        double releaseDelay @unit(s) = default(0s); // Optional positive duration after which speed control is released; 0 disables timed release.
        bool releaseOnCancelOrExpire = default(true); // Removes only the matching action on cancellation or expiry.
        @class(DenmHazardResponseApp);
        @display("i=block/app");
        @signal[hazardReactionTriggered](type=double); // Emitted with the requested `warningSpeed` when a DENM triggers speed adaptation.
        @signal[hazardReactionCleared](type=long); // Emitted with 1 when the active DENM speed adaptation is released.
        @signal[vehicleSpeed](type=double); // Emitted with the vehicle scalar speed in m/s on each mobility state change.
        @signal[hazardReceptionDelay](type=simtime_t);
        @signal[hazardResponseDelay](type=simtime_t);
        @signal[activeHazards](type=long);
        @statistic[hazardReceptionDelay](unit=s; record=vector,mean); // Detection to first accepted warning per reaction.
        @statistic[hazardResponseDelay](unit=s; record=vector,mean); // Detection to first observed decrease after the request.
        @statistic[activeHazards](record=vector,max); // Number of simultaneous reactions.
        @statistic[hazardReactionTriggered](record=count,vector); // Count and speed values of triggered DENM hazard reactions.
        @statistic[hazardReactionCleared](record=count); // Count of cleared DENM hazard reactions.
        @statistic[vehicleSpeed](record=vector; interpolationmode=linear); // Vehicle speed trajectory sampled from SUMO mobility updates.
}
