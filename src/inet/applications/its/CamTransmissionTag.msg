//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;
import inet.common.geometry.Geometry;

namespace inet;

class CamTransmissionTag extends TagBase
{
    Coord position;
    double heading;
    double speed;
}
