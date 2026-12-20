// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ais;

import inet.common.SimpleModule;

// Converts received AIS reports to NMEA AIVDM sentences and optionally records own
// transmissions as AIVDO. The sentenceEncoded signal is emitted for each fragment even
// when file output is disabled.
//
simple AisNmeaRecorder extends SimpleModule
{
    parameters:
        string stationModule = default(""); // Path to the station containing the reporting and mac submodules.
        string outputFile = default(""); // Optional binary output file for the NMEA sentences. Empty keeps signal output only.
        bool recordOwnReports = default(true); // Include own transmissions as AIVDO sentences alongside received AIVDM sentences.
        @class(ais::AisNmeaRecorder);
        @display("i=maritime/maritime_logger");
        @signal[sentenceEncoded](type=string); // One checksummed NMEA sentence per fragment, including its line terminator.
}
