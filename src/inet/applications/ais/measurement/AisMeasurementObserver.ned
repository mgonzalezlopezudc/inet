// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ais.measurement;

import inet.common.SimpleModule;

// Records borrowed AIS and radio signal data for offline experiment analysis.
// Place beside the AIS stations and use patterns matching their module names.
simple AisMeasurementObserver extends SimpleModule
{
    parameters:
        string outputFile; // Destination file for the recorded observations.
        string sources = default("*"); // Station name patterns to include in the measurement output.
        string receivers; // Match expression over sibling station names, e.g. "shore OR ship[100]".
        bool includeVdes = default(false); // Also observe the AIS subsystem of VDES stations with a separate aisMac.
        bool recordArrivals = default(false); // Include radio arrival events as well as decoded traffic.
        double trackerSampleInterval @unit(s) = default(0s); // Zero disables sampling.
        string trackingSources = default("ship[*]"); // Patterns selecting stations whose tracking observations are recorded.
        @class(ais::AisMeasurementObserver);
        @display("i=maritime/maritime_logger");
}
