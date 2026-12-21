//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLEUDPCLA_H
#define __INET_BUNDLEUDPCLA_H

#include <memory>
#include <optional>
#include <set>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/dtn/BundleContactRouting.h"
#include "inet/applications/dtn/BundleStore.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::dtn {

class BundleProtocolAgent;

/**
 * @ingroup maritime_dtn
 *
 * Records the selected contact and predicted timing of a scheduled UDP submission.
 */
class INET_API BundleScheduledSubmission : public cObject
{
  public:
    std::string contactId;
    simtime_t start;
    simtime_t finish;
    simtime_t arrival;

    BundleScheduledSubmission(const BundleContactRouting::Route& route) :
        contactId(route.firstContactId), start(route.start), finish(route.finish), arrival(route.arrival) {}
};

/**
 * @ingroup maritime_dtn
 *
 * Sends one serialized bundle per UDP datagram during configured contacts. A local UDP submission
 * provides no confirmation of remote bundle delivery.
 */
class INET_API BundleUdpCla : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    struct Peer
    {
        L3Address address;
        int port;
        size_t pathMtu;
        std::string node;
    };

    struct Contact
    {
        size_t peerIndex;
        simtime_t open;
        simtime_t close;
    };

    struct Candidate
    {
        BundleIdentity identity;
        simtime_t admissionTime;
        size_t contactIndex;
        simtime_t readyTime;
        bool direct = false;
        std::optional<BundleStatusReason> routingFailure = std::nullopt;
    };

    struct ScheduledCandidate
    {
        BundleIdentity identity;
        simtime_t admissionTime;
        size_t peerIndex;
        size_t wireBytes;
        BundleContactRouting::Route route;
    };

    using Marker = std::pair<BundleIdentity, size_t>;

    struct Offer
    {
        uint64_t sequence;
        uint16_t credits;
        simtime_t expires;
        size_t attempts = 0;
        bool acknowledged = false;
    };

    struct Admission
    {
        simtime_t expires;
        std::vector<uint8_t> envelope;
    };

    BundleProtocolAgent *agent = nullptr;
    std::unique_ptr<UdpSocket> socket;
    cMessage *contactTimer = nullptr;
    std::vector<Peer> peers;
    std::vector<Contact> contacts;
    std::map<std::string, size_t> routes;
    std::optional<size_t> waypointNextPeer;
    std::set<Marker> submissions;
    std::set<Marker> refusals;
    std::map<Marker, Offer> offers; // The index is a peer, independent of contact windows.
    std::map<std::pair<size_t, uint64_t>, Admission> admissions;
    uint64_t nextOfferSequence = 1;
    size_t sprayCapacity = 0;
    size_t sprayAttempts = 0;
    bool spray = false;
    bool started = false;
    size_t debited = 0;
    size_t granted = 0;
    size_t offerReplays = 0;
    size_t offerAcknowledgments = 0;
    size_t refusedOffers = 0;
    std::optional<simtime_t> nextAllowed = SIMTIME_ZERO;
    bool scheduledRouting = false;
    bool scheduledPlanLoaded = false;
    std::string scheduledLocalNode;
    std::string savedPlanFile;
    std::string savedPeerConfiguration;
    std::string savedNodeConfiguration;
    std::vector<BundleContactRouting::Contact> scheduledPlan;
    std::map<std::string, simtime_t> scheduledCursors;
    simtime_t pacing;
    size_t maxBundleBytes = 0;
    bool blindReplication = false;
    bool deleteOnNoKnownRoute = false;
    bool deleteOnNoTimelyContact = false;
    int localPort = 0;
    size_t submitted = 0;
    size_t refusedSize = 0;
    size_t refusedAge = 0;
    size_t refusedTuple = 0;
    size_t refusedIngressSize = 0;
    size_t socketErrors = 0;
    size_t received = 0;
    size_t submittedBytes = 0;

    void loadConfiguration();
    void clearContactState();
    bool hasTimelyContact(size_t peerIndex, simtime_t expiry) const;
    std::optional<Candidate> findCandidate();
    std::optional<ScheduledCandidate> findScheduledCandidate();
    void serviceScheduledContact();
    void scheduleContact();
    void serviceContact();
    void submitCreditOffer(const Candidate& candidate, const Ptr<const BytesChunk>& data);
    void receiveCreditDatagram(size_t peer, const std::vector<uint8_t>& wire);
    void sendDatagram(Packet *packet, const Peer& peer, bool submittedBundle = false);

  protected:
    void initialize(int stage) override;
    void handleMessageWhenUp(cMessage *msg) override;
    void handleMessageWhenDown(cMessage *msg) override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    void socketClosed(UdpSocket *socket) override {}
    void finish() override;

  public:
    /** The agent validates the full configured credit count before narrowing it to 16 bits. */
    intval_t getConfiguredSprayCopies() const;
    /** Available during agent initialization, before the adapter starts. */
    bool isBlindReplicationConfigured() const;
    bool isScheduledRoutingConfigured() const;
    /** Predict a paced batch over a single static contact, assuming no competing traffic. */
    std::vector<simtime_t> forecastArrivals(const std::string& destination, const std::vector<simtime_t>& ready,
                                           simtime_t delay, simtime_t expiry) const;
    void forwardingRecordsChanged();
    ~BundleUdpCla() override;
};

} // namespace inet::dtn

#endif
