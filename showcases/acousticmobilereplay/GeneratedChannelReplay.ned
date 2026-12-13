// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmobilereplay;

network GeneratedChannelReplay extends MobileChannelReplay
{
    parameters:
        @statistic[offeredSequence](source="appPkSeqNo(surveyor.app[0].packetSent)"; record=vector; interpolationmode=none);
}
