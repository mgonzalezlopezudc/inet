// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.applications.ranging;

import inet.common.SimpleModule;

// Chooses a local interface from source sends and sink admissions in each epoch.
// The two endpoints supply ideal feedback through application signals.
simple AdaptiveAcousticAccess extends SimpleModule
{
    parameters:
        string sourceModule;
        string sinkModule;
        double epoch @unit(s) = default(10s);
        double minimumDelivery = default(0.9);
        int holdDownEpochs = default(0); // Keep the secondary for this many successful observation epochs before probing primary.
        @class(AdaptiveAcousticAccess);
        @display("i=maritime/adaptive_access");
}
