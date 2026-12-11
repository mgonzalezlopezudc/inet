// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

module AcousticSlottedAlohaInterface extends AcousticInterface
{
    parameters:
        mac.typename = default("AcousticSlottedAlohaMac");
        mac.mtu = default(77B);
}
