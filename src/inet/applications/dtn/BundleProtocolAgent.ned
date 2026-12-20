//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.dtn;

import inet.common.SimpleModule;

// Accepts local bundle requests and delivers the modeled BPv7 subset to registered
// services. Admission is a local storage decision. A bundle can expire before a contact
// opens. Retired identities still consume duplicate history capacity after their bytes
// are released.
//
simple BundleProtocolAgent extends SimpleModule
{
    parameters:
        string sourceEid; // Local bundle source endpoint identifier.
        int epochOffsetMs; // DTN time in milliseconds at simulation time zero.
        string producerIds = default(""); // Configures the producer ID for each producerIn gate index.
        string localServiceEids = default(""); // Configures each registrationIn gate index.
        string udpClaModule = default(""); // Optional local UDP convergence-layer module.
        int maxRecords = default(128); // Maximum number of live bundles retained at once.
        int maxTombstones = default(128); // Maximum retained identities, including both live and retired records.
        int maxStoredBytes @unit(B) = default(1MiB); // Storage budget for serialized bundles.
        bool persistentStore = default(false); // Model nonvolatile bundle and duplicate state across stop/crash of this module within one simulation. Services must register again.
        string exportQueueFile = default(""); // Save unsent locally originated whole bundles on the first stop or crash.
        string importQueueFile = default(""); // Load an exported queue into an empty agent on its first restart.
        int maxReassemblyBytes @unit(B) = default(0B); // ADU-byte budget for CRC-32C fragments addressed to local services.
        int maxReassemblies = default(32); // Includes completed identities retained through expiry.
        int maxReassemblyReportSubjects = default(128); // Pending fragment expiry report subjects across local reassemblies.
        int maxHopLimitReportSubjects = default(128); // Identities reserved to suppress repeated hop-limit deletion reports.
        int fragmentPayloadBytes @unit(B) = default(0B); // Maximum payload of each locally originated fragment.
        bool forwardFragments = default(false); // Forward accepted nonlocal CRC-32C fragments as separate bundles.
        bool forwardHopCount = default(false); // Advance CRC-32C Hop Count on static forwarding of whole bundles.
        bool attachPreviousNode = default(false); // Attach this relay's node ID when statically forwarding received whole data bundles.
        int refragmentPayloadBytes @unit(B) = default(0B); // Refragment larger nonlocal fragment payloads on admission.
        bool enableDeliveryReports = default(false); // Generate and receive whole-bundle delivery status reports.
        bool retireDeliveredBundles = default(false); // Request delivery reports for local bundles and retire matching stored copies. Requests requiring source fragmentation are refused as unsupported.
        @signal[deliveredBundle](type=inet::Packet); // Borrowed payload emitted after retirement and forwarding-state updates.
        bool enableReceptionReports = default(false); // Report committed whole-bundle ingress.
        bool enableForwardingReports = default(false); // Report the first confirmed TCPCL transfer.
        bool enableDeletionReports = default(false); // Enable deletion reports for supported reasons.
        int maxDataBundleResidence @unit(ms) = default(0ms); // Optional exclusive residence cap for unprotected whole data bundles. Zero disables it.
        bool deleteOnNoKnownRoute = default(false); // Delete whole data bundles with no route in the owning static UDP layer.
        bool deleteOnNoTimelyContact = default(false); // Delete whole data bundles when the configured next hop has no submission window before expiry.
        int deliveryReportLifetimeMs = default(60000); // Lifetime in milliseconds assigned to generated delivery reports.
        string securityModule = default(""); // Optional configured end-to-end whole-bundle protection.
        bool bpsecWaypoint = default(false); // Dedicated keyless UDP relay for primary-and-payload BIB with Hop Count.
        string bpsecWaypointSource = default(""); // Expected source node ID for the keyless waypoint.
        string bpsecWaypointDestination = default(""); // Expected remote service endpoint for the keyless waypoint.
        int bpsecWaypointMaxResidence @unit(ms) = default(2000ms); // Exclusive residence limit in whole DTN milliseconds.
        bool acceptBpsecWaypointHopCount = default(false); // Accept the bounded protected Hop Count profile from the owning UDP CLA.
        @class(BundleProtocolAgent);
        @display("i=maritime/dtn_agent");
        @lifecycleSupport;
    gates:
        input producerIn[]; // Bundle requests from local applications.
        output producerOut[]; // Admission results returned to the corresponding producer.
        input registrationIn[]; // Local endpoint registrations from consumers.
        output consumerOut[]; // Deliver accepted payloads to registered consumers.
        input bundleIn @loose; // Complete serialized bundle, after convergence layer validation.
        output deliveryReportOut @loose; // Validated administrative reports for the local node.
        output receptionReportOut @loose; // Reception status reports for locally originated bundles.
        output dispositionReportOut @loose; // Forwarding and deletion status reports.
}
