// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.common.SimpleModule;

// Loads effective path data and binds dataset endpoints to radios. Fixed paths and
// prepared mobile tracks use the same departure time for selecting delay and
// attenuation. Configure a separate directed link for each direction used by the
// experiment.
//
simple AcousticChannelData extends SimpleModule
{
    parameters:
        string datasetDirectory; // Directory containing the imported acoustic channel dataset.
        string endpointBindings; // Space-separated endpointId=radioPath pairs matching dataset identifiers to radios.
        bool preloadMobileTracks = default(false); // Validates and binds v2 tracks for the reader fixture
        bool mobileReplayEnabled = default(false); // Use version 2 endpoint tracks for mobile channel replay.
        bool interpolateSnapshots = default(false); // Interpolate delay and power gain only across intervals approved by the dataset.
        int maxDatasetBytes @unit(B) = default(67108864B); // Byte budget for loading the acoustic dataset.
        int maxFrequencyRows = default(1000000); // Maximum number of frequency sample rows accepted during import.
        int maxEndpoints = default(128); // Maximum endpoint count accepted during import.
        int maxDirectedLinks = default(16384); // Maximum number of ordered transmitter and receiver pairs.
        @class(AcousticChannelData);
        @display("i=maritime/channel_profile");
}
