//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;

namespace inet::dtn;

enum BundleRequestOutcome
{
    BUNDLE_ACCEPTED = 0;
    BUNDLE_INVALID = 1;
    BUNDLE_UNSUPPORTED = 2;
    BUNDLE_FULL = 3;
    BUNDLE_DOWN = 4;
}

message BundleRequest
{
    string producerId;
    string destination;
    uint64_t requestId;
    uint64_t lifetimeMs;
    bool requestDeliveryReport = false;
    bool requestReceptionReport = false;
    bool requestForwardingReport = false;
    bool requestDeletionReport = false;
    bool reportStatusTime = false;
    uint8_t adu[];
}

message BundleRequestResult
{
    uint64_t requestId;
    BundleRequestOutcome outcome;
    string source;
    uint64_t creationMs;
    uint64_t sequence;
}

message BundleRegistration
{
    string endpoint;
    bool active;
}

message BundleRegistrationResult
{
    string endpoint;
    bool accepted;
}

message BundleDelivery
{
    string source;
    string destination;
    uint64_t creationMs;
    uint64_t sequence;
    uint8_t adu[];
}

message BundleDeliveryReportIndication
{
    string reporter;
    string subjectSource;
    uint64_t subjectCreationMs;
    uint64_t subjectSequence;
    bool hasDeliveryTime;
    uint64_t deliveryTimeMs;
}

message BundleReceptionReportIndication
{
    string reporter;
    string subjectSource;
    uint64_t subjectCreationMs;
    uint64_t subjectSequence;
    bool subjectIsFragment = false;
    uint64_t subjectFragmentOffset = 0;
    uint64_t subjectFragmentLength = 0;
    bool hasReceptionTime;
    uint64_t receptionTimeMs;
}

message BundleDispositionReportIndication
{
    string reporter;
    string subjectSource;
    uint64_t subjectCreationMs;
    uint64_t subjectSequence;
    bool subjectIsFragment = false;
    uint64_t subjectFragmentOffset = 0;
    uint64_t subjectFragmentLength = 0;
    bool lifetimeExpired;
    uint8_t reasonCode = 0; // BPv7 status reason. Zero denotes forwarding in this profile.
    bool hasStatusTime;
    uint64_t statusTimeMs;
}
