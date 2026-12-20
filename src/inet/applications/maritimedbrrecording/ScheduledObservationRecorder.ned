// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedbrrecording;

import inet.common.SimpleModule;

// Checks and records identities and bytes along the scheduled observation path.
simple ScheduledObservationRecorder extends SimpleModule
{
    parameters:
        string sourceModule; // Path to the source whose generated records are observed.
        string relayModule; // Path to the forwarding relay under observation.
        string surfaceModule; // Path to the surface recipient of the acoustic transmission.
        string gatewayModule; // Path to the gateway submitting observations for onward delivery.
        string surfaceClaModule; // Path to the surface node's bundle convergence layer.
        string relayClaModule; // Path to the intermediate bundle relay's convergence layer.
        string shoreClaModule; // Path to the shore node's bundle convergence layer.
        string shoreSinkModule; // Path to the final service receiving observations at shore.
        string estimatorModule; // Path to the position estimator whose updates are recorded.
        bool expectDelivery; // Expected final delivery outcome for the selected experiment.
        string outputFile; // Destination file for the recorded observations.
        @class(ScheduledObservationRecorder);
        @display("i=maritime/maritime_logger");
}
