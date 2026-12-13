// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmobilereplay;

// Records offered packet sequence numbers alongside mobile replay results so missing
// deliveries can be identified.
//
network GeneratedChannelReplay extends MobileChannelReplay
{
    parameters:
        @statistic[offeredSequence](source="appPkSeqNo(surveyor.app[0].packetSent)"; record=vector; interpolationmode=none); // Packet sequence at source submission for matching against received traffic.
}
