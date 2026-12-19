// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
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
#include "inet/power/contract/IEpEnergySink.h"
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

    void sendBytes(const char *name, const MemoryOutputStream& stream)
    {
        if (destAddresses.at(0).isUnspecified())
            throw cRuntimeError("Peer address could not be resolved");
        auto packet = new Packet(name, makeShared<BytesChunk>(stream.getData()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, destAddresses.at(0), destPort);
        numSent++;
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

// All messages use one fixed layout: type, request timestamp, lease deadline,
// and two Cartesian positions (used by the grant and arrival report).
class DockingPeerApp : public CooperativePeerApp
{
  protected:
    enum MessageType { REQUEST = 1, GRANT, ARRIVAL, CONFIRMATION, RELEASE };
    struct DockMessage {
        int type;
        simtime_t token;
        simtime_t deadline;
        Coord berth;
        Coord approach;
    };
    cMessage *leaseTimer = nullptr;
    simsignal_t stateSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        CooperativePeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            leaseTimer = new cMessage("dock lease expiry");
            leaseTimer->setSchedulingPriority(-1);
            stateSignal = registerSignal("dockState");
        }
    }

    void sendDockMessage(MessageType type, simtime_t token, simtime_t deadline,
                         const Coord& berth = Coord::ZERO, const Coord& approach = Coord::ZERO)
    {
        MemoryOutputStream stream;
        stream.writeByte(type);
        stream.writeUint64Be(token.raw());
        stream.writeUint64Be(deadline.raw());
        for (double value : {berth.x, berth.y, berth.z, approach.x, approach.y, approach.z})
            writeDouble(stream, value);
        sendBytes("dockMessage", stream);
    }

    virtual void receiveDockMessage(const DockMessage& message) = 0;
    virtual void leaseExpired() = 0;

    virtual void processPacket(Packet *packet) override
    {
        if (fromPeer(packet) && packet->getDataLength() == B(65)) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto type = stream.readByte();
            auto token = stream.readUint64Be();
            auto deadline = stream.readUint64Be();
            std::array<double, 6> coordinates;
            for (auto& value : coordinates)
                value = readDouble(stream);
            if (type >= REQUEST && type <= RELEASE &&
                token <= static_cast<uint64_t>(simTime().raw()) &&
                deadline <= static_cast<uint64_t>(SimTime::getMaxTime().raw()) &&
                deadline > static_cast<uint64_t>(simTime().raw()) &&
                std::all_of(coordinates.begin(), coordinates.end(), [](double v) { return std::isfinite(v); }))
                receiveDockMessage({type, SimTime::fromRaw(token), SimTime::fromRaw(deadline),
                    Coord(coordinates[0], coordinates[1], coordinates[2]),
                    Coord(coordinates[3], coordinates[4], coordinates[5])});
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message == leaseTimer)
            leaseExpired();
        else
            CooperativePeerApp::handleMessageWhenUp(message);
    }

    virtual void stopControl() override
    {
        cancelEvent(leaseTimer);
        CooperativePeerApp::stopControl();
    }

  public:
    virtual ~DockingPeerApp() { cancelAndDelete(leaseTimer); }
};

} // namespace

class CooperativeDockApp : public DockingPeerApp
{
  protected:
    enum State { AVAILABLE, RESERVED, OCCUPIED };
    State state = AVAILABLE;
    Coord approachOffset;
    Coord berth;
    simtime_t maxLease, deadline;
    std::optional<simtime_t> lastToken;
    double tolerance;

    virtual void initialize(int stage) override
    {
        DockingPeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            approachOffset = readPosition(par("approachOffset"));
            maxLease = par("maxLease");
            tolerance = par("arrivalTolerance");
            if (maxLease <= SIMTIME_ZERO || !std::isfinite(tolerance) || tolerance <= 0 ||
                approachOffset.length() <= tolerance)
                throw cRuntimeError("Invalid dock geometry or lease");
        }
    }

    void setState(State value)
    {
        state = value;
        emit(stateSignal, static_cast<intval_t>(state));
    }

    virtual void sendPacket() override {} // Respond to requests only.

    virtual void receiveDockMessage(const DockMessage& message) override
    {
        if (message.type == REQUEST && state == AVAILABLE &&
            (!lastToken || message.token > *lastToken) && message.deadline - message.token <= maxLease) {
            lastToken = message.token;
            deadline = message.deadline;
            berth = mobility->getCurrentPosition();
            setState(RESERVED);
            scheduleAt(deadline, leaseTimer);
            sendDockMessage(GRANT, *lastToken, deadline, berth, berth + approachOffset);
        }
        else if (lastToken && message.token == *lastToken && message.deadline == deadline) {
            if (state == RESERVED && message.type == ARRIVAL && message.berth.distance(berth) <= tolerance) {
                setState(OCCUPIED);
                sendDockMessage(CONFIRMATION, *lastToken, deadline);
            }
            else if (state == OCCUPIED && message.type == RELEASE) {
                cancelEvent(leaseTimer);
                setState(AVAILABLE);
            }
        }
    }

    virtual void leaseExpired() override { setState(AVAILABLE); }

    virtual void stopControl() override
    {
        if (state != AVAILABLE)
            setState(AVAILABLE);
        DockingPeerApp::stopControl();
    }
};

Define_Module(CooperativeDockApp);

class CooperativeDockingVehicleApp : public DockingPeerApp, public power::IEpEnergyGenerator
{
  protected:
    enum State { IDLE, REQUESTED, APPROACHING, ALIGNING, AWAITING_CONFIRMATION, CHARGING, DEPARTING, COMPLETE, TIMED_OUT };
    State state = IDLE;
    simtime_t leaseDuration, chargeDuration, token, deadline;
    Coord berth, approach;
    bool retryAfterTimeout;
    cMessage *stepTimer = nullptr;
    power::IEpEnergySink *energySink = nullptr;
    power::W chargingPower = power::W(0);
    power::W generatedPower = power::W(0);

    virtual void initialize(int stage) override
    {
        DockingPeerApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            leaseDuration = par("leaseDuration");
            chargeDuration = par("chargeDuration");
            retryAfterTimeout = par("retryAfterTimeout");
            chargingPower = power::W(par("chargingPower"));
            energySink = getModuleFromPar<power::IEpEnergySink>(par("energySinkModule"), this);
            if (leaseDuration <= SIMTIME_ZERO || chargeDuration <= SIMTIME_ZERO || chargeDuration >= leaseDuration ||
                !std::isfinite(chargingPower.get()) || chargingPower <= power::W(0))
                throw cRuntimeError("Invalid docking charge or lease configuration");
            stepTimer = new cMessage("dock maneuver completion");
        }
        else if (stage == INITSTAGE_POWER)
            energySink->addEnergyGenerator(this);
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

    virtual void sendPacket() override
    {
        if (state == IDLE || (state == TIMED_OUT && retryAfterTimeout && simTime() >= deadline)) {
            token = simTime();
            deadline = token + leaseDuration;
            setState(REQUESTED);
            scheduleAt(deadline, leaseTimer);
            sendDockMessage(REQUEST, token, deadline);
        }
    }

    simtime_t travelDuration(const Coord& destination) const
    {
        auto distance = mobility->getCurrentPosition().distance(destination);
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
        auto duration = travelDuration(destination);
        if (simTime() + duration >= deadline) {
            leaseExpired();
            return;
        }
        setState(next);
        mobility->moveTo(destination);
        scheduleAfter(duration, stepTimer);
    }

    virtual void receiveDockMessage(const DockMessage& message) override
    {
        if (message.token != token || message.deadline != deadline)
            return;
        if (message.type == GRANT && state == REQUESTED && message.berth != message.approach) {
            berth = message.berth;
            approach = message.approach;
            moveTo(APPROACHING, approach);
        }
        else if (message.type == CONFIRMATION && state == AWAITING_CONFIRMATION) {
            if (simTime() + chargeDuration + travelDuration(approach) >= deadline) {
                leaseExpired();
                return;
            }
            setState(CHARGING);
            setCharging(true);
            scheduleAfter(chargeDuration, stepTimer);
        }
    }

    void advance()
    {
        switch (state) {
            case APPROACHING:
                moveTo(ALIGNING, berth);
                break;
            case ALIGNING:
                setState(AWAITING_CONFIRMATION);
                sendDockMessage(ARRIVAL, token, deadline, mobility->getCurrentPosition());
                break;
            case CHARGING:
                setCharging(false);
                moveTo(DEPARTING, approach);
                break;
            case DEPARTING:
                sendDockMessage(RELEASE, token, deadline);
                cancelEvent(leaseTimer);
                setState(COMPLETE);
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
        setState(TIMED_OUT);
    }

    void haltManeuver()
    {
        cancelEvent(stepTimer);
        setCharging(false);
        DockingPeerApp::stopControl();
    }

    virtual void stopControl() override
    {
        haltManeuver();
        if (state != IDLE)
            setState(IDLE);
    }

  public:
    virtual ~CooperativeDockingVehicleApp() { cancelAndDelete(stepTimer); }
    virtual power::IEnergySink *getEnergySink() const override { return energySink; }
    virtual power::W getPowerGeneration() const override { return generatedPower; }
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
