// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegatewayvde;

import inet.applications.maritime.MarineObservationRecorder;

network RecordedVdeTerGateway extends VdeTerGateway
{
    submodules:
        recorder: MarineObservationRecorder;
}
