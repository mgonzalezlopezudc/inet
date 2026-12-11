//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.networklayer.geonetworking;

import inet.common.SimpleModule;

// Shares the geographic scene and ITS time origin between networking and facilities.
simple ItsPosition extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility");
        string coordinateSystemModule = default("^.^.coordinateSystem");
        int epochMilliseconds = default(0); // TAI milliseconds since the ITS epoch at t=0.
        @class(ItsPosition);
        @display("i=misc/globe");
}
