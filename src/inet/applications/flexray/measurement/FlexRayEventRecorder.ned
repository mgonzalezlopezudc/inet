//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.flexray.measurement;

import inet.common.SimpleModule;

// Experiment-side TSV and JSON manifest recorder observing FlexRay events.
simple FlexRayEventRecorder extends SimpleModule
{
    parameters:
        bool enabled = default(false);
        string outputDir = default("${resultdir}");
        string outputPrefix = default("");
        string applicationSources = default("");
        string bufferSources = default("");
        string wireSources = default("");
        string rejectionSources = default("");
        @class(::inet::flexray::FlexRayEventRecorder);
        @display("i=block/sink");
}
