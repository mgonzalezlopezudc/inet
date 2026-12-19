//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.base;

// Observes a pair of packet signals under visualizationSubjectModule.
// Matches copies of a submitted packet by message tree ID. Use a separate
// instance per service. The start signal must identify a single origin for
// each tree. A newly constructed packet at a gateway starts a different tree.
simple PacketExchangeVisualizerBase extends VisualizerBase
{
    parameters:
        bool displayExchanges = default(false);
        string startSignal = default("packetSent"); // Emitted with an inet::Packet at the sender
        string endSignal = default("packetReceived"); // Empty for a sender pulse only
        string moduleFilter = default("**"); // Full path pattern for both emitting modules
        string senderFilter = default("*"); // Sending network node name
        string receiverFilter = default("*"); // Receiving network node name
        object packetFilter = default("*"); // Applied at the start of the exchange
        int maxSubmissions = default(512); // Bounded history for matching copies, independent of fading
        int maxExchanges = default(8); // Recent distinct directed pairs
        double fadeOutTime @unit(s) = default(450ms); // Persistence in simulation time
        @class(-);
}
