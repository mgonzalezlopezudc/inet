// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.osg.scene;

import inet.visualizer.base.MaritimeVisualizerBase;

//
// A trackball scene with animated water and an illustrative seabed.
// The eye offset is relative to the survey center or the followed contact.
// With startWithOverview, the initial view uses the volume dimensions
// and approaches the configured offset only when following a contact.
// Use one scene owner per OSG canvas.
//
simple MaritimeOsgVisualizer extends MaritimeVisualizerBase
{
    parameters:
        @class(MaritimeOsgVisualizer);
        double eyeX @unit(m) = default(30m);
        double eyeY @unit(m) = default(-340m);
        double eyeZ @unit(m) = default(-18m);
        bool startWithOverview = default(false); // Frame the survey volume and show contacts through the water surface
        double approachTime @unit(s) = default(5s); // Time to move from the overview to a followed contact
        string followMobility = default(""); // Path relative to this visualizer, empty for fixed world
        string radioMediumModule = default(""); // Optional source of transmission wavefronts
        double modelScale = default(1); // Scales contact artwork only
        bool displayLabels = default(true);
        bool displayReceptions = default(true); // Highlight active and completed receptions when radioMediumModule is set
        bool displayTicker = default(true); // Show recent acoustic packet events in the lower left when radioMediumModule is set
        double receptionPersistence @unit(s) = default(1.5s); // How long a completed reception highlight remains visible
}
