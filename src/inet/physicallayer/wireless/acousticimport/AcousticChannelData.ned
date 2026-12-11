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
        @class(AcousticChannelData);
        @display("i=block/table");
}
