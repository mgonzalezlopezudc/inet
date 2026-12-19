//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.common;

import inet.visualizer.contract.IPacketExchangeVisualizer;

// Canvas-only exchange display, usable when the canvas feature is optional.
module PacketExchangeVisualizer like IPacketExchangeVisualizer
{
    parameters:
        string visualizationTargetModule = default("^");
        string visualizationSubjectModule = default("^");
        @display("i=block/app");
    submodules:
        canvasVisualizer: <default(firstAvailableOrEmpty("PacketExchangeCanvasVisualizer"))> like IPacketExchangeVisualizer if typename != "" {
            visualizationTargetModule = default(absPath(parent.visualizationTargetModule));
            visualizationSubjectModule = default(absPath(parent.visualizationSubjectModule));
        }
}
