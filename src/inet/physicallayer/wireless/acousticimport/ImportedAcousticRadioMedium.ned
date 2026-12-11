// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Dimensional medium for a fixed set of stationary radios. The dataset
// supplies both delay and environmental power gain at departure.
module ImportedAcousticRadioMedium extends AcousticRadioMedium
{
    parameters:
        string datasetDirectory;
        string endpointBindings;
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
                @display("p=300,200");
        }
}
