// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.physicallayer.wireless.common.base.packetlevel.PropagationBase;

// Constant sound speed, fixed endpoint poses, flat boundaries.
// The arrival encloses the direct ray and each nonzero reflected copy.
module AcousticMultipathPropagation extends PropagationBase
{
    parameters:
        propagationSpeed = default(1500mps);
        double surfaceZ @unit(m) = default(0m);
        double bottomDepth @unit(m);
        double surfacePower = default(0);
        double bottomPower = default(0);
        @class(AcousticMultipathPropagation);
        @display("i=maritime/ssp_propagation");
}
