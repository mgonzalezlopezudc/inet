// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.common.SimpleModule;

// Records observation packet signals and independent totals for one final sink.
simple MarineObservationRecorder extends SimpleModule
{
    parameters:
        string sourceModules; // Space-separated paths to MarineObservationSource modules.
        string sinkModule; // Path to the final MarineObservationSink.
        string relayModules = default(""); // Optional intermediate applications emitting serialized observation packet signals, in path order.
        string outputFile; // Destination file for the recorded observations.
        @class(MarineObservationRecorder);
        @display("i=maritime/maritime_logger");
}
