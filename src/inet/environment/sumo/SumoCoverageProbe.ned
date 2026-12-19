//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.environment.sumo;

import inet.common.SimpleModule;

//
// Sample an isotropic point source through the radio medium's distance and
// obstacle loss models. Use a deterministic distance model such as
// ~FreeSpacePathLoss. Select a sampling interval that resolves vehicle motion.
//
// At each sample time, receivedPower contains rows of receivers with x varying
// fastest, beginning at (firstX, firstY). Every row has columns samples.
// Grid coordinates refer to the INET scene. The probe transmits no packets.
// It excludes interference, receiver processing and antenna pattern gains.
//
simple SumoCoverageProbe extends SimpleModule
{
    parameters:
        string radioMediumModule = default("^.radioMedium"); // Medium supplying propagation and losses
        double frequency @unit(Hz) = default(5.9GHz); // Carrier frequency
        double transmitPower @unit(W) = default(10mW); // Isotropic source power
        double sourceX @unit(m); // Source position in the scene
        double sourceY @unit(m);
        double sourceZ @unit(m);
        double firstX @unit(m); // First receiver position
        double firstY @unit(m);
        double receiverZ @unit(m); // Common receiver height
        int columns; // Number of samples along x
        int rows; // Number of samples along y
        double spacing @unit(m); // Distance between adjacent receivers
        double startTime @unit(s) = default(0s); // First measurement time
        double interval @unit(s); // Time between measurements
        @class(SumoCoverageProbe);
        @signal[receivedPower](type=double; unit=W);
        @statistic[receivedPower](unit=W; record=vector; interpolationmode=none);
}
