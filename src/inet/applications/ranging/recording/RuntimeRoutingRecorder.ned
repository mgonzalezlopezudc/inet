// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.recording;

import inet.common.SimpleModule;

// Passive capture for the runtime ranging and DBR comparison.
simple RuntimeRoutingRecorder extends SimpleModule
{
    parameters:
        string sourceModule; // Path to the source whose generated records are observed.
        string relayModule; // Path to the forwarding relay under observation.
        string sinkModule; // Path to the application receiving the forwarded records.
        string estimatorModule; // Path to the position estimator whose updates are recorded.
        string rangingRadioModules; // Space-separated paths.
        string ipRadioModules; // Space-separated paths.
        string outputFile; // Destination file for the recorded observations.
        @class(RuntimeRoutingRecorder);
        @display("i=maritime/maritime_logger");
}
