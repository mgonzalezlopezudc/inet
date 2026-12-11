// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.common.SimpleModule;

// Reads fixed-endpoint effective channel data once and binds each endpoint to
// one radio. endpointBindings contains space-separated id=radio-path pairs.
simple AcousticChannelData extends SimpleModule
{
    parameters:
        string datasetDirectory;
        string endpointBindings;
        bool preloadMobileTracks = default(false); // Validates and binds v2 tracks for the reader fixture
        bool mobileReplayEnabled = default(false);
        bool interpolateSnapshots = default(false);
        int maxDatasetBytes @unit(B) = default(67108864B);
        int maxFrequencyRows = default(1000000);
        int maxEndpoints = default(128);
        int maxDirectedLinks = default(16384);
        @class(AcousticChannelData);
        @display("i=block/table");
}
