// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.runtime;

import inet.common.SimpleModule;

// Forwards a same-node estimated depth to a live DBR relay.
simple RuntimeDepthAdapter extends SimpleModule
{
    parameters:
        string estimatorModule; // Same-node runtime position estimator
        string forwarderModule; // Same-node live DBR relay
        double surfaceZ @unit(m) = default(0m); // Height of the water surface in the estimator frame
        @class(RuntimeDepthAdapter);
        @lifecycleSupport;
        @display("i=maritime/depth_gauge");
}
