// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

// Uses AcousticSlottedAlohaMac with the acoustic radio and queue. Configure a common
// slot epoch and duration on all peers and leave room for the packet and guard interval.
//
module AcousticSlottedAlohaInterface extends AcousticInterface
{
    parameters:
        mac.typename = default("AcousticSlottedAlohaMac");
        mac.mtu = default(77B);
}
