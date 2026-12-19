// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/single/CooperativeWaypointMobility.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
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
