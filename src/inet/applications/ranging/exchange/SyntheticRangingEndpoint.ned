//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Static laboratory two-way timing with directly connected whole-frame radios.
simple SyntheticRangingEndpoint extends SimpleModule
{
    parameters:
        bool initiator = default(false); // Send ranging requests when true, otherwise answer requests.
        string clockModule = default("^.clock"); // Path to the local clock used to time the exchange.
        int requesterId = default(1); // Identifier carried by the endpoint requesting a range.
        int responderId = default(2); // Identifier of the responding endpoint for a single-anchor exchange.
        string frameId = default("tank"); // Coordinate frame shared by the range producer and estimator.
        string referenceId = default("reference"); // Anchor label used to associate a range with a known position.
        double initiatorClockRate = default(1); // Initiator clock seconds per simulation second.
        double responderClockRate = default(1); // Responder clock seconds per simulation second.
        bool calibrateResponderRate = default(false); // Estimate the remote rate from two round trips to the same stationary anchor.
        bool allowRequestedTurnaround = default(false); // Allow the private calibration request to specify a responder-clock delay.
        double calibrationTurnaroundShort @unit(s) = default(0.06s);
        double calibrationTurnaroundLong @unit(s) = default(0.2s);
        double soundSpeed @unit(mps) = default(1500mps); // Propagation speed used to convert elapsed travel time to distance.
        double responseTimeout @unit(s) = default(0.7s); // Maximum wait for a response before the measurement fails.
        double turnaround @unit(s) = default(0.06s); // Responder processing interval between request reception and reply.
        string acquisitionMode = default("external"); // external trigger or sequential anchor list
        string anchorList = default(""); // LF-separated responderId,referenceId,clockRate
        double acquisitionStartTime @unit(s) = default(0s); // Time of the first measurement in sequential mode.
        double interAnchorInterval @unit(s) = default(10ms); // Spacing between successive anchor acquisitions.
        string uncertaintyModule = default(""); // Optional same-node source of positionUncertainty; enables adaptive sequential acquisition.
        double relaxedAnchorInterval @unit(s) = default(2s); // Longer spacing while estimated position uncertainty is low.
        double uncertaintyLowThreshold @unit(m) = default(0.55m); // Enter relaxed acquisition at or below this root covariance trace.
        double uncertaintyHighThreshold @unit(m) = default(0.85m); // Return to fast acquisition at or above this root covariance trace.
        double uncertaintyMaxAge @unit(s) = default(0.75s); // Use fast acquisition when uncertainty feedback expires.
        bool recordRequests = default(false); // Record submitted acoustic requests and responder IDs.
        string anchorSelectionModule = default(""); // Optional same-node position estimate source for information-based anchor selection.
        double anchorScoreMaxAge @unit(s) = default(0.75s); // Maximum age of position covariance feedback.
        double anchorRevisitInterval @unit(s) = default(12s); // Prioritize an eligible anchor that has not been attempted for this interval.
        double anchorFailureBackoff @unit(s) = default(anchorSelectionModule != "" ? 5s : 0s); // Defer an anchor after a transmitted request expires; zero disables deferral.
        bool timestampAtMidpoint = default(false); // Stamp valid range observations at the request-end/reply-start midpoint for moving platforms.
        string estimatorModule = default(""); // optional same-node estimator
        @class(SyntheticRangingEndpoint);
        @lifecycleSupport;
        @display("i=maritime/acoustic_ranging");
        @signal[observationGroup](type=inet::SyntheticRangeObservationGroup); // Ranges from one observation time and coordinate frame, borrowed during the callback.
        @signal[clockRateEstimate](type=double); // Remote clock rate inferred from two round trips.
        @statistic[clockRateEstimate](source=clockRateEstimate;record=vector);
        @signal[fastAcquisition](type=long); // 1 for fast acquisition, 0 for relaxed acquisition.
        @statistic[fastAcquisition](source=fastAcquisition;record=vector);
        @signal[requestAnchor](type=long); // Responder identifier of each submitted request.
        @statistic[requestAnchor](source=requestAnchor;record=count,vector);
        @signal[anchorSelectionReason](type=long); // 0 round robin, 1 revisit, 2 predicted information gain.
        @statistic[anchorSelectionReason](source=anchorSelectionReason;record=vector);
        @signal[selectedAnchorGain](type=double); // Predicted reduction of position covariance trace in m² for information-based decisions.
        @statistic[selectedAnchorGain](source=selectedAnchorGain;record=vector);
        @signal[anchorBackoffWait](type=double); // Time until the next eligible anchor when all are deferred.
        @statistic[anchorBackoffWait](source=anchorBackoffWait;record=vector);
    gates:
        input requestIn @loose; // Trigger a range measurement in external acquisition mode.
        input radioIn; // Incoming packets from the radio.
        output radioOut; // Packets submitted for radio transmission.
}
