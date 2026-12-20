// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.runtime;

import inet.common.SimpleModule;

// Forwards a same-node estimated 3D position to a live VBF or HH-VBF relay.
simple RuntimePositionAdapter extends SimpleModule
{
    parameters:
        string estimatorModule; // Same-node runtime position estimator
        string forwarderModule; // Same-node live VBF or HH-VBF relay
        @class(RuntimePositionAdapter);
        @lifecycleSupport;
        @display("i=maritime/depth_gauge");
}
