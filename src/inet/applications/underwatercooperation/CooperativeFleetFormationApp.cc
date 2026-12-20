// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <vector>

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/single/CooperativeWaypointMobility.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

class CooperativeFleetFormationApp : public UdpBasicApp
{
  protected:
    CooperativeWaypointMobility *mobility = nullptr;
    std::vector<L3Address> roster;
    std::vector<Coord> offsets;
    std::vector<std::optional<Coord>> heartbeats;
    std::vector<int> votes;
    Coord objective;
    double stepDistance = 0;
    int rank = -1;
    uint32_t round = 0;
    bool hasRound = false;
    simtime_t epoch, period, slot, votePhase, decisionOffset;
    cMessage *heartbeatTimer = nullptr, *voteTimer = nullptr, *decisionTimer = nullptr;
    simsignal_t roundSignal, heartbeatSignal, voteSentSignal, voteReceivedSignal, leaderSignal, xSignal, ySignal, zSignal, positionX, positionY, positionZ;

    static double readDouble(MemoryInputStream& stream)
    {
        uint64_t bits = stream.readUint64Be();
        double value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    static void writeDouble(MemoryOutputStream& stream, double value)
    {
        uint64_t bits;
        static_assert(sizeof(bits) == sizeof(value) && std::numeric_limits<double>::is_iec559);
        std::memcpy(&bits, &value, sizeof(bits));
        stream.writeUint64Be(bits);
    }
    Coord coordinate(cValueArray *values, int index)
    {
        Coord result(values->get(index).doubleValue(), values->get(index + 1).doubleValue(), values->get(index + 2).doubleValue());
        if (!std::isfinite(result.x) || !std::isfinite(result.y) || !std::isfinite(result.z))
            throw cRuntimeError("Expected finite Cartesian coordinates");
        return result;
    }
    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage != INITSTAGE_LOCAL)
            return;
        mobility = check_and_cast<CooperativeWaypointMobility *>(getContainingNode(this)->getSubmodule("mobility"));
        auto names = cStringTokenizer(par("roster").stringValue()).asVector();
        epoch = par("epoch");
        period = par("roundPeriod");
        slot = par("slotDuration");
        votePhase = par("votePhase");
        decisionOffset = par("decisionOffset");
        stepDistance = par("stepDistance");
        auto values = check_and_cast<cValueArray *>(par("offsets").objectValue());
        auto target = check_and_cast<cValueArray *>(par("objective").objectValue());
        if (names.size() < 3 || names.size() > 255 ||
            values->size() != names.size() * 3 || target->size() != 3 || epoch < SIMTIME_ZERO ||
            slot <= SIMTIME_ZERO || period <= SIMTIME_ZERO || votePhase < slot * names.size() ||
            decisionOffset < votePhase + slot * names.size() || decisionOffset >= period ||
            !std::isfinite(stepDistance) || stepDistance <= 0 || localPort <= 0 || destPort != localPort ||
            localPort > 65535 || !par("clockModule").stdstringValue().empty() ||
            simtime_t(par("sendInterval")) != period || stopTime >= CLOCKTIME_ZERO ||
            par("destAddresses").stdstringValue() != "255.255.255.255")
            throw cRuntimeError("Invalid formation roster, timing, coordinates or ports");
        for (size_t i = 0; i < names.size(); i++) {
            auto offset = coordinate(values, i * 3);
            if (std::find(offsets.begin(), offsets.end(), offset) != offsets.end())
                throw cRuntimeError("Formation offsets must be distinct");
            offsets.push_back(offset);
        }
        objective = coordinate(target, 0);
        heartbeats.resize(names.size());
        votes.resize(names.size(), -1);
        heartbeatTimer = new cMessage("formation heartbeat");
        voteTimer = new cMessage("formation vote");
        decisionTimer = new cMessage("formation decision");
        roundSignal = registerSignal("roundStarted");
        heartbeatSignal = registerSignal("heartbeatReceived");
        voteSentSignal = registerSignal("voteSent");
        voteReceivedSignal = registerSignal("voteReceived");
        leaderSignal = registerSignal("leaderSelected");
        xSignal = registerSignal("commandedX");
        ySignal = registerSignal("commandedY");
        zSignal = registerSignal("commandedZ");
        positionX = registerSignal("positionX");
        positionY = registerSignal("positionY");
        positionZ = registerSignal("positionZ");
    }
    virtual void handleStartOperation(LifecycleOperation *operation) override
    {
        auto now = simTime();
        auto next = epoch;
        if (now > epoch) {
            auto elapsed = (now - epoch).raw();
            next += period * (elapsed / period.raw() + (elapsed % period.raw() != 0));
        }
        if (hasRound && next <= epoch + period * round)
            next = epoch + period * (round + 1LL);
        startTime = computeClockTimeFromSimTime(next);
        UdpBasicApp::handleStartOperation(operation);
    }
    virtual void processStart() override
    {
        roster.clear();
        destAddresses.clear();
        destAddressStr.clear();
        for (const auto& name : cStringTokenizer(par("roster").stringValue()).asVector()) {
            auto address = L3AddressResolver().resolve(name.c_str());
            if (address.isUnspecified() || std::find(roster.begin(), roster.end(), address) != roster.end())
                throw cRuntimeError("Formation roster addresses must resolve uniquely");
            roster.push_back(address);
        }
        auto ownAddress = L3AddressResolver().addressOf(getContainingNode(this));
        auto ownEntry = std::find(roster.begin(), roster.end(), ownAddress);
        if (ownEntry == roster.end())
            throw cRuntimeError("Local address is missing from formation roster");
        rank = ownEntry - roster.begin();
        UdpBasicApp::processStart();
    }
    virtual void sendPacket() override
    {
        auto elapsed = (simTime() - epoch).raw();
        if (elapsed < 0 || elapsed % period.raw() || elapsed / period.raw() > UINT32_MAX)
            throw cRuntimeError("Formation round outside synchronized schedule");
        round = elapsed / period.raw();
        hasRound = true;
        mobility->hold();
        std::fill(heartbeats.begin(), heartbeats.end(), std::nullopt);
        std::fill(votes.begin(), votes.end(), -1);
        heartbeats[rank] = mobility->getCurrentPosition();
        emit(positionX, heartbeats[rank]->x);
        emit(positionY, heartbeats[rank]->y);
        emit(positionZ, heartbeats[rank]->z);
        emit(roundSignal, (intval_t)round);
        scheduleAt(simTime() + slot * rank, heartbeatTimer);
        scheduleAt(simTime() + votePhase + slot * rank, voteTimer);
        scheduleAt(simTime() + decisionOffset, decisionTimer);
    }
    void broadcast(const char *name, const MemoryOutputStream& stream)
    {
        auto packet = new Packet(name, makeShared<BytesChunk>(stream.getData()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, chooseDestAddr(), destPort);
        numSent++;
    }
    void sendHeartbeat()
    {
        MemoryOutputStream stream;
        stream.writeByte(1);
        stream.writeUint32Be(round);
        stream.writeByte(rank);
        auto pos = *heartbeats[rank];
        for (auto v : {pos.x, pos.y, pos.z})
            writeDouble(stream, v);
        broadcast("formationHeartbeat", stream);
    }
    void sendVote()
    {
        int candidate = 0;
        while (!heartbeats[candidate])
            candidate++;
        votes[rank] = candidate;
        emit(voteSentSignal, (intval_t)candidate);
        MemoryOutputStream stream;
        stream.writeByte(2);
        stream.writeUint32Be(round);
        stream.writeByte(rank);
        stream.writeByte(candidate);
        broadcast("formationVote", stream);
    }
    void decide()
    {
        int leader = -1;
        for (size_t i = 0; i < roster.size(); i++)
            if (heartbeats[i] && std::count(votes.begin(), votes.end(), i) > (int)roster.size() / 2)
                leader = i;
        emit(leaderSignal, (intval_t)leader);
        if (leader < 0)
            return;
        auto position = *heartbeats[leader];
        auto delta = objective - position;
        auto distance = delta.length();
        if (!std::isfinite(distance))
            throw cRuntimeError("Formation objective distance is not finite");
        if (distance > 0)
            position += delta * (std::min(stepDistance, distance) / distance);
        auto target = position + offsets[rank] - offsets[leader];
        if (!std::isfinite(target.x) || !std::isfinite(target.y) || !std::isfinite(target.z))
            throw cRuntimeError("Formation target is not finite");
        emit(xSignal, target.x);
        emit(ySignal, target.y);
        emit(zSignal, target.z);
        mobility->moveTo(target);
    }
    virtual void processPacket(Packet *packet) override
    {
        auto length = packet->getDataLength();
        if (!packet->hasBitError() && (length == B(30) || length == B(7)) && decisionTimer->isScheduled() &&
            simTime() < decisionTimer->getArrivalTime() && packet->findTag<L3AddressInd>() && packet->findTag<L4PortInd>()) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto type = stream.readByte();
            auto receivedRound = stream.readUint32Be();
            auto sender = stream.readByte();
            if (sender < roster.size() && sender != rank && receivedRound == round &&
                packet->getTag<L3AddressInd>()->getSrcAddress() == roster[sender] &&
                packet->getTag<L4PortInd>()->getSrcPort() == destPort) {
                auto start = epoch + period * round;
                if (type == 1 && length == B(30) && simTime() < start + votePhase && !heartbeats[sender]) {
                    auto x = readDouble(stream);
                    auto y = readDouble(stream);
                    auto z = readDouble(stream);
                    Coord position(x, y, z);
                    if (std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z)) {
                        heartbeats[sender] = position;
                        emit(heartbeatSignal, (intval_t)sender);
                    }
                }
                else if (type == 2 && length == B(7) && simTime() >= start + votePhase && votes[sender] == -1) {
                    auto candidate = stream.readByte();
                    if (candidate < roster.size()) {
                        votes[sender] = candidate;
                        emit(voteReceivedSignal, (intval_t)sender);
                    }
                }
            }
        }
        UdpBasicApp::processPacket(packet);
    }
    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == heartbeatTimer) sendHeartbeat();
        else if (msg == voteTimer) sendVote();
        else if (msg == decisionTimer) decide();
        else UdpBasicApp::handleMessageWhenUp(msg);
    }
    void stopControl() { cancelEvent(heartbeatTimer); cancelEvent(voteTimer); cancelEvent(decisionTimer); mobility->hold(); }
    virtual void processStop() override { stopControl(); UdpBasicApp::processStop(); }
    virtual void handleStopOperation(LifecycleOperation *op) override { stopControl(); UdpBasicApp::handleStopOperation(op); }
    virtual void handleCrashOperation(LifecycleOperation *op) override { stopControl(); UdpBasicApp::handleCrashOperation(op); }
  public:
    virtual ~CooperativeFleetFormationApp() { cancelAndDelete(heartbeatTimer); cancelAndDelete(voteTimer); cancelAndDelete(decisionTimer); }
};

Define_Module(CooperativeFleetFormationApp);

} // namespace inet
