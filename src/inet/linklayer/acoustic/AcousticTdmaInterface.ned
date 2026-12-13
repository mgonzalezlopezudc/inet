// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

// Uses AcousticTdmaMac with a static slot assignment. Peers share the cycle size and
// epoch. Assign distinct slot indices to avoid scheduled overlap.
//
module AcousticTdmaInterface extends AcousticInterface
{
    parameters:
        mac.typename = default("AcousticTdmaMac");
        mac.mtu = default(77B);
}
