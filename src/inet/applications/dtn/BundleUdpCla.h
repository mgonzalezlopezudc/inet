//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLEUDPCLA_H
#define __INET_BUNDLEUDPCLA_H

#include <memory>
#include <set>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/dtn/BundleStore.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::dtn {

class BundleProtocolAgent;

class INET_API BundleUdpCla : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    struct Peer
    {
        L3Address address;
        int port;
        size_t pathMtu;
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
    };

    using Marker = std::pair<BundleIdentity, size_t>;

    BundleProtocolAgent *agent = nullptr;
    std::unique_ptr<UdpSocket> socket;
    cMessage *contactTimer = nullptr;
    std::vector<Peer> peers;
    std::vector<Contact> contacts;
    std::map<std::string, size_t> routes;
    std::set<Marker> submissions;
    std::set<Marker> refusals;
    std::optional<simtime_t> nextAllowed = SIMTIME_ZERO;
    simtime_t pacing;
    size_t maxBundleBytes = 0;
    bool blindReplication = false;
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
    std::optional<Candidate> findCandidate();
    void scheduleContact();
    void serviceContact();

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
    void forwardingRecordsChanged();
    ~BundleUdpCla() override;
};

} // namespace inet::dtn

#endif
