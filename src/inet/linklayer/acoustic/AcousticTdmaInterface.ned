// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

module AcousticTdmaInterface extends AcousticInterface
{
    parameters:
        mac.typename = default("AcousticTdmaMac");
        mac.mtu = default(77B);
}
