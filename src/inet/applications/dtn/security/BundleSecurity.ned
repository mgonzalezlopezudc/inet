// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.dtn.security;

import inet.common.SimpleModule;

// Single configured pair. Use dedicated, non-reused simulation keys.
simple BundleSecurity extends SimpleModule
{
    parameters:
        string localNode; // Bundle node identifier of the local endpoint.
        string peerNode; // Bundle node identifier of the configured peer.
        string mode @enum("integrity","confidentiality","primaryAndPayloadIntegrity"); // Select the protection applied to the modeled bundle blocks.
        string keyHex; // 48 bytes for HMAC-SHA-384 or 16 bytes for AES-128-GCM.
        int noncePrefix = default(0); // Distinct nonzero 32-bit prefix per sender sharing an AES key.
        @class(BundleSecurity);
        @display("i=maritime/dtn_security");
}
