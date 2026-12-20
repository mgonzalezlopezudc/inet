// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/mobility/single/CooperativeWaypointMobility.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/power/contract/IEpEnergyStorage.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

class CooperativeFleetTaskApp : public UdpBasicApp
{
  protected:
    static constexpr int TASKS = 3;
    static constexpr uint64_t INFEASIBLE = UINT64_MAX;
    static constexpr uint64_t MAX_COST = 1000000000000ULL;
    using Costs = std::array<uint64_t, TASKS>;
    CooperativeWaypointMobility *mobility = nullptr;
    power::IEpEnergyStorage *storage = nullptr;
    std::array<Coord, TASKS> targets;
    std::vector<L3Address> roster;
    std::vector<std::optional<Costs>> rows;
    int rank = -1;
    double budget = -1;
    double energyPerMetre = 0, energyReserve = 0;
    simtime_t epoch, period, slot, deadline;
    uint32_t round = 0;
    std::optional<uint32_t> lastRound;
    cMessage *bidTimer = nullptr, *decisionTimer = nullptr;
    simsignal_t selectedSignal, bidSignal, xSignal, ySignal, zSignal;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage != INITSTAGE_LOCAL)
            return;
        mobility = check_and_cast<CooperativeWaypointMobility *>(getContainingNode(this)->getSubmodule("mobility"));
        budget = par("travelBudget").doubleValue();
        energyPerMetre = par("energyPerMetre").doubleValue();
        energyReserve = par("energyReserve").doubleValue();
        epoch = par("epoch"); period = par("roundPeriod"); slot = par("slotDuration"); deadline = par("decisionOffset");
        auto names = cStringTokenizer(par("roster").stringValue()).asVector();
        if (names.size() < 3 || names.size() > 6 || !std::isfinite(budget) ||
            !std::isfinite(energyPerMetre) || energyPerMetre <= 0 || !std::isfinite(energyReserve) || energyReserve < 0 ||
            epoch < SIMTIME_ZERO || period <= SIMTIME_ZERO || slot < SIMTIME_ZERO ||
            deadline <= slot * (names.size() - 1) || deadline >= period || localPort <= 0 || localPort > 65535 ||
            localPort != destPort || stopTime >= CLOCKTIME_ZERO ||
            !par("clockModule").stdstringValue().empty())
            throw cRuntimeError("Invalid fleet roster, budget, ports or timing");
        rows.resize(names.size());
        for (int i = 0; i < TASKS; ++i) {
            auto values = check_and_cast<cValueArray *>(par((std::string("task") + std::to_string(i)).c_str()).objectValue());
            if (values->size() != 3)
                throw cRuntimeError("Task must have three coordinates");
            targets[i] = Coord(values->get(0).doubleValue(), values->get(1).doubleValue(), values->get(2).doubleValue());
            if (!std::isfinite(targets[i].x) || !std::isfinite(targets[i].y) || !std::isfinite(targets[i].z))
                throw cRuntimeError("Task coordinates must be finite");
            for (int j = 0; j < i; ++j)
                if (targets[i] == targets[j])
                    throw cRuntimeError("Tasks must have distinct positions");
        }
        bidTimer = new cMessage("fleet bid");
        decisionTimer = new cMessage("fleet decision");
        decisionTimer->setSchedulingPriority(1);
        selectedSignal = registerSignal("taskSelected");
        bidSignal = registerSignal("bidReceived");
        xSignal = registerSignal("roundX");
        ySignal = registerSignal("roundY");
        zSignal = registerSignal("roundZ");
    }

    virtual void handleStartOperation(LifecycleOperation *operation) override
    {
        auto now = simTime();
        auto next = epoch;
        if (now > epoch) {
            auto elapsed = (now - epoch).raw();
            next += period * (elapsed / period.raw() + (elapsed % period.raw() != 0));
        }
        if (lastRound && next == epoch + period * *lastRound)
            next += period;
        startTime = computeClockTimeFromSimTime(next);
        UdpBasicApp::handleStartOperation(operation);
    }

    virtual void processStart() override
    {
        roster.clear();
        for (const auto& name : cStringTokenizer(par("roster").stringValue()).asVector()) {
            auto address = L3AddressResolver().resolve(name.c_str());
            if (address.isUnspecified() || std::find(roster.begin(), roster.end(), address) != roster.end())
                throw cRuntimeError("Fleet roster addresses must be distinct and resolvable");
            roster.push_back(address);
        }
        auto ownAddress = L3AddressResolver().addressOf(getContainingNode(this));
        auto own = std::find(roster.begin(), roster.end(), ownAddress);
        if (own == roster.end())
            throw cRuntimeError("Fleet roster does not identify this node");
        rank = own - roster.begin();
        auto path = par("energyStorageModule").stringValue();
        storage = *path ? check_and_cast<power::IEpEnergyStorage *>(getModuleByPath(path)) : nullptr;
        destAddresses.clear(); destAddressStr.clear();
        UdpBasicApp::processStart();
    }

    virtual void sendPacket() override
    {
        auto elapsed = (simTime() - epoch).raw();
        if (elapsed < 0 || elapsed % period.raw() || elapsed / period.raw() > UINT32_MAX || decisionTimer->isScheduled())
            throw cRuntimeError("Fleet round outside synchronized schedule");
        round = elapsed / period.raw();
        lastRound = round;
        mobility->hold();
        auto position = mobility->getCurrentPosition();
        emit(xSignal, position.x); emit(ySignal, position.y); emit(zSignal, position.z);
        for (auto& row : rows) row.reset();
        Costs costs;
        double availableEnergy = storage ? storage->getResidualEnergyCapacity().get() - energyReserve : 0;
        if (storage && !std::isfinite(availableEnergy))
            throw cRuntimeError("Fleet energy storage returned nonfinite capacity");
        for (int i = 0; i < TASKS; ++i) {
            double distance = position.distance(targets[i]);
            if (!std::isfinite(distance) || distance * 1000 > MAX_COST)
                throw cRuntimeError("Fleet travel distance outside supported range");
            costs[i] = (budget >= 0 && distance > budget) || (storage && distance * energyPerMetre > availableEnergy)
                           ? INFEASIBLE : std::llround(distance * 1000);
        }
        rows[rank] = costs;
        scheduleAfter(slot * rank, bidTimer);
        scheduleAfter(deadline, decisionTimer);
    }

    void sendBid()
    {
        MemoryOutputStream stream;
        stream.writeUint32Be(round);
        stream.writeByte(rank);
        for (auto cost : *rows[rank]) stream.writeUint64Be(cost);
        auto packet = new Packet("fleetBid", makeShared<BytesChunk>(stream.getData()));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, chooseDestAddr(), destPort);
        numSent++;
    }

    void decide()
    {
        int selected = -1;
        if (std::all_of(rows.begin(), rows.end(), [](const auto& row) { return row.has_value(); })) {
            int bestCount = -1;
            uint64_t bestCost = UINT64_MAX;
            std::vector<int> candidate(rows.size(), -1), best;
            std::function<void(int, int, int, uint64_t)> search = [&](int vehicle, int mask, int count, uint64_t cost) {
                if (vehicle == (int)rows.size()) {
                    if (count > bestCount || (count == bestCount && cost < bestCost)) {
                        bestCount = count; bestCost = cost; best = candidate;
                    }
                    return;
                }
                for (int task = 0; task < TASKS; ++task) {
                    auto value = (*rows[vehicle])[task];
                    if (!(mask & (1 << task)) && value != INFEASIBLE) {
                        candidate[vehicle] = task;
                        search(vehicle + 1, mask | (1 << task), count + 1, cost + value);
                    }
                }
                candidate[vehicle] = -1;
                search(vehicle + 1, mask, count, cost);
            };
            search(0, 0, 0, 0);
            selected = best[rank];
            if (selected >= 0) mobility->moveTo(targets[selected]);
        }
        emit(selectedSignal, (intval_t)selected);
    }

    virtual void processPacket(Packet *packet) override
    {
        if (!packet->hasBitError() && packet->getDataLength() == B(29) && decisionTimer->isScheduled() &&
            simTime() < decisionTimer->getArrivalTime() && packet->findTag<L3AddressInd>() && packet->findTag<L4PortInd>()) {
            MemoryInputStream stream(packet->peekDataAsBytes()->getBytes());
            auto receivedRound = stream.readUint32Be();
            auto sender = stream.readByte();
            Costs costs;
            bool valid = true;
            for (auto& cost : costs) { cost = stream.readUint64Be(); valid &= cost == INFEASIBLE || cost <= MAX_COST; }
            if (sender < roster.size() && sender != rank && receivedRound == round && valid && !rows[sender] &&
                packet->getTag<L3AddressInd>()->getSrcAddress() == roster[sender] &&
                packet->getTag<L4PortInd>()->getSrcPort() == destPort) {
                rows[sender] = costs;
                emit(bidSignal, (intval_t)sender);
            }
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == bidTimer) sendBid();
        else if (msg == decisionTimer) decide();
        else UdpBasicApp::handleMessageWhenUp(msg);
    }
    void hold() { cancelEvent(bidTimer); cancelEvent(decisionTimer); mobility->hold(); }
    virtual void processStop() override { hold(); UdpBasicApp::processStop(); }
    virtual void handleStopOperation(LifecycleOperation *op) override { hold(); UdpBasicApp::handleStopOperation(op); }
    virtual void handleCrashOperation(LifecycleOperation *op) override { hold(); UdpBasicApp::handleCrashOperation(op); }
  public:
    virtual ~CooperativeFleetTaskApp() { cancelAndDelete(bidTimer); cancelAndDelete(decisionTimer); }
};

Define_Module(CooperativeFleetTaskApp);

} // namespace inet
