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
        string radioMediumModule = default(""); // Optional source of acoustic transmission wavefronts
        string opticalMediumModule = default(""); // Optional source of directional underwater optical beam cones
        double opticalBeamHalfAngle @unit(deg) = default(20deg); // Half-angle of rendered optical beam cones
        double opticalBeamLength @unit(m) = default(25m); // Visual reach of rendered optical beam cones
        double opticalBeamPersistence @unit(s) = default(1.2s); // How long an optical beam cone remains visible after transmission
        bool displayDtnTransfers = default(false); // Render 3D custody beacons and transfer arcs for DTN bundles
        double dtnTransferPersistence @unit(s) = default(3.0s); // How long a DTN custody transfer arc remains visible
        bool displayRanging = default(false); // Render 3D live estimated-position markers and error vectors for ranging fixes
        double rangingPersistence @unit(s) = default(3.0s); // How long a live ranging fix marker remains visible after update
        double modelScale = default(1); // Scales contact artwork only
        bool displayLabels = default(true);
        bool displayReceptions = default(true); // Highlight active and completed receptions when radioMediumModule is set
        bool displayLegend = default(true); // Show a color-coded overlay legend in the lower left when overlays are active
        bool displayTicker = default(true); // Show recent acoustic packet events in the lower left when radioMediumModule is set
        double receptionPersistence @unit(s) = default(1.5s); // How long a completed reception highlight remains visible
        @display("i=maritime/osg_visualizer");
}
