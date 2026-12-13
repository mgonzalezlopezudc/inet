//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.maritimedbr;

import inet.applications.underwaterrouting.UnderwaterDbr;

// Encodes the source payload as a maritime observation before DBR transmission.
simple MarineDbrObservationForwarder extends UnderwaterDbr
{
    parameters:
        @class(MarineDbrObservationForwarder);
}
