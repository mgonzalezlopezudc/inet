// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

// Keep all ray power and echo tails available to the interference calculation.
module AcousticMultipathRadioMedium extends AcousticRadioMedium
{
    parameters:
        propagation.typename = "AcousticMultipathPropagation";
        analogModel.typename = "AcousticMultipathAnalogModel";
        pathLoss.typename = "AcousticPathLoss";
        obstacleLoss.typename = "";
        neighborCache.typename = "";
        rangeFilter = "";
}
