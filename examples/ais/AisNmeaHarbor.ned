// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.ais;

import inet.applications.ais.AisNmeaRecorder;

// Adds an NMEA recorder to the AIS harbor. Select the station to distinguish its own
// transmissions from the reports it receives.
//
network AisNmeaHarbor extends AisHarbor
{
    submodules:
        recorder: AisNmeaRecorder;
}
