// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegateway;

import inet.applications.maritime.MarineObservationRecorder;

network RecordedAcousticToWired extends AcousticToWired
{
    submodules:
        recorder: MarineObservationRecorder;
}
