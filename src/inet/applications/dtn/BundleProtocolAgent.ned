//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.dtn;

import inet.common.SimpleModule;

// Local application admission, bounded retention and delivery for the research BPv7 subset.
simple BundleProtocolAgent extends SimpleModule
{
    parameters:
        string sourceEid;
        int epochOffsetMs;
        string producerIds = default(""); // Configures the producer ID for each producerIn gate index.
        string localServiceEids = default(""); // Configures each registrationIn gate index.
        string udpClaModule = default(""); // Optional local UDP convergence-layer module.
        int maxRecords = default(128);
        int maxTombstones = default(128);
        int maxStoredBytes @unit(B) = default(1MiB);
        @class(BundleProtocolAgent);
        @lifecycleSupport;
    gates:
        input producerIn[];
        output producerOut[];
        input registrationIn[];
        output consumerOut[];
        input bundleIn @loose; // Complete serialized bundle, after convergence layer validation.
}
