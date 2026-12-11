//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.dtn;

import inet.common.SimpleModule;

// Generates or consumes one opaque synthetic record in the wired bundle example.
simple BundleExampleEndpoint extends SimpleModule
{
    parameters:
        string role @enum("produce","consume","idle");
        string destination = "dtn://sink/app";
        string expectedSource = "dtn://sensor/";
        int lifetimeMs = default(40000);
        double startTime @unit(s) = default(1s);
        @class(BundleExampleEndpoint);
    gates:
        output requestOut;
        input resultIn;
        output registrationOut;
        input consumerIn;
}
