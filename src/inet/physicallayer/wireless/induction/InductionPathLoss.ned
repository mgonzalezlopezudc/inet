// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.induction;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Coaxial loops with a small pickup in the quasi-static field of the source.
// Transmit power is RMS current squared times drive resistance. The open-circuit
// voltage gives an ideal resistive load estimate. Use unity antenna gains.
module InductionPathLoss extends Module like IPathLoss
{
    parameters:
        double sourceRadius @unit(m); // Circular drive loop radius
        double pickupRadius @unit(m); // Circular receiver loop radius
        int sourceTurns;
        int pickupTurns;
        double driveResistance @unit(Ohm); // Effective resistance used to infer current
        double loadResistance @unit(Ohm); // Ideal load resistance
        double powerAttenuation @unit(per_m) = default(0per_m); // Extra exponential power decay coefficient
        @class(InductionPathLoss);
        @display("i=block/control");
}
