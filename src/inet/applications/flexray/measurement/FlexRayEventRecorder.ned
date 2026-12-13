//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.flexray.measurement;

import inet.common.SimpleModule;

//
// Experiment-side recorder that captures FlexRay application, buffer, wire, and rejection events to TSV traces and a JSON manifest.
//
// When `enabled` is `true`, subscribes to the configured application, controller,
// ~FlexRayPhy (`wireSources`), and frame-rejection modules during initialization
// and writes `<outputPrefix>-application-events.tsv`,
// `<outputPrefix>-buffer-events.tsv`, `<outputPrefix>-wire-events.tsv`, and
// `<outputPrefix>-manifest.json` under `outputDir`. Existing output files are
// never overwritten, and monitored ~FlexRayPhy nodes require `hasStatus = true`
// so `NodeStatus` operational interruptions are recorded in the manifest.
//
// @see ~FlexRayDemoApp, ~FlexRayController, ~FlexRayPhy
//
simple FlexRayEventRecorder extends SimpleModule
{
    parameters:
        bool enabled = default(false); // Enables trace and manifest recording when `true`.
        string outputDir = default("${resultdir}"); // Directory path where TSV traces and the JSON manifest are written (supports OMNeT++ config variables).
        string outputPrefix = default(""); // Non-empty filename prefix prepended to all generated trace and manifest files when `enabled` is `true`.
        string applicationSources = default(""); // Space-separated module paths emitting `applicationEvent` signals (typically ~FlexRayDemoApp).
        string bufferSources = default(""); // Space-separated module paths emitting `bufferEvent` signals (typically ~FlexRayController).
        string wireSources = default(""); // Space-separated ~FlexRayPhy module paths emitting wire reception signals (each containing node requires `hasStatus = true`).
        string rejectionSources = default(""); // Space-separated module paths emitting `frameRejected` signals (typically ~FlexRayController).
        @class(::inet::flexray::FlexRayEventRecorder);
        @display("i=block/sink");
}
