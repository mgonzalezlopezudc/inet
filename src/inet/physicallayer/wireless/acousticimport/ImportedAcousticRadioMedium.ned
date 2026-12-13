// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Dimensional medium for a fixed set of radios. The dataset
// supplies both delay and environmental power gain at departure.
module ImportedAcousticRadioMedium extends AcousticRadioMedium
{
    parameters:
        string datasetDirectory; // Directory containing the imported acoustic channel dataset.
        string endpointBindings; // Space-separated endpointId=radioPath pairs matching dataset identifiers to radios.
        bool mobileReplay = default(false); // Use the time-indexed v2 dataset and validated mobile endpoints
        bool interpolateSnapshots = default(false); // Interpolate only inside qualified v2 intervals
        propagation.typename = "ImportedAcousticPropagation";
        propagation.channelDataModule = "^.channelData";
        pathLoss.typename = "ImportedAcousticPathLoss";
        pathLoss.channelDataModule = "^.channelData";
        analogModel.typename = default("ImportedAcousticMediumAnalogModel");
        analogModel.attenuateWithCenterFrequency = default(true);
        rangeFilter = "";
        neighborCache.typename = "";
        obstacleLoss.typename = "";
        transmissionPurgeMode = "timer";
    submodules:
        channelData: AcousticChannelData {
            parameters:
                datasetDirectory = parent.datasetDirectory;
                endpointBindings = parent.endpointBindings;
                preloadMobileTracks = parent.mobileReplay;
                mobileReplayEnabled = parent.mobileReplay;
                interpolateSnapshots = parent.interpolateSnapshots;
                @display("p=300,200");
        }
}
