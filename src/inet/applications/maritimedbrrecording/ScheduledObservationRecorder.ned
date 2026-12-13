// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedbrrecording;

import inet.common.SimpleModule;

// Checks and records identities and bytes along the scheduled observation path.
simple ScheduledObservationRecorder extends SimpleModule
{
    parameters:
        string sourceModule;
        string relayModule;
        string surfaceModule;
        string gatewayModule;
        string surfaceClaModule;
        string relayClaModule;
        string shoreClaModule;
        string shoreSinkModule;
        string estimatorModule;
        bool expectDelivery;
        string outputFile;
        @class(ScheduledObservationRecorder);
}
