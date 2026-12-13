// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.recording;

import inet.common.SimpleModule;

// Passive capture for the runtime ranging and DBR comparison.
simple RuntimeRoutingRecorder extends SimpleModule
{
    parameters:
        string sourceModule;
        string relayModule;
        string sinkModule;
        string estimatorModule;
        string rangingRadioModules; // Space-separated paths.
        string ipRadioModules; // Space-separated paths.
        string outputFile;
        @class(RuntimeRoutingRecorder);
}
