//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Static laboratory two-way timing with directly connected whole-frame radios.
simple SyntheticRangingEndpoint extends SimpleModule
{
    parameters:
        bool initiator = default(false);
        string clockModule = default("^.clock");
        int requesterId = default(1);
        int responderId = default(2);
        string frameId = default("tank");
        string referenceId = default("reference");
        double initiatorClockRate = default(1);
        double responderClockRate = default(1);
        double soundSpeed @unit(mps) = default(1500mps);
        double responseTimeout @unit(s) = default(0.7s);
        double turnaround @unit(s) = default(0.06s);
        string acquisitionMode = default("external"); // external trigger or sequential anchor list
        string anchorList = default(""); // LF-separated responderId,referenceId,clockRate
        double acquisitionStartTime @unit(s) = default(0s);
        double interAnchorInterval @unit(s) = default(10ms);
        string estimatorModule = default(""); // optional same-node estimator
        @class(SyntheticRangingEndpoint);
        @lifecycleSupport;
        @display("i=block/timer");
        @signal[observationGroup](type=inet::SyntheticRangeObservationGroup);
    gates:
        input requestIn @loose;
        input radioIn;
        output radioOut;
}
