// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <memory>
#include <set>
#include <stdexcept>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/Tcpclv4StreamFramer.h"
#include "inet/applications/dtn/tcpcl/BundleTcpTls.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/tcp/TcpSocket.h"

namespace inet::dtn {

namespace {

constexpr uint8_t SEGMENT = 1, ACK = 2, REFUSE = 3, KEEPALIVE = 4, TERM = 5, REJECT = 6, INIT = 7;
constexpr uint8_t END = 1, START = 2, REPLY = 1;
constexpr uint8_t COMPLETED = 1, NO_RESOURCES = 2, NOT_ACCEPTABLE = 4, EXTENSION_FAILURE = 5;
constexpr uint8_t CONTACT_FAILURE = 4;
constexpr uint8_t IDLE_TIMEOUT = 1;
constexpr uint8_t CAN_TLS = 1;
constexpr size_t EXTENSION_LIMIT = 1024;
constexpr uint16_t TRANSFER_LENGTH = 1;
constexpr size_t MAX_SESSION_TRANSFERS = 64;
const std::vector<uint8_t> CONTACT{0x64, 0x74, 0x6e, 0x21, 4, 0};

uint64_t getUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t length)
{
    uint64_t value = 0;
    for (size_t i = 0; i < length; ++i)
        value = (value << 8) | bytes[offset + i];
    return value;
}

void appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, size_t length)
{
    while (length)
        bytes.push_back(static_cast<uint8_t>(value >> (8 * --length)));
}

} // namespace

/**
 * @ingroup maritime_dtn
 *
 * Transfers bundles over a simulated TCP session. Stream framing separates protocol messages even
 * when TCP splits or combines writes.
 */
class BundleTcpCla : public ApplicationBase, public TcpSocket::ICallback
{
  private:
    enum class Phase { CLOSED, CONTACT, TLS, SESSION, ESTABLISHED, ENDING, CLOSING };
    Phase phase = Phase::CLOSED;
    BundleProtocolAgent *agent = nullptr;
    std::unique_ptr<TcpSocket> socket;
    std::optional<Tcpclv4StreamFramer> framer;
    std::unique_ptr<BundleTcpTls> tls;
    cMessage *openTimer = nullptr;
    cMessage *timeoutTimer = nullptr;
    cMessage *keepaliveTimer = nullptr;
    cMessage *idleTimer = nullptr;
    cMessage *transferExpiryTimer = nullptr;
    std::string nodeId, peerNodeId;
    bool active = false;
    bool allowBundleFragments = false;
    int port = 0, readSize = 0;
    size_t segmentMru = 0, transferMru = 0, peerSegmentMru = 0, peerTransferMru = 0;
    size_t maxOutboundTransfers = 0;
    simtime_t connectDelay, sessionTimeout;
    uint16_t keepaliveInterval = 0, negotiatedKeepalive = 0;
    std::vector<uint8_t> pending;
    Ptr<const BytesChunk> outgoing;
    std::optional<BundleIdentity> outgoingIdentity;
    std::optional<simtime_t> outgoingExpiry;
    std::set<BundleIdentity> attempted;
    uint64_t sessionInstance = 0;
    uint64_t activeSessionInstance = 0;
    uint64_t outgoingSession = 0;
    uint64_t outboundId = 0;
    size_t written = 0;
    uint8_t lastFlags = 0;
    bool sessionInterrupted = false;
    std::vector<uint8_t> incoming;
    std::optional<uint64_t> incomingId, declaredLength;
    std::set<uint64_t> incomingIds;
    bool discardTransfer = false;
    size_t started = 0, terminated = 0, received = 0, acknowledged = 0, rejected = 0, failed = 0, interrupted = 0;
    size_t sentSegments = 0, receivedSegments = 0;
    size_t sentKeepalives = 0, receivedKeepalives = 0, idleTimeouts = 0;
    size_t tlsHandshakes = 0;

    void initialize(int stage) override;
    void handleMessageWhenUp(cMessage *msg) override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override { reset(); }
    void handleCrashOperation(LifecycleOperation *operation) override { reset(); }
    void finish() override;

    void sendBytes(const std::vector<uint8_t>& bytes);
    void sendTransport(const std::vector<uint8_t>& bytes);
    void sendContact();
    void receiveTls(std::vector<uint8_t> ciphertext);
    void sendSessionInit();
    void receiveContact(const std::vector<uint8_t>& bytes);
    void receiveSessionInit(const std::vector<uint8_t>& bytes);
    void receiveMessage(const std::vector<uint8_t>& bytes);
    void startSend();
    void completeSend();
    void interruptTransfer();
    void sendSegment();
    void receiveSegment(const std::vector<uint8_t>& bytes);
    uint8_t parseExtensions(const std::vector<uint8_t>& bytes, size_t begin, size_t end, bool transfer);
    void refuse(uint64_t id, uint8_t reason);
    void terminate(uint8_t reason);
    void closeSession(bool success);
    void fail();
    void reset();
    void clearTransfer();

    void socketAvailable(TcpSocket *listener, TcpAvailableInfo *info) override { if (listener == socket.get()) listener->accept(info->getNewSocketId()); }
    void socketEstablished(TcpSocket *connected) override;
    void socketDataArrived(TcpSocket *connected, Packet *packet, bool urgent) override;
    void socketPeerClosed(TcpSocket *connected) override { if (connected == socket.get() && phase != Phase::CLOSING && phase != Phase::CLOSED) fail(); }
    void socketClosed(TcpSocket *connected) override { if (connected == socket.get() && phase != Phase::CLOSING && phase != Phase::CLOSED) fail(); }
    void socketFailure(TcpSocket *connected, int) override { if (connected == socket.get() && phase != Phase::CLOSED) fail(); }
    void socketStatusArrived(TcpSocket *, TcpStatusInfo *) override {}
    void socketDeleted(TcpSocket *) override {}

  public:
    ~BundleTcpCla() override;
};

Define_Module(BundleTcpCla);

BundleTcpCla::~BundleTcpCla()
{
    cancelAndDelete(openTimer);
    cancelAndDelete(timeoutTimer);
    cancelAndDelete(keepaliveTimer);
    cancelAndDelete(idleTimer);
    cancelAndDelete(transferExpiryTimer);
}

void BundleTcpCla::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage != INITSTAGE_LOCAL)
        return;
    agent = check_and_cast<BundleProtocolAgent *>(getModuleByPath(par("agentModule").stringValue()));
    if (*agent->par("exportQueueFile").stringValue() || *agent->par("importQueueFile").stringValue())
        throw cRuntimeError("TCP session state cannot be transferred with a bundle queue");
    const char *udpPath = agent->par("udpClaModule").stringValue();
    if (*udpPath) {
        auto udp = agent->getModuleByPath(udpPath);
        if (udp && udp->par("scheduledRouting").boolValue())
            throw cRuntimeError("Scheduled UDP routing cannot be combined with TCPCL");
    }
    if (agent->par("bpsecWaypoint").boolValue() || agent->par("acceptBpsecWaypointHopCount").boolValue())
        throw cRuntimeError("The BPSec waypoint profile requires a UDP convergence layer");
    if (agent->par("deleteOnNoKnownRoute").boolValue() || agent->par("deleteOnNoTimelyContact").boolValue())
        throw cRuntimeError("Static UDP routing deletion cannot be combined with TCPCL");
    const auto own = BundleEncoding::normalizeEndpoint(agent->par("sourceEid").stringValue(), true);
    const auto peer = BundleEncoding::normalizeEndpoint(par("peerNodeId").stringValue(), true);
    const auto localLimit = par("transferMru").intValue();
    const auto segmentLimit = par("segmentMru").intValue();
    const auto readLimit = par("readSize").intValue();
    const auto configuredPort = par("port").intValue();
    const auto configuredKeepalive = par("keepaliveInterval").intValue();
    const auto outboundLimit = par("maxOutboundTransfers").intValue();
    active = par("active");
    allowBundleFragments = par("allowBundleFragments");
    connectDelay = par("connectDelay");
    sessionTimeout = par("sessionTimeout");
    if (!own || !peer || own == peer || configuredPort < 1 || configuredPort > 65535 ||
        configuredKeepalive < 0 || configuredKeepalive > UINT16_MAX ||
        outboundLimit < 1 || outboundLimit > static_cast<int64_t>(MAX_SESSION_TRANSFERS) ||
        localLimit < 1 || localLimit > BundleEncoding::MAX_BUNDLE_BYTES ||
        segmentLimit < 1 || segmentLimit > localLimit || readLimit < 1 || readLimit > BundleEncoding::MAX_BUNDLE_BYTES ||
        connectDelay < SIMTIME_ZERO || sessionTimeout <= SIMTIME_ZERO || (active && !*par("peerAddress").stringValue()))
        throw cRuntimeError("Invalid bundle TCP convergence configuration");
    nodeId = *own;
    peerNodeId = *peer;
    port = configuredPort;
    segmentMru = segmentLimit;
    transferMru = localLimit;
    readSize = readLimit;
    keepaliveInterval = configuredKeepalive;
    maxOutboundTransfers = outboundLimit;
    framer.emplace(segmentMru, EXTENSION_LIMIT);
    openTimer = new cMessage("TCPCL connect");
    timeoutTimer = new cMessage("TCPCL timeout");
    timeoutTimer->setSchedulingPriority(1);
    keepaliveTimer = new cMessage("TCPCL keepalive");
    keepaliveTimer->setSchedulingPriority(1);
    idleTimer = new cMessage("TCPCL idle timeout");
    idleTimer->setSchedulingPriority(1);
    transferExpiryTimer = new cMessage("TCPCL transfer expiry");
    transferExpiryTimer->setSchedulingPriority(1);
}

void BundleTcpCla::handleStartOperation(LifecycleOperation *)
{
    if (agent->usesCreditTransfers())
        throw cRuntimeError("A TCPCL session cannot bypass the agent's copy-credit ledger");
    if (par("requireTls").boolValue()) {
#ifdef INET_WITH_BUNDLETCPCLTLS
        tls = createBundleTcpTls(active, peerNodeId, par("tlsCaFile").stringValue(),
                                 par("tlsCertificateFile").stringValue(), par("tlsKeyFile").stringValue());
#else
        throw cRuntimeError("TCPCL TLS requires the BundleTcpclTls feature");
#endif
    }
    socket = std::make_unique<TcpSocket>();
    socket->setOutputGate(gate("socketOut"));
    socket->setCallback(this);
    socket->setAutoRead(false);
    if (active)
        scheduleAfter(connectDelay, openTimer);
    else {
        socket->bind(port);
        socket->listenOnce();
    }
}

void BundleTcpCla::handleMessageWhenUp(cMessage *msg)
{
    if (msg == openTimer) {
        phase = Phase::CONTACT;
        scheduleAfter(sessionTimeout, timeoutTimer);
        socket->connect(L3AddressResolver().resolve(par("peerAddress").stringValue()), port);
    }
    else if (msg == timeoutTimer)
        fail();
    else if (msg == keepaliveTimer) {
        ++sentKeepalives;
        sendBytes({KEEPALIVE});
    }
    else if (msg == idleTimer) {
        ++idleTimeouts;
        terminate(IDLE_TIMEOUT);
    }
    else if (msg == transferExpiryTimer) {
        if (phase == Phase::ESTABLISHED && outgoing && !(lastFlags & END))
            interruptTransfer();
    }
    else if (socket && socket->belongsToSocket(msg))
        socket->processMessage(msg);
    else
        delete msg;
}

void BundleTcpCla::socketEstablished(TcpSocket *connected)
{
    if (connected != socket.get())
        return;
    activeSessionInstance = ++sessionInstance;
    phase = Phase::CONTACT;
    if (active)
        sendContact();
    else
        scheduleAfter(sessionTimeout, timeoutTimer);
    connected->read(readSize);
}

void BundleTcpCla::sendBytes(const std::vector<uint8_t>& bytes)
{
    if (tls && tls->isEstablished()) {
        if (!tls->write(bytes)) {
            fail();
            return;
        }
        sendTransport(tls->takeOutput());
    }
    else
        sendTransport(bytes);
    if (phase == Phase::ESTABLISHED && negotiatedKeepalive)
        rescheduleAfter(SimTime(negotiatedKeepalive, SIMTIME_S), keepaliveTimer);
}

void BundleTcpCla::sendTransport(const std::vector<uint8_t>& bytes)
{
    if (!bytes.empty())
        socket->send(new Packet("TCPCLv4", makeShared<BytesChunk>(bytes)));
}

void BundleTcpCla::sendContact()
{
    auto contact = CONTACT;
    if (tls)
        contact[5] |= CAN_TLS;
    sendTransport(contact);
}

void BundleTcpCla::sendSessionInit()
{
    std::vector<uint8_t> bytes{INIT};
    appendUnsigned(bytes, keepaliveInterval, 2);
    appendUnsigned(bytes, segmentMru, 8);
    appendUnsigned(bytes, transferMru, 8);
    appendUnsigned(bytes, nodeId.size(), 2);
    bytes.insert(bytes.end(), nodeId.begin(), nodeId.end());
    appendUnsigned(bytes, 0, 4);
    sendBytes(bytes);
}

void BundleTcpCla::receiveContact(const std::vector<uint8_t>& bytes)
{
    if (!active)
        sendContact();
    if (bytes[4] != CONTACT[4]) {
        if (active)
            fail();
        else
            terminate(2); // Version mismatch.
        return;
    }
    if (tls) {
        if (!(bytes[5] & CAN_TLS)) {
            terminate(CONTACT_FAILURE);
            return;
        }
        phase = Phase::TLS;
        std::vector<uint8_t> ciphertext;
        ciphertext.swap(pending);
        receiveTls(std::move(ciphertext));
        return;
    }
    phase = Phase::SESSION;
    if (active)
        sendSessionInit();
}

void BundleTcpCla::receiveTls(std::vector<uint8_t> ciphertext)
{
    if (!tls->receive(ciphertext, pending)) {
        sendTransport(tls->takeOutput());
        closeSession(false);
        return;
    }
    sendTransport(tls->takeOutput());
    if (phase == Phase::TLS && tls->isEstablished()) {
        ++tlsHandshakes;
        phase = Phase::SESSION;
        if (active)
            sendSessionInit();
    }
}

uint8_t BundleTcpCla::parseExtensions(const std::vector<uint8_t>& bytes, size_t begin, size_t end, bool transfer)
{
    while (begin < end) {
        if (end - begin < 5)
            return EXTENSION_FAILURE;
        const auto critical = bytes[begin] & 1;
        const auto type = getUnsigned(bytes, begin + 1, 2);
        const auto length = getUnsigned(bytes, begin + 3, 2);
        begin += 5;
        if (length > end - begin)
            return EXTENSION_FAILURE;
        if (transfer && type == TRANSFER_LENGTH) {
            if (declaredLength || length != 8)
                return EXTENSION_FAILURE;
            declaredLength = getUnsigned(bytes, begin, 8);
            if (*declaredLength > transferMru)
                return NO_RESOURCES;
        }
        else if (critical)
            return EXTENSION_FAILURE;
        begin += length;
    }
    return 0;
}

void BundleTcpCla::receiveSessionInit(const std::vector<uint8_t>& bytes)
{
    const size_t nodeLength = getUnsigned(bytes, 19, 2);
    const std::string advertised(bytes.begin() + 21, bytes.begin() + 21 + nodeLength);
    const auto peer = BundleEncoding::normalizeEndpoint(advertised, true);
    const auto rxSegment = getUnsigned(bytes, 3, 8);
    const auto rxTransfer = getUnsigned(bytes, 11, 8);
    if (!peer || *peer != peerNodeId || !rxSegment || !rxTransfer ||
        parseExtensions(bytes, 25 + nodeLength, bytes.size(), false)) {
        terminate(CONTACT_FAILURE);
        return;
    }
    peerSegmentMru = std::min<uint64_t>(rxSegment, segmentMru);
    peerTransferMru = std::min<uint64_t>(rxTransfer, BundleEncoding::MAX_BUNDLE_BYTES);
    if (!active)
        sendSessionInit();
    ++started;
    phase = Phase::ESTABLISHED;
    negotiatedKeepalive = std::min<uint64_t>(keepaliveInterval, getUnsigned(bytes, 1, 2));
    if (negotiatedKeepalive) {
        scheduleAfter(SimTime(negotiatedKeepalive, SIMTIME_S), keepaliveTimer);
        scheduleAfter(SimTime(2 * negotiatedKeepalive, SIMTIME_S), idleTimer);
    }
    if (active)
        startSend();
}

void BundleTcpCla::startSend()
{
    if (attempted.size() >= maxOutboundTransfers) {
        terminate(0);
        return;
    }
    for (const auto& [identity, record] : agent->getForwardingRecords()) {
        if ((!allowBundleFragments && identity.fragmentExtent) || attempted.count(identity) ||
            !BundleEncoding::isSameNode(peerNodeId, record.destination))
            continue;
        const auto data = agent->prepareForwardingData(identity);
        const auto expiry = agent->getForwardingExpiry(identity);
        if (data && expiry && *expiry > simTime() && data->getByteArraySize() <= peerTransferMru) {
            attempted.insert(identity);
            outgoing = data;
            outgoingIdentity = identity;
            outgoingExpiry = *expiry;
            outgoingSession = activeSessionInstance;
            rescheduleAt(*outgoingExpiry, transferExpiryTimer);
            sendSegment();
            return;
        }
    }
    terminate(0);
}

void BundleTcpCla::completeSend()
{
    cancelEvent(transferExpiryTimer);
    outgoing.reset();
    outgoingIdentity.reset();
    outgoingExpiry.reset();
    outgoingSession = 0;
    written = 0;
    lastFlags = 0;
    ++outboundId;
    startSend();
}

void BundleTcpCla::interruptTransfer()
{
    ASSERT(outgoing && outgoingIdentity && !(lastFlags & END));
    cancelEvent(transferExpiryTimer);
    const auto identity = *outgoingIdentity;
    outgoing.reset();
    outgoingIdentity.reset();
    outgoingExpiry.reset();
    outgoingSession = 0;
    written = 0;
    lastFlags = 0;
    ++interrupted;
    sessionInterrupted = true;
    agent->recordTcpInterrupted(identity);
    terminate(0);
}

void BundleTcpCla::sendSegment()
{
    if (outgoingExpiry && simTime() >= *outgoingExpiry) {
        interruptTransfer();
        return;
    }
    const auto& payload = outgoing->getBytes();
    const auto length = std::min(peerSegmentMru, payload.size() - written);
    lastFlags = (written ? 0 : START) | (written + length == payload.size() ? END : 0);
    std::vector<uint8_t> bytes{SEGMENT, lastFlags};
    appendUnsigned(bytes, outboundId, 8);
    if (lastFlags == START) {
        appendUnsigned(bytes, 13, 4);
        bytes.push_back(1); // Critical Transfer Length extension.
        appendUnsigned(bytes, TRANSFER_LENGTH, 2);
        appendUnsigned(bytes, 8, 2);
        appendUnsigned(bytes, payload.size(), 8);
    }
    else if (lastFlags & START)
        appendUnsigned(bytes, 0, 4);
    appendUnsigned(bytes, length, 8);
    bytes.insert(bytes.end(), payload.begin() + written, payload.begin() + written + length);
    written += length;
    if (lastFlags & END)
        cancelEvent(transferExpiryTimer);
    ++sentSegments;
    sendBytes(bytes);
}

void BundleTcpCla::refuse(uint64_t id, uint8_t reason)
{
    std::vector<uint8_t> bytes{REFUSE, reason};
    appendUnsigned(bytes, id, 8);
    sendBytes(bytes);
    ++rejected;
    discardTransfer = true;
}

void BundleTcpCla::receiveSegment(const std::vector<uint8_t>& bytes)
{
    const auto flags = bytes[1];
    const auto id = getUnsigned(bytes, 2, 8);
    size_t lengthOffset = 10;
    if (flags & START) {
        if ((incomingId && !discardTransfer) || incomingIds.count(id)) {
            fail();
            return;
        }
        if (incomingIds.size() >= MAX_SESSION_TRANSFERS) {
            terminate(5); // Resource exhaustion.
            return;
        }
        incoming.clear();
        incomingIds.insert(id);
        incomingId = id;
        declaredLength.reset();
        discardTransfer = false;
        lengthOffset = 14 + getUnsigned(bytes, 10, 4);
        const auto reason = parseExtensions(bytes, 14, lengthOffset, true);
        if (reason)
            refuse(id, reason);
    }
    else if (!incomingId || *incomingId != id) {
        fail();
        return;
    }
    const auto count = bytes.size() - lengthOffset - 8;
    if (!discardTransfer && count > transferMru - incoming.size())
        refuse(id, NO_RESOURCES);
    if (!discardTransfer && declaredLength && (incoming.size() + count > *declaredLength ||
        ((flags & END) && incoming.size() + count != *declaredLength)))
        refuse(id, NOT_ACCEPTABLE);
    if (!discardTransfer) {
        incoming.insert(incoming.end(), bytes.begin() + lengthOffset + 8, bytes.end());
        const auto total = incoming.size();
        if (flags & END) {
            const auto admitted = agent->admitTcpBundle(std::move(incoming), allowBundleFragments);
            if (admitted == BundleStore::Admission::ACCEPTED)
                ++received;
            else
                refuse(id, admitted == BundleStore::Admission::DUPLICATE ? COMPLETED :
                       admitted == BundleStore::Admission::FULL ? NO_RESOURCES : NOT_ACCEPTABLE);
        }
        if (!discardTransfer) {
            std::vector<uint8_t> ack{ACK, flags};
            appendUnsigned(ack, id, 8);
            appendUnsigned(ack, total, 8);
            sendBytes(ack);
            ++receivedSegments;
        }
    }
    if (flags & END) {
        incoming.clear();
        incomingId.reset();
    }
}

void BundleTcpCla::receiveMessage(const std::vector<uint8_t>& bytes)
{
    if (phase == Phase::ESTABLISHED && negotiatedKeepalive)
        rescheduleAfter(SimTime(2 * negotiatedKeepalive, SIMTIME_S), idleTimer);
    if (bytes[0] == TERM) {
        if (bytes[1] & REPLY) {
            if (phase != Phase::ENDING) {
                fail();
                return;
            }
        }
        else
            sendBytes({TERM, REPLY, bytes[2]});
        closeSession(bytes[2] == 0 && !sessionInterrupted && !outgoing && (!incomingId || discardTransfer));
    }
    else if (phase == Phase::ENDING) {
        if (bytes[0] == REJECT)
            fail();
    }
    else if (phase == Phase::SESSION && bytes[0] == INIT)
        receiveSessionInit(bytes);
    else if (phase == Phase::ESTABLISHED && bytes[0] == SEGMENT)
        receiveSegment(bytes);
    else if (phase == Phase::ESTABLISHED && bytes[0] == ACK && outgoing &&
             outgoingSession == activeSessionInstance &&
             getUnsigned(bytes, 2, 8) == outboundId && (bytes[1] & 3) == lastFlags &&
             getUnsigned(bytes, 10, 8) == written) {
        if (lastFlags & END) {
            ++acknowledged;
            agent->recordTcpForwarding(*outgoingIdentity);
            completeSend();
        }
        else
            sendSegment();
    }
    else if (phase == Phase::ESTABLISHED && bytes[0] == REFUSE && outgoing &&
             outgoingSession == activeSessionInstance &&
             getUnsigned(bytes, 2, 8) == outboundId) {
        ++rejected;
        completeSend();
    }
    else if (phase == Phase::ESTABLISHED && bytes[0] == KEEPALIVE) {
        if (negotiatedKeepalive)
            ++receivedKeepalives;
        else
            sendBytes({REJECT, 2, KEEPALIVE});
    }
    else {
        if (bytes[0] == REJECT)
            fail();
        else
            sendBytes({REJECT, 3, bytes[0]}); // Unexpected message in this state.
    }
}

void BundleTcpCla::socketDataArrived(TcpSocket *connected, Packet *packet, bool urgent)
{
    std::unique_ptr<Packet> owned(packet);
    if (connected != socket.get() || phase == Phase::CLOSING || phase == Phase::CLOSED)
        return;
    if (urgent || packet->hasBitError() || packet->getByteLength() > readSize) {
        fail();
        return;
    }
    const auto bytes = packet->peekDataAsBytes();
    const auto& data = bytes->getBytes();
    try {
        if (tls && (phase == Phase::TLS || tls->isEstablished()))
            receiveTls(data);
        else
            pending.insert(pending.end(), data.begin(), data.end());
        while (!pending.empty() && phase != Phase::TLS && phase != Phase::CLOSING && phase != Phase::CLOSED) {
            const bool contact = phase == Phase::CONTACT;
            const auto length = contact ? framer->contactLength(pending) : framer->messageLength(pending);
            if (!length)
                break;
            std::vector<uint8_t> frame(pending.begin(), pending.begin() + *length);
            pending.erase(pending.begin(), pending.begin() + *length);
            if (contact)
                receiveContact(frame);
            else
                receiveMessage(frame);
        }
    }
    catch (const std::invalid_argument&) {
        if (phase != Phase::CONTACT && !pending.empty())
            sendBytes({REJECT, 1, pending.front()});
        closeSession(false);
    }
    catch (const std::length_error&) {
        fail();
    }
    if (phase != Phase::CLOSING && phase != Phase::CLOSED)
        connected->read(readSize);
}

void BundleTcpCla::terminate(uint8_t reason)
{
    cancelEvent(keepaliveTimer);
    cancelEvent(idleTimer);
    phase = Phase::ENDING;
    sendBytes({TERM, 0, reason});
}

void BundleTcpCla::closeSession(bool success)
{
    if (success)
        ++terminated;
    else
        ++failed;
    phase = Phase::CLOSING;
    cancelEvent(timeoutTimer);
    if (tls && tls->isEstablished()) {
        tls->shutdown();
        sendTransport(tls->takeOutput());
    }
    socket->close();
    clearTransfer();
}

void BundleTcpCla::fail()
{
    ++failed;
    phase = Phase::CLOSED;
    cancelEvent(timeoutTimer);
    socket->abort();
    clearTransfer();
}

void BundleTcpCla::clearTransfer()
{
    cancelEvent(keepaliveTimer);
    cancelEvent(idleTimer);
    cancelEvent(transferExpiryTimer);
    negotiatedKeepalive = 0;
    tls.reset();
    pending.clear();
    incoming.clear();
    incomingId.reset();
    incomingIds.clear();
    declaredLength.reset();
    discardTransfer = false;
    outgoing.reset();
    outgoingIdentity.reset();
    outgoingExpiry.reset();
    activeSessionInstance = 0;
    outgoingSession = 0;
    sessionInterrupted = false;
    attempted.clear();
    outboundId = 0;
    written = 0;
    lastFlags = 0;
}

void BundleTcpCla::reset()
{
    cancelEvent(openTimer);
    cancelEvent(timeoutTimer);
    if (socket)
        socket->abort();
    socket.reset();
    clearTransfer();
    phase = Phase::CLOSED;
}

void BundleTcpCla::finish()
{
    recordScalar("started", started);
    recordScalar("terminated", terminated);
    recordScalar("received", received);
    recordScalar("acknowledged", acknowledged);
    recordScalar("rejected", rejected);
    recordScalar("failed", failed);
    if (interrupted)
        recordScalar("interrupted", interrupted);
    recordScalar("sentSegments", sentSegments);
    recordScalar("receivedSegments", receivedSegments);
    recordScalar("sentKeepalives", sentKeepalives);
    recordScalar("receivedKeepalives", receivedKeepalives);
    recordScalar("idleTimeouts", idleTimeouts);
    recordScalar("tlsHandshakes", tlsHandshakes);
}

} // namespace inet::dtn
