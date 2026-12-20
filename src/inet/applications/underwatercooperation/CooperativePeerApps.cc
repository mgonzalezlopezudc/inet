// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/single/CooperativeWaypointMobility.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/power/contract/IEpEnergyGenerator.h"
#include "inet/power/contract/IEpEnergyConsumer.h"
#include "inet/power/contract/IEpEnergyStorage.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

namespace {

Coord readPosition(cPar& parameter)
{
    auto values = check_and_cast<cValueArray *>(parameter.objectValue());
    if (values->size() != 3)
        throw cRuntimeError("Expected three coordinates");
    Coord position(values->get(0).doubleValue(), values->get(1).doubleValue(), values->get(2).doubleValue());
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
        throw cRuntimeError("Expected finite coordinates");
    return position;
}

void writeDouble(MemoryOutputStream& stream, double value)
{
    static_assert(sizeof(double) == sizeof(uint64_t) && std::numeric_limits<double>::is_iec559);
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    stream.writeUint64Be(bits);
}

double readDouble(MemoryInputStream& stream)
{
    auto bits = stream.readUint64Be();
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

class CooperativePeerApp : public UdpBasicApp
{
  protected:
    CooperativeWaypointMobility *mobility = nullptr;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            mobility = check_and_cast<CooperativeWaypointMobility *>(getContainingNode(this)->getSubmodule("mobility"));
            if (localPort <= 0 || destPort <= 0 || localPort > 65535 || destPort > 65535 ||
                !par("clockModule").stdstringValue().empty())
                throw cRuntimeError("Cooperation requires explicit UDP ports and simulation time");
        }
    }

    virtual void processStart() override
    {
        destAddresses.clear();
        destAddressStr.clear();
        if (cStringTokenizer(par("destAddresses").stringValue()).asVector().size() != 1)
            throw cRuntimeError("Expected one configured peer");
        UdpBasicApp::processStart();
    }

    bool fromPeer(const Packet *packet) const
    {
        return !packet->hasBitError() &&
               packet->getTag<L3AddressInd>()->getSrcAddress() == destAddresses.at(0) &&
               packet->getTag<L4PortInd>()->getSrcPort() == destPort;
    }

    void sendBytes(const char *name, const MemoryOutputStream& stream, const L3Address& destination)
    {
        if (destination.isUnspecified())
            throw cRuntimeError("Peer address could not be resolved");
        auto packet = new Packet(name, makeShared<BytesChunk>(stream.getData()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, destination, destPort);
        numSent++;
    }

    void sendBytes(const char *name, const MemoryOutputStream& stream)
    {
        sendBytes(name, stream, destAddresses.at(0));
    }

    virtual void stopControl() { mobility->hold(); }

    virtual void processStop() override
    {
        stopControl();
        UdpBasicApp::processStop();
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override
    {
        stopControl();
        UdpBasicApp::handleStopOperation(operation);
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        stopControl();
        UdpBasicApp::handleCrashOperation(operation);
    }
};

} // namespace

/**
 * Both peers apply the same minimum-sum assignment to immutable bids.
 * A missing bid prevents local commitment, even under asymmetric loss.
 */
class CooperativeTaskApp : public CooperativePeerApp
{
  protected:
    using Costs = std::array<uint64_t, 2>;
    std::array<Coord, 2> targets;
    int rank = -1;
    simtime_t epoch, period, bidOffset, decisionOffset;
    uint32_t round = 0;
    Costs ownCosts{};
    std::optional<Costs> peerCosts;
    cMessage *bidTimer = nullptr;
    cMessage *decisionTimer = nullptr;
    simsignal_t selectedSignal = SIMSIGNAL_NULL;
    simsignal_t bidReceivedSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        CooperativePeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            auto configuredRank = par("rank").intValue();
            epoch = par("epoch");
            period = par("roundPeriod");
            bidOffset = par("bidOffset");
            decisionOffset = par("decisionOffset");
            targets = {readPosition(par("task0")), readPosition(par("task1"))};
            if ((configuredRank != 0 && configuredRank != 1) || epoch < SIMTIME_ZERO || period <= SIMTIME_ZERO ||
                bidOffset < SIMTIME_ZERO || decisionOffset <= bidOffset || decisionOffset >= period ||
                targets[0] == targets[1])
                throw cRuntimeError("Invalid bid rank, targets or round timing");
            rank = configuredRank;
            bidTimer = new cMessage("send bid");
            decisionTimer = new cMessage("choose task");
            decisionTimer->setSchedulingPriority(1);
            selectedSignal = registerSignal("taskSelected");
            bidReceivedSignal = registerSignal("bidReceived");
        }
    }

    virtual void handleStartOperation(LifecycleOperation *operation) override
    {
        auto now = simTime();
        auto next = epoch;
        if (now > epoch) {
            auto elapsed = (now - epoch).raw();
            auto slots = elapsed / period.raw() + (elapsed % period.raw() != 0);
            next = epoch + period * slots;
        }
        startTime = computeClockTimeFromSimTime(next);
        UdpBasicApp::handleStartOperation(operation);
    }

    virtual void sendPacket() override
    {
        auto elapsed = (simTime() - epoch).raw();
        if (elapsed < 0 || elapsed % period.raw() != 0 ||
            elapsed / period.raw() > UINT32_MAX || decisionTimer->isScheduled())
            throw cRuntimeError("Bid round is outside the configured synchronized schedule");
        round = elapsed / period.raw();
        mobility->hold();
        auto position = mobility->getCurrentPosition();
        for (int i = 0; i < 2; ++i) {
            double millimetres = position.distance(targets[i]) * 1000;
            if (!(millimetres >= 0 && millimetres < static_cast<double>(UINT64_MAX / 2)))
                throw cRuntimeError("Bid distance outside supported range");
            ownCosts[i] = std::llround(millimetres);
        }
        peerCosts.reset();
        scheduleAfter(bidOffset, bidTimer);
        scheduleAfter(decisionOffset, decisionTimer);
    }

    void sendBid()
    {
        MemoryOutputStream stream;
        stream.writeUint32Be(round);
        stream.writeByte(rank);
        for (auto cost : ownCosts)
            stream.writeUint64Be(cost);
        sendBytes("cooperativeBid", stream);
    }

    void decide()
    {
        int task = -1;
        if (peerCosts) {
            const auto& first = rank == 0 ? ownCosts : *peerCosts;
            const auto& second = rank == 0 ? *peerCosts : ownCosts;
            bool straight = first[0] + second[1] <= first[1] + second[0];
            task = straight ? rank : 1 - rank;
            mobility->moveTo(targets[task]);
        }
        emit(selectedSignal, static_cast<intval_t>(task));
    }

    virtual void processPacket(Packet *packet) override
    {
        if (fromPeer(packet) && packet->getDataLength() == B(21) &&
            decisionTimer->isScheduled() && simTime() < decisionTimer->getArrivalTime()) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto receivedRound = stream.readUint32Be();
            auto receivedRank = stream.readByte();
            Costs costs{stream.readUint64Be(), stream.readUint64Be()};
            if (receivedRound == round && receivedRank == 1 - rank && !peerCosts &&
                costs[0] <= UINT64_MAX / 2 && costs[1] <= UINT64_MAX / 2) {
                peerCosts = costs;
                emit(bidReceivedSignal, static_cast<intval_t>(round));
            }
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == bidTimer)
            sendBid();
        else if (msg == decisionTimer)
            decide();
        else
            UdpBasicApp::handleMessageWhenUp(msg);
    }

    virtual void stopControl() override
    {
        cancelEvent(bidTimer);
        cancelEvent(decisionTimer);
        peerCosts.reset();
        CooperativePeerApp::stopControl();
    }

  public:
    virtual ~CooperativeTaskApp()
    {
        cancelAndDelete(bidTimer);
        cancelAndDelete(decisionTimer);
    }
};

Define_Module(CooperativeTaskApp);

class CooperativeAvoidanceApp : public CooperativePeerApp
{
  protected:
    struct Pose {
        simtime_t time;
        Coord position;
        Coord velocity;
    };
    Coord target;
    bool yielding = false;
    double clearance = 0;
    simtime_t horizon, maxAge, minimumHold;
    std::optional<Pose> peer;
    cMessage *resumeTimer = nullptr;
    simsignal_t holdingSignal = SIMSIGNAL_NULL;
    simsignal_t separationSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        CooperativePeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            target = readPosition(par("targetPosition"));
            yielding = par("yielding");
            clearance = par("clearance");
            horizon = par("predictionHorizon");
            maxAge = par("maxReportAge");
            minimumHold = par("minimumHold");
            if (!(clearance > 0) || !std::isfinite(clearance) || horizon <= SIMTIME_ZERO ||
                maxAge <= SIMTIME_ZERO || minimumHold <= SIMTIME_ZERO)
                throw cRuntimeError("Invalid avoidance clearance or timing");
            resumeTimer = new cMessage("reconsider waypoint");
            holdingSignal = registerSignal("holding");
            separationSignal = registerSignal("predictedSeparation");
        }
    }

    virtual void processStart() override
    {
        peer.reset();
        mobility->moveTo(target);
        emit(holdingSignal, false);
        CooperativePeerApp::processStart();
    }

    virtual void sendPacket() override
    {
        MemoryOutputStream stream;
        stream.writeUint64Be(simTime().raw());
        auto position = mobility->getCurrentPosition();
        auto velocity = mobility->getCurrentVelocity();
        for (auto value : {position.x, position.y, position.z, velocity.x, velocity.y, velocity.z})
            writeDouble(stream, value);
        sendBytes("cooperativePose", stream);
    }

    bool fresh() const { return peer && simTime() - peer->time < maxAge; }

    double predictedDistance(const Coord& ownVelocity) const
    {
        auto relativePosition = peer->position + peer->velocity * (simTime() - peer->time).dbl() - mobility->getCurrentPosition();
        auto relativeVelocity = peer->velocity - ownVelocity;
        double squaredSpeed = relativeVelocity.squareLength();
        double closest = squaredSpeed > 0 ? std::clamp(-(relativePosition * relativeVelocity) / squaredSpeed, 0.0, horizon.dbl()) : 0;
        return (relativePosition + relativeVelocity * closest).length();
    }

    void considerYield()
    {
        auto velocity = mobility->getCurrentVelocity();
        double separation = predictedDistance(velocity);
        emit(separationSignal, separation);
        if (yielding && velocity != Coord::ZERO && !resumeTimer->isScheduled() &&
            separation < clearance && predictedDistance(Coord::ZERO) >= clearance) {
            mobility->hold();
            emit(holdingSignal, true);
            scheduleAfter(minimumHold, resumeTimer);
        }
    }

    void considerResume()
    {
        auto remaining = target - mobility->getCurrentPosition();
        if (remaining == Coord::ZERO || (fresh() && predictedDistance(remaining * (mobility->getMaxSpeed() / remaining.length())) >= clearance)) {
            mobility->moveTo(target);
            emit(holdingSignal, false);
        }
        else
            scheduleAfter(maxAge, resumeTimer);
    }

    virtual void processPacket(Packet *packet) override
    {
        if (fromPeer(packet) && packet->getDataLength() == B(56)) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto ticks = stream.readUint64Be();
            if (ticks <= static_cast<uint64_t>(simTime().raw())) {
                auto time = SimTime::fromRaw(ticks);
                std::array<double, 6> values;
                for (auto& value : values)
                    value = readDouble(stream);
                if (simTime() - time < maxAge && (!peer || time > peer->time) &&
                    std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); })) {
                    peer = Pose{time, Coord(values[0], values[1], values[2]), Coord(values[3], values[4], values[5])};
                    considerYield();
                }
            }
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == resumeTimer)
            considerResume();
        else
            UdpBasicApp::handleMessageWhenUp(msg);
    }

    virtual void stopControl() override
    {
        cancelEvent(resumeTimer);
        peer.reset();
        CooperativePeerApp::stopControl();
    }

  public:
    virtual ~CooperativeAvoidanceApp() { cancelAndDelete(resumeTimer); }
};

Define_Module(CooperativeAvoidanceApp);

class CooperativeObservationApp : public UdpBasicApp
{
  protected:
    struct Observation {
        simtime_t timestamp;
        Coord position;
        double range;
    };
    std::string role;
    CooperativeWaypointMobility *mobility = nullptr;
    std::optional<Coord> waypoint;
    Coord trackingOffset;
    std::map<L3Address, Observation> observations;
    std::vector<L3Address> sources;
    simtime_t maxAge, serializationDelay, lookahead;
    double soundSpeed, maxResidual;
    bool extrapolate, valid = false;
    cMessage *expiryTimer = nullptr;
    simsignal_t validSignal, xSignal, ySignal, zSignal, residualSignal, ageSignal;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            role = par("role").stdstringValue();
            maxAge = par("maxReportAge");
            serializationDelay = par("serializationDelay");
            lookahead = par("lookahead");
            soundSpeed = par("soundSpeed");
            maxResidual = par("maxRangeResidual");
            extrapolate = par("extrapolate");
            trackingOffset = readPosition(par("trackingOffset"));
            auto sourceNames = cStringTokenizer(par("sources").stringValue()).asVector();
            auto destinations = cStringTokenizer(par("destAddresses").stringValue()).asVector();
            if ((role != "beacon" && role != "localizer" && role != "tracker") ||
                (role == "beacon" ? destinations.size() != 1 || !sourceNames.empty() :
                    !destinations.empty() || (role == "tracker" ? sourceNames.size() != 1 : sourceNames.size() < 4)) ||
                maxAge <= SIMTIME_ZERO || serializationDelay < SIMTIME_ZERO || lookahead < SIMTIME_ZERO ||
                !std::isfinite(soundSpeed) || soundSpeed <= 0 || !std::isfinite(maxResidual) || maxResidual < 0 ||
                localPort <= 0 || localPort > 65535 || destPort <= 0 || destPort > 65535 ||
                !par("clockModule").stdstringValue().empty())
                throw cRuntimeError("Invalid cooperative observation configuration");
            if (role != "localizer")
                mobility = check_and_cast<CooperativeWaypointMobility *>(getContainingNode(this)->getSubmodule("mobility"));
            if (check_and_cast<cValueArray *>(par("beaconWaypoint").objectValue())->size() != 0) {
                if (role != "beacon")
                    throw cRuntimeError("Only a beacon can specify a beacon waypoint");
                waypoint = readPosition(par("beaconWaypoint"));
            }
            expiryTimer = new cMessage("expire observation");
            validSignal = registerSignal("estimateValid");
            xSignal = registerSignal("estimateX");
            ySignal = registerSignal("estimateY");
            zSignal = registerSignal("estimateZ");
            residualSignal = registerSignal("rangeResidual");
            ageSignal = registerSignal("reportAge");
        }
    }

    virtual void processStart() override
    {
        destAddresses.clear();
        destAddressStr.clear();
        sources.clear();
        for (const auto& name : cStringTokenizer(par("sources").stringValue()).asVector()) {
            auto address = L3AddressResolver().resolve(name.c_str());
            if (address.isUnspecified() || std::find(sources.begin(), sources.end(), address) != sources.end())
                throw cRuntimeError("Expected distinct resolved observation sources");
            sources.push_back(address);
        }
        if (waypoint)
            mobility->moveTo(*waypoint);
        UdpBasicApp::processStart();
    }

    virtual void sendPacket() override
    {
        MemoryOutputStream stream;
        stream.writeUint64Be(simTime().raw());
        auto position = mobility->getCurrentPosition();
        for (double value : {position.x, position.y, position.z})
            writeDouble(stream, value);
        auto packet = new Packet("positionBeacon", makeShared<BytesChunk>(stream.getData()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, chooseDestAddr(), destPort);
        numSent++;
    }

    void setValid(bool value)
    {
        if (valid != value) {
            valid = value;
            emit(validSignal, valid);
        }
    }

    void publish(const Coord& position)
    {
        setValid(true);
        emit(xSignal, position.x);
        emit(ySignal, position.y);
        emit(zSignal, position.z);
    }

    void expire()
    {
        for (auto it = observations.begin(); it != observations.end(); ) {
            if (simTime() - it->second.timestamp >= maxAge)
                it = observations.erase(it);
            else
                ++it;
        }
        cancelEvent(expiryTimer);
        for (const auto& entry : observations) {
            auto deadline = entry.second.timestamp + maxAge;
            if (!expiryTimer->isScheduled() || deadline < expiryTimer->getArrivalTime()) {
                cancelEvent(expiryTimer);
                scheduleAt(deadline, expiryTimer);
            }
        }
    }

    void localize()
    {
        std::vector<std::pair<std::array<double, 3>, double>> ranges;
        for (const auto& entry : observations) {
            const auto& sample = entry.second;
            ranges.push_back({{sample.position.x, sample.position.y, sample.position.z}, sample.range});
        }
        auto result = RuntimeRangePositionEstimator::solveRanges(ranges, maxResidual);
        if (result.residual)
            emit(residualSignal, *result.residual);
        if (result.status == RuntimeRangePositionEstimator::Status::VALID) {
            const auto& position = *result.position;
            publish(Coord(position[0], position[1], position[2]));
        }
        else
            setValid(false);
    }

    virtual void processPacket(Packet *packet) override
    {
        auto source = packet->getTag<L3AddressInd>()->getSrcAddress();
        if (!packet->hasBitError() && packet->getDataLength() == B(32) &&
            packet->getTag<L4PortInd>()->getSrcPort() == destPort &&
            std::find(sources.begin(), sources.end(), source) != sources.end()) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto ticks = stream.readUint64Be();
            double x = readDouble(stream), y = readDouble(stream), z = readDouble(stream);
            if (ticks <= static_cast<uint64_t>(simTime().raw()) &&
                std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) {
                auto timestamp = SimTime::fromRaw(ticks);
                auto age = simTime() - timestamp;
                auto previous = observations.find(source);
                if (age < maxAge && (previous == observations.end() || timestamp > previous->second.timestamp) &&
                    (role != "localizer" || age >= serializationDelay)) {
                    Coord position(x, y, z);
                    emit(ageSignal, age.dbl());
                    if (role == "tracker") {
                        Coord velocity = Coord::ZERO;
                        if (extrapolate && previous != observations.end() &&
                            simTime() - previous->second.timestamp < maxAge)
                            velocity = (position - previous->second.position) / (timestamp - previous->second.timestamp).dbl();
                        Coord estimate = position + velocity * age.dbl();
                        publish(estimate);
                        mobility->moveTo(estimate + velocity * lookahead.dbl() + trackingOffset);
                    }
                    observations.insert_or_assign(source, Observation{timestamp, position, (age - serializationDelay).dbl() * soundSpeed});
                    expire();
                    if (role == "localizer")
                        localize();
                }
            }
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == expiryTimer) {
            expire();
            if (role == "localizer")
                localize();
            else if (role == "tracker" && observations.empty()) {
                setValid(false);
                mobility->hold();
            }
        }
        else
            UdpBasicApp::handleMessageWhenUp(message);
    }

    void resetObservations()
    {
        cancelEvent(expiryTimer);
        observations.clear();
        setValid(false);
        if (mobility)
            mobility->hold();
    }

    virtual void processStop() override
    {
        resetObservations();
        UdpBasicApp::processStop();
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override
    {
        resetObservations();
        UdpBasicApp::handleStopOperation(operation);
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        resetObservations();
        UdpBasicApp::handleCrashOperation(operation);
    }

  public:
    virtual ~CooperativeObservationApp() { cancelAndDelete(expiryTimer); }
};

Define_Module(CooperativeObservationApp);

namespace {

// The optional confirmation suffix carries a queue-dependent charge limit.
class DockingPeerApp : public CooperativePeerApp
{
  protected:
    enum MessageType { REQUEST = 1, GRANT = 2, ARRIVAL = 3, CONFIRMATION = 4, RELEASE = 5, CANCEL = 6,
                       QUEUED = 7, GRANT_ACK = 8, RELEASE_ACK = 9, CANCEL_ACK = 10 };
    struct DockMessage {
        L3Address source;
        int type;
        simtime_t token;
        simtime_t deadline;
        Coord berth;
        Coord approach;
        std::optional<simtime_t> chargeLimit;
    };
    cMessage *leaseTimer = nullptr;
    cMessage *retryTimer = nullptr;
    bool reliableDocking = false;
    simtime_t retryInterval;
    int maxRetries = 0, retryCount = 0;
    std::optional<DockMessage> retryMessage;
    simsignal_t stateSignal = SIMSIGNAL_NULL;
    simsignal_t sentKindSignal, receivedKindSignal, retrySignal;

    virtual void initialize(int stage) override
    {
        CooperativePeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            leaseTimer = new cMessage("dock lease expiry");
            leaseTimer->setSchedulingPriority(-1);
            reliableDocking = par("reliableDocking");
            retryInterval = par("retryInterval");
            auto retries = par("maxRetries").intValue();
            if (retryInterval <= SIMTIME_ZERO || retries < 0 || retries > 10000)
                throw cRuntimeError("Invalid docking retry configuration");
            maxRetries = retries;
            retryTimer = new cMessage("dock retransmission");
            stateSignal = registerSignal("dockState");
            sentKindSignal = registerSignal("dockMessageSent");
            receivedKindSignal = registerSignal("dockMessageReceived");
            retrySignal = registerSignal("dockRetry");
        }
    }

    void sendDockMessage(MessageType type, simtime_t token, simtime_t deadline,
                         const Coord& berth = Coord::ZERO, const Coord& approach = Coord::ZERO,
                         const L3Address& destination = L3Address(), std::optional<simtime_t> chargeLimit = std::nullopt)
    {
        MemoryOutputStream stream;
        stream.writeByte(type);
        stream.writeUint64Be(token.raw());
        stream.writeUint64Be(deadline.raw());
        for (double value : {berth.x, berth.y, berth.z, approach.x, approach.y, approach.z})
            writeDouble(stream, value);
        if (chargeLimit)
            stream.writeUint64Be(chargeLimit->raw());
        sendBytes("dockMessage", stream, destination.isUnspecified() ? destAddresses.at(0) : destination);
        emit(sentKindSignal, static_cast<intval_t>(type));
    }

    void stopRetry()
    {
        cancelEvent(retryTimer);
        retryMessage.reset();
    }

    void scheduleRetry()
    {
        auto next = retryCount < maxRetries ? std::min(simTime() + retryInterval, retryMessage->deadline) : retryMessage->deadline;
        scheduleAt(next, retryTimer);
    }

    void sendReliable(MessageType type, simtime_t token, simtime_t deadline,
                      const Coord& berth = Coord::ZERO, const Coord& approach = Coord::ZERO,
                      const L3Address& destination = L3Address())
    {
        sendDockMessage(type, token, deadline, berth, approach, destination);
        if (reliableDocking) {
            stopRetry();
            retryMessage = DockMessage{destination, type, token, deadline, berth, approach, std::nullopt};
            retryCount = 0;
            scheduleRetry();
        }
    }

    virtual void receiveDockMessage(const DockMessage& message) = 0;
    virtual void leaseExpired() = 0;

    virtual void processPacket(Packet *packet) override
    {
        auto source = packet->getTag<L3AddressInd>()->getSrcAddress();
        if (operationalState == OPERATING && !packet->hasBitError() && packet->getTag<L4PortInd>()->getSrcPort() == destPort &&
            std::find(destAddresses.begin(), destAddresses.end(), source) != destAddresses.end() &&
            (packet->getDataLength() == B(65) || packet->getDataLength() == B(73))) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto type = stream.readByte();
            auto token = stream.readUint64Be();
            auto deadline = stream.readUint64Be();
            std::array<double, 6> coordinates;
            for (auto& value : coordinates)
                value = readDouble(stream);
            auto limit = packet->getDataLength() == B(73) ? stream.readUint64Be() : 0;
            if (type >= REQUEST && type <= (reliableDocking ? CANCEL_ACK : CANCEL) &&
                (packet->getDataLength() == B(65) || (type == CONFIRMATION && limit > 0 && limit <= static_cast<uint64_t>(SimTime::getMaxTime().raw()))) &&
                token <= static_cast<uint64_t>(simTime().raw()) &&
                deadline <= static_cast<uint64_t>(SimTime::getMaxTime().raw()) &&
                deadline > static_cast<uint64_t>(simTime().raw()) &&
                std::all_of(coordinates.begin(), coordinates.end(), [](double v) { return std::isfinite(v); })) {
                emit(receivedKindSignal, static_cast<intval_t>(type));
                receiveDockMessage({source, type, SimTime::fromRaw(token), SimTime::fromRaw(deadline),
                    Coord(coordinates[0], coordinates[1], coordinates[2]),
                    Coord(coordinates[3], coordinates[4], coordinates[5]),
                    limit ? std::optional<simtime_t>(SimTime::fromRaw(limit)) : std::nullopt});
            }
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == leaseTimer)
            leaseExpired();
        else if (message == retryTimer) {
            if (simTime() >= retryMessage->deadline)
                stopRetry();
            else {
                auto& item = *retryMessage;
                sendDockMessage(static_cast<MessageType>(item.type), item.token, item.deadline, item.berth, item.approach, item.source);
                emit(retrySignal, static_cast<intval_t>(++retryCount));
                scheduleRetry();
            }
        }
        else
            CooperativePeerApp::handleMessageWhenUp(message);
    }

    virtual void stopControl() override
    {
        cancelEvent(leaseTimer);
        stopRetry();
        CooperativePeerApp::stopControl();
    }

  public:
    virtual ~DockingPeerApp() { cancelAndDelete(leaseTimer); cancelAndDelete(retryTimer); }
};

} // namespace

class CooperativeDockApp : public DockingPeerApp
{
  protected:
    enum State { AVAILABLE, RESERVED, OCCUPIED };
    struct PendingRequest {
        DockMessage message;
        simtime_t received;
    };
    State state = AVAILABLE;
    Coord approachOffset;
    Coord berth;
    simtime_t maxLease, grantGuard, queuedChargeLimit;
    size_t maxPendingRequests;
    std::optional<DockMessage> active;
    std::map<L3Address, simtime_t> lastTokens;
    std::map<L3Address, DockMessage> terminalReplies;
    std::optional<simtime_t> activeChargeLimit;
    std::vector<PendingRequest> pending;
    std::vector<L3Address> priorityPeers;
    cMessage *queueTimer = nullptr;
    cMessage *grantTimer = nullptr;
    simsignal_t queueSignal, waitSignal;
    double tolerance;

    virtual void initialize(int stage) override
    {
        DockingPeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            approachOffset = readPosition(par("approachOffset"));
            maxLease = par("maxLease");
            grantGuard = par("grantGuard");
            queuedChargeLimit = par("queuedChargeLimit");
            auto limit = par("maxPendingRequests").intValue();
            tolerance = par("arrivalTolerance");
            if (maxLease <= SIMTIME_ZERO || !std::isfinite(tolerance) || tolerance <= 0 ||
                approachOffset.length() <= tolerance || grantGuard < SIMTIME_ZERO || queuedChargeLimit < SIMTIME_ZERO || limit < 0)
                throw cRuntimeError("Invalid dock geometry or lease");
            maxPendingRequests = limit;
            queueTimer = new cMessage("expire waiting reservations");
            queueTimer->setSchedulingPriority(-1);
            grantTimer = new cMessage("grant queued reservation");
            queueSignal = registerSignal("queueLength");
            waitSignal = registerSignal("reservationWait");
        }
    }

    virtual void processStart() override
    {
        destAddresses.clear();
        destAddressStr.clear();
        priorityPeers.clear();
        UdpBasicApp::processStart();
        if (destAddresses.empty())
            throw cRuntimeError("Expected at least one configured vehicle");
        std::vector<L3Address> distinct;
        for (const auto& address : destAddresses) {
            if (address.isUnspecified() || std::find(distinct.begin(), distinct.end(), address) != distinct.end())
                throw cRuntimeError("Expected distinct resolved docking vehicles");
            distinct.push_back(address);
        }
        for (const auto& name : cStringTokenizer(par("priorityPeers").stringValue()).asVector()) {
            auto address = L3AddressResolver().resolve(name.c_str());
            if (std::find(destAddresses.begin(), destAddresses.end(), address) == destAddresses.end())
                throw cRuntimeError("Priority peer is not a configured docking vehicle");
            priorityPeers.push_back(address);
        }
        if (reliableDocking && active) {
            if (active->deadline > simTime())
                scheduleAt(active->deadline, leaseTimer);
            else
                leaseExpired();
        }
    }

    void setState(State value)
    {
        state = value;
        emit(stateSignal, static_cast<intval_t>(state));
    }

    virtual void sendPacket() override {} // Respond to requests only.

    void updateQueue()
    {
        auto count = pending.size();
        pending.erase(std::remove_if(pending.begin(), pending.end(), [](const PendingRequest& entry) {
            return entry.message.deadline <= simTime();
        }), pending.end());
        if (pending.size() != count)
            emit(queueSignal, static_cast<intval_t>(pending.size()));
        cancelEvent(queueTimer);
        if (pending.empty())
            cancelEvent(grantTimer);
        else {
            auto next = std::min_element(pending.begin(), pending.end(), [](const PendingRequest& a, const PendingRequest& b) {
                return a.message.deadline < b.message.deadline;
            });
            scheduleAt(next->message.deadline, queueTimer);
        }
    }

    void grant(const PendingRequest& request)
    {
        active = request.message;
        berth = mobility->getCurrentPosition();
        setState(RESERVED);
        emit(waitSignal, (simTime() - request.received).dbl());
        scheduleAt(active->deadline, leaseTimer);
        sendReliable(GRANT, active->token, active->deadline, berth, berth + approachOffset, active->source);
    }

    void scheduleGrant()
    {
        updateQueue();
        if (state == AVAILABLE && !pending.empty() && !grantTimer->isScheduled())
            scheduleAfter(grantGuard, grantTimer);
    }

    void grantWaiting()
    {
        updateQueue();
        if (state == AVAILABLE && !pending.empty()) {
            auto preferred = std::find_if(pending.begin(), pending.end(), [this](const PendingRequest& entry) {
                return std::find(priorityPeers.begin(), priorityPeers.end(), entry.message.source) != priorityPeers.end();
            });
            if (preferred == pending.end())
                preferred = pending.begin();
            auto request = *preferred;
            pending.erase(preferred);
            emit(queueSignal, static_cast<intval_t>(pending.size()));
            updateQueue();
            grant(request);
        }
    }

    virtual void receiveDockMessage(const DockMessage& message) override
    {
        updateQueue();
        if (reliableDocking && (message.type == RELEASE || message.type == CANCEL)) {
            auto previous = terminalReplies.find(message.source);
            if (previous != terminalReplies.end() && previous->second.type == message.type &&
                previous->second.token == message.token && previous->second.deadline == message.deadline) {
                sendDockMessage(message.type == RELEASE ? RELEASE_ACK : CANCEL_ACK, message.token, message.deadline,
                                Coord::ZERO, Coord::ZERO, message.source);
                return;
            }
        }
        if (message.type == REQUEST && message.deadline - message.token <= maxLease) {
            if (reliableDocking && active && active->source == message.source && active->token == message.token &&
                active->deadline == message.deadline) {
                sendDockMessage(GRANT, active->token, active->deadline, berth, berth + approachOffset, active->source);
                return;
            }
            auto samePending = std::find_if(pending.begin(), pending.end(), [&](const PendingRequest& entry) {
                return entry.message.source == message.source && entry.message.token == message.token &&
                       entry.message.deadline == message.deadline;
            });
            if (reliableDocking && samePending != pending.end()) {
                sendDockMessage(QUEUED, message.token, message.deadline, Coord::ZERO, Coord::ZERO, message.source);
                return;
            }
            auto last = lastTokens.find(message.source);
            if ((last != lastTokens.end() && message.token <= last->second) ||
                (active && active->source == message.source) ||
                std::any_of(pending.begin(), pending.end(), [&](const PendingRequest& entry) {
                    return entry.message.source == message.source;
                }))
                return;
            if (state == AVAILABLE && pending.empty()) {
                lastTokens.insert_or_assign(message.source, message.token);
                grant({message, simTime()});
            }
            else if (pending.size() < maxPendingRequests) {
                lastTokens.insert_or_assign(message.source, message.token);
                pending.push_back({message, simTime()});
                emit(queueSignal, static_cast<intval_t>(pending.size()));
                if (reliableDocking)
                    sendDockMessage(QUEUED, message.token, message.deadline, Coord::ZERO, Coord::ZERO, message.source);
                scheduleGrant();
            }
        }
        else if (active && message.source == active->source && message.token == active->token &&
                 message.deadline == active->deadline) {
            if (state == RESERVED && message.type == GRANT_ACK && reliableDocking)
                stopRetry();
            else if ((state == RESERVED || (reliableDocking && state == OCCUPIED)) && message.type == ARRIVAL &&
                     message.berth.distance(berth) <= tolerance) {
                if (state == RESERVED) {
                    if (reliableDocking)
                        stopRetry();
                    activeChargeLimit = queuedChargeLimit > SIMTIME_ZERO && !pending.empty() ?
                        std::optional<simtime_t>(queuedChargeLimit) : std::nullopt;
                    setState(OCCUPIED);
                }
                sendDockMessage(CONFIRMATION, active->token, active->deadline, Coord::ZERO, Coord::ZERO, active->source, activeChargeLimit);
            }
            else if ((state == OCCUPIED && message.type == RELEASE) ||
                     (state == RESERVED && message.type == CANCEL)) {
                if (reliableDocking) {
                    terminalReplies.insert_or_assign(message.source, message);
                    sendDockMessage(message.type == RELEASE ? RELEASE_ACK : CANCEL_ACK, message.token, message.deadline,
                                    Coord::ZERO, Coord::ZERO, message.source);
                }
                cancelEvent(leaseTimer);
                leaseExpired();
            }
        }
        else if (message.type == CANCEL) {
            auto waiting = std::find_if(pending.begin(), pending.end(), [&](const PendingRequest& entry) {
                return entry.message.source == message.source && entry.message.token == message.token &&
                    entry.message.deadline == message.deadline;
            });
            if (waiting != pending.end()) {
                pending.erase(waiting);
                emit(queueSignal, static_cast<intval_t>(pending.size()));
                if (reliableDocking) {
                    terminalReplies.insert_or_assign(message.source, message);
                    sendDockMessage(CANCEL_ACK, message.token, message.deadline, Coord::ZERO, Coord::ZERO, message.source);
                }
                scheduleGrant();
            }
            else if (reliableDocking && message.deadline - message.token <= maxLease &&
                     (!active || active->source != message.source) &&
                     std::none_of(pending.begin(), pending.end(), [&](const PendingRequest& entry) { return entry.message.source == message.source; })) {
                auto last = lastTokens.find(message.source);
                if (last == lastTokens.end() || message.token > last->second) {
                    lastTokens.insert_or_assign(message.source, message.token);
                    terminalReplies.insert_or_assign(message.source, message);
                    sendDockMessage(CANCEL_ACK, message.token, message.deadline, Coord::ZERO, Coord::ZERO, message.source);
                }
            }
        }
    }

    virtual void leaseExpired() override
    {
        stopRetry();
        active.reset();
        activeChargeLimit.reset();
        setState(AVAILABLE);
        scheduleGrant();
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == grantTimer)
            grantWaiting();
        else if (message == queueTimer)
            scheduleGrant();
        else
            DockingPeerApp::handleMessageWhenUp(message);
    }

    virtual void stopControl() override
    {
        if (!reliableDocking) {
            if (state != AVAILABLE)
                setState(AVAILABLE);
            active.reset();
            activeChargeLimit.reset();
        }
        if (!pending.empty()) {
            pending.clear();
            emit(queueSignal, 0L);
        }
        cancelEvent(queueTimer);
        cancelEvent(grantTimer);
        DockingPeerApp::stopControl();
    }

  public:
    virtual ~CooperativeDockApp()
    {
        cancelAndDelete(queueTimer);
        cancelAndDelete(grantTimer);
    }
};

Define_Module(CooperativeDockApp);

class CooperativeDockingVehicleApp : public DockingPeerApp, public power::IEpEnergyGenerator, public power::IEpEnergyConsumer
{
  protected:
    enum State { IDLE, REQUESTED, APPROACHING, ALIGNING, AWAITING_CONFIRMATION, CHARGING, DEPARTING, COMPLETE,
                 TIMED_OUT, CLEARING, MISSION_OUTBOUND, MISSION_RETURN, MISSION_COMPLETE, MISSION_REFUSED };
    State state = IDLE;
    simtime_t leaseDuration, chargeDuration, token, deadline;
    Coord berth, approach;
    std::optional<Coord> departureWaypoint, missionWaypoint, missionReturnWaypoint, surveyedApproach, surveyedBerth;
    bool retryAfterTimeout, energyAware;
    bool adaptiveCharging = false;
    simtime_t maxAdaptiveChargeDuration, minAdaptiveChargeDuration;
    double chargingEnergyMargin = 0;
    bool grantAccepted = false;
    cMessage *stepTimer = nullptr;
    power::IEpEnergySink *energySink = nullptr;
    power::IEpEnergySource *energySource = nullptr;
    power::IEpEnergyStorage *storage = nullptr;
    power::W chargingPower = power::W(0);
    power::W generatedPower = power::W(0);
    power::W propulsionPower = power::W(0), hotelPower = power::W(0), consumedPower = power::W(0);
    double radioPowerBudget, energyReserve, waitingEnergyBudget;
    simsignal_t requiredSignal, availableSignal;
    simsignal_t chargeTargetSignal, chargeAvailableSignal, chargeDurationSignal, chargeLimitSignal;

    std::optional<Coord> optionalPosition(const char *name)
    {
        return check_and_cast<cValueArray *>(par(name).objectValue())->size() == 0 ?
            std::nullopt : std::optional<Coord>(readPosition(par(name)));
    }

    virtual void initialize(int stage) override
    {
        DockingPeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            leaseDuration = par("leaseDuration");
            chargeDuration = par("chargeDuration");
            adaptiveCharging = par("adaptiveCharging");
            maxAdaptiveChargeDuration = par("maxAdaptiveChargeDuration");
            minAdaptiveChargeDuration = par("minAdaptiveChargeDuration");
            chargingEnergyMargin = par("chargingEnergyMargin");
            retryAfterTimeout = par("retryAfterTimeout");
            chargingPower = power::W(par("chargingPower"));
            energySink = getModuleFromPar<power::IEpEnergySink>(par("energySinkModule"), this);
            energySource = dynamic_cast<power::IEpEnergySource *>(energySink);
            storage = dynamic_cast<power::IEpEnergyStorage *>(energySink);
            departureWaypoint = optionalPosition("departureWaypoint");
            missionWaypoint = optionalPosition("missionWaypoint");
            missionReturnWaypoint = optionalPosition("missionReturnWaypoint");
            surveyedApproach = optionalPosition("surveyedApproach");
            surveyedBerth = optionalPosition("surveyedBerth");
            energyAware = par("energyAware");
            propulsionPower = power::W(par("propulsionPower"));
            hotelPower = power::W(par("hotelPower"));
            radioPowerBudget = par("radioPowerBudget");
            energyReserve = par("energyReserve");
            waitingEnergyBudget = par("waitingEnergyBudget");
            if (leaseDuration <= SIMTIME_ZERO || (!adaptiveCharging && (chargeDuration <= SIMTIME_ZERO || chargeDuration >= leaseDuration)) ||
                !std::isfinite(chargingPower.get()) || chargingPower <= power::W(0) ||
                !std::isfinite(propulsionPower.get()) || propulsionPower < power::W(0) ||
                !std::isfinite(hotelPower.get()) || hotelPower < power::W(0) ||
                !std::isfinite(radioPowerBudget) || radioPowerBudget < 0 ||
                !std::isfinite(energyReserve) || energyReserve < 0 ||
                !std::isfinite(waitingEnergyBudget) || waitingEnergyBudget < 0 ||
                !std::isfinite(chargingEnergyMargin) || chargingEnergyMargin < 0 ||
                maxAdaptiveChargeDuration <= SIMTIME_ZERO || minAdaptiveChargeDuration < SIMTIME_ZERO ||
                minAdaptiveChargeDuration > maxAdaptiveChargeDuration ||
                ((propulsionPower > power::W(0) || hotelPower > power::W(0)) && !energySource) ||
                (missionWaypoint.has_value() != missionReturnWaypoint.has_value()) ||
                (missionWaypoint && (!storage || (energyAware && (!surveyedApproach || !surveyedBerth)))) ||
                (adaptiveCharging && (!missionWaypoint || !energyAware || !storage ||
                    chargingPower.get() <= hotelPower.get() + radioPowerBudget)))
                throw cRuntimeError("Invalid docking charge or lease configuration");
            consumedPower = hotelPower;
            requiredSignal = registerSignal("missionEnergyRequired");
            availableSignal = registerSignal("missionEnergyAvailable");
            chargeTargetSignal = registerSignal("chargeTargetEnergy");
            chargeAvailableSignal = registerSignal("chargeAvailableEnergy");
            chargeDurationSignal = registerSignal("selectedChargeDuration");
            chargeLimitSignal = registerSignal("chargeTimeLimit");
            stepTimer = new cMessage("dock maneuver completion");
        }
        else if (stage == INITSTAGE_POWER) {
            energySink->addEnergyGenerator(this);
            if (energySource)
                energySource->addEnergyConsumer(this);
        }
    }

    virtual void processStart() override
    {
        setVehiclePower(false);
        DockingPeerApp::processStart();
    }

    void setState(State value)
    {
        state = value;
        emit(stateSignal, static_cast<intval_t>(state));
    }

    void setCharging(bool enabled)
    {
        auto newPower = enabled ? chargingPower : power::W(0);
        if (generatedPower != newPower) {
            generatedPower = newPower;
            emit(power::IEpEnergyGenerator::powerGenerationChangedSignal, newPower.get());
        }
    }

    void setVehiclePower(bool moving, bool operating = true)
    {
        auto newPower = operating ? hotelPower + (moving ? propulsionPower : power::W(0)) : power::W(0);
        if (newPower != consumedPower) {
            consumedPower = newPower;
            emit(power::IEpEnergyConsumer::powerConsumptionChangedSignal, newPower.get());
        }
    }

    void requestDock()
    {
        if (reliableDocking && retryMessage)
            return;
        token = simTime();
        deadline = token + leaseDuration;
        grantAccepted = false;
        setState(REQUESTED);
        scheduleAt(deadline, leaseTimer);
        sendReliable(REQUEST, token, deadline);
    }

    double travelEnergy(double distance) const
    {
        return distance / mobility->getMaxSpeed() * (propulsionPower.get() + hotelPower.get() + radioPowerBudget);
    }

    double twoLegEnergy(double firstDistance, double secondDistance) const
    {
        if (adaptiveCharging)
            return (travelDuration(firstDistance) + travelDuration(secondDistance)).dbl() * plannedTravelPower();
        return travelEnergy(firstDistance + secondDistance);
    }

    bool canAfford(double available, double required, double buffer) const
    {
        return available >= required && (!adaptiveCharging || buffer > 0 || available > required);
    }

    double dockApproachEnergy(const Coord& entry, const Coord& destination) const
    {
        return twoLegEnergy(mobility->getCurrentPosition().distance(entry), entry.distance(destination)) + energyReserve;
    }

    void cancelDockForEnergy()
    {
        if (!reliableDocking)
            sendDockMessage(CANCEL, token, deadline);
        haltManeuver();
        if (isDown())
            return;
        setState(MISSION_REFUSED);
        if (reliableDocking)
            sendReliable(CANCEL, token, deadline);
    }

    void decideMission(bool allowDock)
    {
        auto current = mobility->getCurrentPosition();
        double required = twoLegEnergy(current.distance(*missionWaypoint), missionWaypoint->distance(*missionReturnWaypoint)) + energyReserve;
        double available = storage->getResidualEnergyCapacity().get();
        if (isDown())
            return;
        emit(requiredSignal, required);
        emit(availableSignal, available);
        if (isDown())
            return;
        if (!energyAware || canAfford(available, required, energyReserve))
            moveTo(MISSION_OUTBOUND, *missionWaypoint);
        else if (allowDock && canAfford(available, dockApproachEnergy(*surveyedApproach, *surveyedBerth) + waitingEnergyBudget,
                                       energyReserve + waitingEnergyBudget))
            requestDock();
        else
            setState(MISSION_REFUSED);
    }

    virtual void sendPacket() override
    {
        if (state == IDLE || (state == TIMED_OUT && retryAfterTimeout && simTime() >= deadline)) {
            if (missionWaypoint)
                decideMission(true);
            else
                requestDock();
        }
        else if (state == REQUESTED && missionWaypoint && energyAware) {
            auto available = storage->getResidualEnergyCapacity().get();
            if (!isDown() && state == REQUESTED && !canAfford(available, dockApproachEnergy(*surveyedApproach, *surveyedBerth), energyReserve))
                cancelDockForEnergy();
        }
    }

    virtual void processSend() override
    {
        UdpBasicApp::processSend();
        // Reading the battery can synchronously initiate node crash. The base
        // periodic sender rearms its clock event after sendPacket returns.
        if (operationalState != OPERATING)
            cancelClockEvent(selfMsg);
    }

    simtime_t travelDuration(double distance) const
    {
        double travel = distance / mobility->getMaxSpeed();
        simtime_t duration = travel;
        if (duration.dbl() < travel)
            duration += SimTime::fromRaw(1);
        if (distance > 0 && duration == SIMTIME_ZERO)
            duration = SimTime::fromRaw(1);
        return duration;
    }

    void moveTo(State next, const Coord& destination)
    {
        auto duration = travelDuration(mobility->getCurrentPosition().distance(destination));
        if (next != MISSION_OUTBOUND && next != MISSION_RETURN && simTime() + duration >= deadline) {
            leaseExpired();
            return;
        }
        setState(next);
        if (operationalState != OPERATING || state != next)
            return;
        mobility->moveTo(destination);
        setVehiclePower(duration > SIMTIME_ZERO);
        if (operationalState == OPERATING && state == next)
            scheduleAfter(duration, stepTimer);
    }

    simtime_t clearanceDuration()
    {
        auto duration = travelDuration(mobility->getCurrentPosition().distance(approach));
        if (departureWaypoint)
            duration += travelDuration(approach.distance(*departureWaypoint));
        return duration;
    }

    double plannedTravelPower() const
    {
        return propulsionPower.get() + hotelPower.get() + radioPowerBudget;
    }

    simtime_t roundChargeDuration(double seconds, simtime_t cap) const
    {
        if (seconds <= 0 || cap <= SIMTIME_ZERO)
            return SIMTIME_ZERO;
        if (seconds >= cap.dbl())
            return cap;
        simtime_t result = seconds;
        if (result.dbl() < seconds)
            result += SimTime::fromRaw(1);
        return std::min(result, cap);
    }

    simtime_t selectChargeDuration(simtime_t leaseLimit, const std::optional<simtime_t>& stationLimit)
    {
        auto limit = std::min(maxAdaptiveChargeDuration, leaseLimit);
        if (stationLimit)
            limit = std::min(limit, *stationLimit);
        auto clearance = departureWaypoint.value_or(approach);
        auto missionDuration = clearanceDuration() + travelDuration(clearance.distance(*missionWaypoint)) +
            travelDuration(missionWaypoint->distance(*missionReturnWaypoint));
        double target = missionDuration.dbl() * plannedTravelPower() + energyReserve + chargingEnergyMargin;
        double available = storage->getResidualEnergyCapacity().get();
        if (operationalState != OPERATING || state != AWAITING_CONFIRMATION)
            return SIMTIME_ZERO;
        double capacity = storage->getNominalEnergyCapacity().get();
        if (!std::isfinite(target) || !std::isfinite(available) || !std::isfinite(capacity) || capacity <= 0)
            throw cRuntimeError("Adaptive charging requires finite battery and mission energy estimates");
        double netPower = chargingPower.get() - hotelPower.get() - radioPowerBudget;
        double deficit = std::max(0.0, std::min(target, capacity) - available);
        auto duration = roundChargeDuration(deficit / netPower, limit);
        if (duration > SIMTIME_ZERO) {
            auto capacityLimit = roundChargeDuration((capacity - available) / netPower, limit);
            duration = std::min(std::max(duration, minAdaptiveChargeDuration), capacityLimit);
        }
        emit(chargeTargetSignal, target);
        emit(chargeAvailableSignal, available);
        emit(chargeLimitSignal, limit.dbl());
        emit(chargeDurationSignal, duration.dbl());
        return duration;
    }

    void departAfterCharging()
    {
        if (operationalState != OPERATING || (state != CHARGING && state != AWAITING_CONFIRMATION))
            return;
        if (adaptiveCharging) {
            auto available = storage->getResidualEnergyCapacity().get();
            if (operationalState != OPERATING || (state != CHARGING && state != AWAITING_CONFIRMATION))
                return;
            if (available <= clearanceDuration().dbl() * plannedTravelPower()) {
                haltManeuver();
                if (operationalState == OPERATING)
                    setState(MISSION_REFUSED);
                return;
            }
        }
        moveTo(DEPARTING, approach);
    }

    virtual void receiveDockMessage(const DockMessage& message) override
    {
        if (message.token != token || message.deadline != deadline)
            return;
        if (reliableDocking && (message.type == RELEASE_ACK || message.type == CANCEL_ACK)) {
            if (retryMessage && ((message.type == RELEASE_ACK && retryMessage->type == RELEASE) ||
                                 (message.type == CANCEL_ACK && retryMessage->type == CANCEL)))
                stopRetry();
            return;
        }
        if (reliableDocking && message.type == QUEUED && state == REQUESTED) {
            stopRetry();
            return;
        }
        if (message.type == GRANT && state == REQUESTED && message.berth != message.approach) {
            if (reliableDocking)
                stopRetry();
            berth = message.berth;
            approach = message.approach;
            grantAccepted = true;
            if (reliableDocking)
                sendDockMessage(GRANT_ACK, token, deadline);
            if (missionWaypoint && energyAware) {
                auto available = storage->getResidualEnergyCapacity().get();
                if (isDown() || state != REQUESTED)
                    return;
                if (!canAfford(available, dockApproachEnergy(approach, berth), energyReserve)) {
                    cancelDockForEnergy();
                    return;
                }
            }
            if (!isDown() && state == REQUESTED)
                moveTo(APPROACHING, approach);
        }
        else if (reliableDocking && message.type == GRANT && grantAccepted &&
                 message.berth == berth && message.approach == approach)
            sendDockMessage(GRANT_ACK, token, deadline);
        else if (message.type == CONFIRMATION && state == AWAITING_CONFIRMATION) {
            if (reliableDocking)
                stopRetry();
            auto departureDuration = clearanceDuration();
            if (simTime() + departureDuration >= deadline) {
                leaseExpired();
                return;
            }
            auto duration = chargeDuration;
            if (adaptiveCharging)
                duration = selectChargeDuration(deadline - simTime() - departureDuration - SimTime::fromRaw(1), message.chargeLimit);
            else if (message.chargeLimit)
                duration = std::min(duration, *message.chargeLimit);
            if (operationalState != OPERATING || state != AWAITING_CONFIRMATION)
                return;
            if (simTime() + duration + departureDuration >= deadline) {
                leaseExpired();
                return;
            }
            if (duration == SIMTIME_ZERO) {
                departAfterCharging();
                return;
            }
            setState(CHARGING);
            if (operationalState != OPERATING || state != CHARGING)
                return;
            setCharging(true);
            if (operationalState == OPERATING && state == CHARGING)
                scheduleAfter(duration, stepTimer);
        }
    }

    void completeDocking()
    {
        sendReliable(RELEASE, token, deadline);
        cancelEvent(leaseTimer);
        setState(COMPLETE);
        if (missionWaypoint)
            decideMission(false);
    }

    void advance()
    {
        auto previous = state;
        setVehiclePower(false);
        if (operationalState != OPERATING || state != previous)
            return;
        switch (state) {
            case APPROACHING:
                moveTo(ALIGNING, berth);
                break;
            case ALIGNING:
                setState(AWAITING_CONFIRMATION);
                sendReliable(ARRIVAL, token, deadline, mobility->getCurrentPosition());
                break;
            case CHARGING:
                setCharging(false);
                departAfterCharging();
                break;
            case DEPARTING:
                if (departureWaypoint && *departureWaypoint != approach)
                    moveTo(CLEARING, *departureWaypoint);
                else
                    completeDocking();
                break;
            case CLEARING:
                completeDocking();
                break;
            case MISSION_OUTBOUND:
                moveTo(MISSION_RETURN, *missionReturnWaypoint);
                break;
            case MISSION_RETURN:
                setState(MISSION_COMPLETE);
                break;
            default:
                throw cRuntimeError("Unexpected dock maneuver completion");
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == stepTimer)
            advance();
        else
            DockingPeerApp::handleMessageWhenUp(message);
    }

    virtual void leaseExpired() override
    {
        haltManeuver();
        if (operationalState == OPERATING)
            setState(TIMED_OUT);
    }

    void haltManeuver()
    {
        cancelEvent(stepTimer);
        setCharging(false);
        setVehiclePower(false);
        DockingPeerApp::stopControl();
    }

    virtual void stopControl() override
    {
        haltManeuver();
        setVehiclePower(false, false);
        if (state != IDLE)
            setState(IDLE);
    }

  public:
    virtual ~CooperativeDockingVehicleApp() { cancelAndDelete(stepTimer); }
    virtual power::IEnergySink *getEnergySink() const override { return energySink; }
    virtual power::W getPowerGeneration() const override { return generatedPower; }
    virtual power::IEnergySource *getEnergySource() const override { return energySource; }
    virtual power::W getPowerConsumption() const override { return consumedPower; }
};

Define_Module(CooperativeDockingVehicleApp);

class CooperativePositionProbe : public cSimpleModule
{
  protected:
    IMobility *first = nullptr;
    IMobility *second = nullptr;
    cMessage *timer = nullptr;
    simtime_t interval;
    simsignal_t firstX, firstY, secondX, secondY, separation;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override
    {
        if (stage == INITSTAGE_LOCAL) {
            first = check_and_cast<IMobility *>(getModuleByPath(par("firstMobility").stringValue()));
            second = check_and_cast<IMobility *>(getModuleByPath(par("secondMobility").stringValue()));
            interval = par("sampleInterval");
            if (interval <= SIMTIME_ZERO || first == second)
                throw cRuntimeError("Expected distinct vehicles and positive sample interval");
            timer = new cMessage("sample positions");
            firstX = registerSignal("firstX");
            firstY = registerSignal("firstY");
            secondX = registerSignal("secondX");
            secondY = registerSignal("secondY");
            separation = registerSignal("separation");
        }
        else if (stage == INITSTAGE_LAST)
            scheduleAt(simTime(), timer);
    }

    virtual void handleMessage(cMessage *msg) override
    {
        ASSERT(msg == timer);
        auto a = first->getCurrentPosition();
        auto b = second->getCurrentPosition();
        emit(firstX, a.x);
        emit(firstY, a.y);
        emit(secondX, b.x);
        emit(secondY, b.y);
        emit(separation, a.distance(b));
        scheduleAfter(interval, timer);
    }

  public:
    virtual ~CooperativePositionProbe() { cancelAndDelete(timer); }
};

Define_Module(CooperativePositionProbe);

} // namespace inet
