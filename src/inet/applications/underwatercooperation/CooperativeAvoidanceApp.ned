// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Exchange timestamped pose and velocity over UDP. The designated yielding
// vehicle may hold and resume based on predicted separation from its peer.
simple CooperativeAvoidanceApp extends UdpBasicApp
{
    parameters:
        object targetPosition;
        bool yielding = default(false);
        double clearance @unit(m);
        double predictionHorizon @unit(s);
        double maxReportAge @unit(s);
        double minimumHold @unit(s);
        messageLength = 56B;
        @class(CooperativeAvoidanceApp);
        @signal[holding](type=bool);
        @statistic[holding](source=holding; record=vector);
        @signal[predictedSeparation](type=double);
        @statistic[predictedSeparation](source=predictedSeparation; unit=m; record=vector);
        @display("i=maritime/collision_avoidance");
}
