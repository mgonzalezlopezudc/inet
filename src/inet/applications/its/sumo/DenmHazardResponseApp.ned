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
// SUMO via ~SumoMobility. Speed control is released when `releaseDelay` elapses
// (if positive) or when the received DENM is cancelled or expires (if
// `releaseOnCancelOrExpire` is true).
//
// @see ~DenmService, ~SumoMobility, ~IntersectionObservationApp
//
simple DenmHazardResponseApp extends SimpleModule
{
    parameters:
        string denmModule = default("^.denm"); // Module path to the local ~DenmService receiving hazard notifications.
        string mobilityModule = default("^.mobility"); // Module path to the bound ~SumoMobility module.
        bool respondToHazard = default(true); // Enables requesting `warningSpeed` in SUMO upon receiving an active DENM.
        double warningSpeed @unit(mps) = default(16.67mps); // Target vehicle speed requested from SUMO while the hazard reaction is active.
        double releaseDelay @unit(s) = default(0s); // Optional positive duration after which speed control is released; 0 disables timed release.
        bool releaseOnCancelOrExpire = default(true); // Releases SUMO speed control when a cancellation or expiration occurs.
        @class(DenmHazardResponseApp);
        @display("i=block/app");
        @signal[hazardReactionTriggered](type=double); // Emitted with the requested `warningSpeed` when a DENM triggers speed adaptation.
        @signal[hazardReactionCleared](type=long); // Emitted with 1 when the active DENM speed adaptation is released.
        @signal[vehicleSpeed](type=double); // Emitted with the vehicle scalar speed in m/s on each mobility state change.
        @statistic[hazardReactionTriggered](record=count,vector); // Count and speed values of triggered DENM hazard reactions.
        @statistic[hazardReactionCleared](record=count); // Count of cleared DENM hazard reactions.
        @statistic[vehicleSpeed](record=vector; interpolationmode=linear); // Vehicle speed trajectory sampled from SUMO mobility updates.
}
