// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevderecording;

import inet.common.SimpleModule;

// Records observation identities and gateway service events for a single sink.
simple MarineBearerRecorder extends SimpleModule
{
    parameters:
        string sourceModules; // Space-separated paths to MarineObservationSource modules.
        string gatewayModule; // Path to MarineMultiBearerGateway or its SAT subclass.
        string sinkModule; // Path to the final MarineObservationSink.
        string outputFile; // CSV capture created for this run.
        @class(MarineBearerRecorder);
        @display("i=maritime/maritime_logger");
}
