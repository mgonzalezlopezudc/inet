// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegateway;

import inet.applications.maritime.MarineObservationRecorder;

// Adds observation recording to the acoustic-to-Ethernet path. Compare gateway
// submissions with records received at the final sink.
//
network RecordedAcousticToWired extends AcousticToWired
{
    submodules:
        recorder: MarineObservationRecorder;
}
