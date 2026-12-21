// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_EQUIPMENTTESTSUPPORT_H
#define __INET_EQUIPMENTTESTSUPPORT_H

#include <memory>

#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/lifecycle/LifecycleController.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/linklayer/ais/AisMac.h"
#include "inet/linklayer/ais/AisFrameCodec.h"
#include "inet/linklayer/vdes/VdesSlotClock.h"
#include "inet/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "inet/linklayer/vdes/asm/AsmFrameCodec.h"
#include "inet/linklayer/vdes/asm/AsmMac.h"
#include "inet/linklayer/vdes/asm/AsmSocket.h"
#include "inet/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarNoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IBackgroundNoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/vdes/VdesModeReq_m.h"
#include "inet/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace asm_;

class EquipmentAsmApp : public cSimpleModule, public AsmSocket::Callback
{
  private:
    std::unique_ptr<AsmSocket> socket;
    std::vector<uint8_t> payload;

  protected:
    virtual void handleMessage(cMessage *message) override { socket->processMessage(message); }
    virtual void socketBound(AsmServiceResult result) override
    {
        ASSERT(result == ASM_SUCCESS);
        socket->scheduledBroadcast(0x1234, payload);
    }
    virtual void socketClosed() override {}
    virtual void broadcastReceived(const Packet&) override {}
    virtual void broadcastCompleted(uint64_t, AsmServiceResult result) override { outcomes.push_back(result); }

  public:
    std::vector<AsmServiceResult> outcomes;

    void submit(size_t size)
    {
        Enter_Method_Silent();
        payload.assign(size, uint8_t(size));
        socket = std::make_unique<AsmSocket>();
        socket->setOutputGate(gate("socketOut"));
        socket->setCallback(this);
        socket->bind();
    }
};

Define_Module(EquipmentAsmApp);

class EquipmentProbe : public cSimpleModule, public cListener, public LifecycleController, public ais::IAisTransmissionCoordinator
{
  private:
    struct Burst
    {
        std::string node;
        std::string name;
        simtime_t start;
        simtime_t end;
    };

    VdesTransmissionCoordinator *coordinator = nullptr;
    ais::AisMac *firstMac = nullptr;
    ais::AisMac *peerMac = nullptr;
    AsmMac *firstAsm = nullptr;
    IRadioMedium *medium = nullptr;
    std::string scenario;
    std::vector<Burst> bursts;
    cMessage *step = nullptr;
    int stepIndex = 0;
    int lateConflicts = 0;
    int coSiteDrops = 0;
    int aisDenials = 0;
    int aisAdmissions = 0;
    simtime_t deniedAt;
    simtime_t lateStart;
    simtime_t recoveryStart;
    simtime_t localStart;
    int64_t continuationSlot = -1;
    simtime_t originalRfEnd;
    simtime_t migrationTarget;
    bool retirementSent = false;
    bool migrationRecovered = false;
    EquipmentAsmApp *asmApp = nullptr;
    int localService = 0;
    int peerService = 1;
    bool ideal = false;
    bool wantedBefore = false;

    Ptr<ais::AisBaseStationReport> makeAisReport(ais::AisMac *mac, int offset) const
    {
        auto msg = makeShared<ais::AisBaseStationReport>();
        msg->setMmsi(mac == firstMac ? 244001001 : 244001002);
        msg->setLongitude(2700000);
        msg->setLatitude(31200000);
        msg->setCommunicationState(offset);
        return msg;
    }

    void submitAis(ais::AisMac *mac, int offset = 0)
    {
        sendDirect(new Packet("Scripted AIS observation", makeAisReport(mac, offset)), mac->gate("scriptedIn"));
    }

    void submitExternalAsm(const Ptr<const Chunk>& frame)
    {
        auto packet = new Packet("Scripted external ASM", frame);
        packet->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(161950000));
        band->setBandwidth(Hz(16000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "externalAsmOut");
    }

    void submitExternalAsm()
    {
        auto msg = makeShared<AsmBroadcastMessage>();
        msg->setSourceId(244001003);
        submitExternalAsm(encodeAsmFrame(msg));
    }

    void checkAsmAdmission(simtime_t duration, bool expected)
    {
        const bool admitted = coordinator->admit(VdesTransmissionCoordinator::Service::ASM, simTime(), simTime() + duration);
        if (admitted != expected)
            throw cRuntimeError("Unexpected ASM admission at %s", simTime().str().c_str());
    }

    void checkMitdmaTier(int index)
    {
        const VdesSlotClock clock;
        using State = AsmMac::EquipmentSlotState;
        constexpr int64_t first = 90;
        if (index == 0) {
            if (par("announce").boolValue()) {
                auto message = makeShared<AsmMitdmaMessage>();
                message->setSessionId(7);
                message->setSourceId(244001003);
                message->setBlockCounter(2);
                message->setApplicationBitsArraySize(24);
                AsmMitdmaReservation next;
                next.increment = first - clock.slotAt(simTime());
                next.slots = 3;
                message->setReservations(0, next);
                submitExternalAsm(encodeAsmMitdmaFrame(1, message));
            }
            scheduleAt(clock.atSlot(first), step);
        }
        else if (index == 1) {
            if (!par("announce").boolValue()) {
                if (getParentModule()->par("isolateChannel").boolValue()) {
                    auto second = firstAsm->gate("receiveIn", 1)->getPathStartGate()->getOwnerModule();
                    check_and_cast<IRadio *>(second)->setRadioMode(IRadio::RADIO_MODE_OFF);
                }
                submitExternalAsm();
            }
            scheduleAt(simTime() + SimTime(1, SIMTIME_MS), step);
        }
        else {
            const auto start = clock.atSlot(first);
            const auto end = clock.atSlot(first + 1);
            if (par("announce").boolValue()) {
                for (auto slot = first; slot < first + 3; slot++) {
                    if (!firstAsm->isMitdmaExcluded(slot))
                        throw cRuntimeError("Missing MITDMA exclusion");
                    for (int channel = 0; channel < 2; channel++)
                        if (firstAsm->getEquipmentSlotState(channel, clock.atSlot(slot), clock.atSlot(slot + 1)) != State::UNAVAILABLE)
                            throw cRuntimeError("Reserved slot available on ASM channel %d", channel);
                }
                if (firstAsm->isMitdmaExcluded(first - 1) || firstAsm->isMitdmaExcluded(first + 3))
                    throw cRuntimeError("MITDMA exclusion extends beyond the reservation");
            }
            else {
                if (firstAsm->isMitdmaExcluded(first) || firstAsm->getEquipmentSlotState(0, start, end) != State::AVAILABLE ||
                    firstAsm->getEquipmentSlotState(1, start, end) != State::FREE)
                    throw cRuntimeError("Expected ordinary occupancy on the first ASM channel only");
                if (coordinator->getAsmCandidateTier(start, end, false) != 3)
                    throw cRuntimeError("Expected tier 3 on the free ASM channel");
            }
        }
    }

    void checkAisCandidate(int index)
    {
        using State = ais::AisMac::EquipmentSlotState;
        const auto variant = par("candidateVariant").intValue();
        const bool block = variant == 4 || variant == 5;
        const bool distant = variant == 1 || variant == 2 || variant == 5;
        const VdesSlotClock clock(firstMac->getParentModule()->par("utcEpochSeconds").intValue());
        const auto firstReport = clock.slotAt(SimTime(1.6));
        if (index == 0) {
            Ptr<const ais::AisMessage> payload;
            if (variant == 3) {
                auto report = makeShared<ais::AisClassAPositionReport>();
                report->setMessageId(3);
                report->setMmsi(244001002);
                report->setLongitude(2700000);
                report->setLatitude(31200000);
                report->setCommunicationState(8 << 4);
                payload = report;
            }
            else {
                auto report = makeAisReport(peerMac, variant == 2 || block ? 0 : 8);
                if (distant)
                    report->setLatitude(28800000);
                payload = report;
            }
            sendDirect(new Packet("Scripted AIS candidate", payload), peerMac->gate("scriptedIn"));
            scheduleAt(clock.atSlot(firstReport + 3), step);
        }
        else if (index == 1 && block) {
            auto message = makeShared<ais::AisDataLinkManagement>();
            message->setMmsi(244001002);
            message->setReservationsArraySize(1);
            ais::AisReservation reservation;
            reservation.offset = 8;
            reservation.slotCount = 1;
            reservation.timeoutMinutes = 1;
            message->setReservations(0, reservation);
            sendDirect(new Packet("Scripted AIS FATDMA block", message), peerMac->gate("scriptedIn"));
            scheduleAt(clock.atSlot(firstReport + 6), step);
        }
        else {
            const auto target = firstReport + (block ? 11 : 8);
            const auto state = variant == 2 ? State::FREE : variant == 3 || variant == 5 ? State::AVAILABLE : State::UNAVAILABLE;
            ASSERT(firstMac->getEquipmentSlotState(0, clock.atSlot(target), clock.atSlot(target + 1)) == state);
            ASSERT(coordinator->getAsmCandidateTier(clock.atSlot(target), clock.atSlot(target + 1), true) ==
                (state == State::FREE ? 1 : state == State::AVAILABLE ? 4 : 0));
            ASSERT(coordinator->getAsmCandidateTier(clock.atSlot(target + 1), clock.atSlot(target + 2), true) == 1);
            if (variant == 6) {
                const auto observer = getParentModule()->getSubmodule("distantObserver");
                const auto distantMac = check_and_cast<const ais::AisMac *>(observer->getSubmodule("aisMac"));
                ASSERT(distantMac->getEquipmentSlotState(0, clock.atSlot(target), clock.atSlot(target + 1)) == State::FREE);
            }
        }
    }

    void operateFirst(LifecycleOperation *operation)
    {
        std::map<std::string, std::string> parameters;
        operation->initialize(getParentModule()->getSubmodule("first"), parameters);
        initiateOperation(operation);
    }

    void exerciseAsmRestart(int index)
    {
        const auto crash = par("announce").boolValue();
        if (index == 0)
            asmApp->submit(72);
        else if (index == 1) {
            if (crash)
                operateFirst(new ModuleCrashOperation());
            else
                operateFirst(new ModuleStopOperation());
            scheduleAt(simTime() + SimTime(2, SIMTIME_MS), step);
        }
        else if (index == 2) {
            operateFirst(new ModuleStartOperation());
            scheduleAt(crash ? simTime() + SimTime(1, SIMTIME_MS) : simTime() + SimTime(1), step);
        }
        else if (index == 3) {
            if (crash) {
                ASSERT(simTime() < originalRfEnd);
                const bool admitted = coordinator->admitAis(simTime(), simTime() + SimTime(1, SIMTIME_MS));
                ASSERT(!admitted);
            }
            else
                ASSERT(asmApp->outcomes == std::vector<AsmServiceResult>{ASM_INTERRUPTED});
            recoveryStart = simTime() + SimTime(61);
            scheduleAt(recoveryStart, step);
        }
        else
            asmApp->submit(8);
    }

    void submitWanted()
    {
        if (peerService == 0)
            submitAis(peerMac);
        else if (peerService == 1)
            submitExternalAsm();
        else if (peerService == 2) {
            const auto body = makeShared<ter::VdeTerTbbStart>();
            body->setSourceId(244001003);
            body->setPayloadArraySize(1);
            body->setChunkLength(B(13));
            auto packet = new Packet("Scripted external TER", ter::encodeVdeTerFrame(11, body));
            packet->addTag<PacketProtocolTag>()->setProtocol(&ter::vdeTerProtocol);
            auto band = packet->addTag<SignalBandReq>();
            band->setCenterFrequency(Hz(157200000));
            band->setBandwidth(Hz(25000));
            packet->addTag<SignalPowerReq>()->setPower(W(12.5));
            send(packet, "externalAsmOut");
        }
        else {
            const auto body = makeShared<sat::VdeSatShortDownlink>();
            body->setSourceId(244001003);
            body->setShipId(244001001);
            body->setPayloadArraySize(1);
            body->setChunkLength(B(13));
            auto packet = new Packet("Scripted external SAT", sat::encodeVdeSatFrame(32, body));
            packet->addTag<PacketProtocolTag>()->setProtocol(&sat::vdeSatProtocol);
            packet->addTag<VdesModeReq>()->setLinkId(32);
            auto band = packet->addTag<SignalBandReq>();
            band->setCenterFrequency(Hz(161912500));
            band->setBandwidth(Hz(50000));
            packet->addTag<SignalPowerReq>()->setPower(W(12.5));
            send(packet, "externalAsmOut");
        }
    }

    bool hasBurst(const char *node, simtime_t first, simtime_t last, const char *name = "AIS VHF burst") const
    {
        return std::any_of(bursts.begin(), bursts.end(), [&](const Burst& burst) {
            return burst.node == node && burst.name == name && first <= burst.start && burst.start < last;
        });
    }

    void verifyNoise(const char *port, double expected) const
    {
        const auto node = getParentModule()->getSubmodule("first");
        const auto radio = check_and_cast<const IRadio *>(node->getSubmodule(port)->getSubmodule("receiver", 0));
        const auto position = Coord::ZERO;
        std::unique_ptr<const IListening> listening(radio->getReceiver()->createListening(radio,
            simTime(), simTime() + SimTime(1), position, position));
        std::unique_ptr<const INoise> noise(medium->getBackgroundNoise()->computeNoise(listening.get()));
        auto scalar = check_and_cast<const ScalarNoise *>(noise.get());
        const auto power = scalar->computeMaxPower(simTime(), simTime() + SimTime(1));
        ASSERT(std::abs(10 * std::log10(power.get() * 1000) - expected) < 0.02);
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        auto parent = getParentModule();
        scenario = par("scenario").stdstringValue();
        coordinator = check_and_cast<VdesTransmissionCoordinator *>(parent->getSubmodule("first")->getSubmodule("coordinator"));
        firstMac = check_and_cast<ais::AisMac *>(parent->getSubmodule("first")->getSubmodule("aisMac"));
        firstAsm = check_and_cast<AsmMac *>(parent->getSubmodule("first")->getSubmodule("asmMac"));
        peerMac = check_and_cast<ais::AisMac *>(parent->getSubmodule("peer")->getSubmodule("aisMac"));
        auto radioMedium = parent->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        coordinator->subscribe("latePriorityConflict", this);
        parent->getSubmodule("first")->subscribe("coSiteDrop", this);
        step = new cMessage("equipment fixture");
        if (scenario == "cositeMatrix") {
            localService = par("localService");
            peerService = par("peerService");
            ideal = par("ideal");
            wantedBefore = par("wantedBefore");
            if (localService != 3) {
                localStart = VdesSlotClock().atSlot(localService == 1 ? 20 : 12);
                scheduleAt(localStart + SimTime(wantedBefore ? -1 : localService == 0 ? 0 : 1, SIMTIME_MS), step);
            }
        }
        else if (scenario == "asmRestart") {
            asmApp = check_and_cast<EquipmentAsmApp *>(parent->getSubmodule("first")->getSubmodule("asmApp"));
            scheduleAt(SimTime(61), step);
        }
        else if (scenario == "migration") {
            migrationTarget = par("migrationTarget");
            if (par("announce").boolValue())
                scheduleAt(VdesSlotClock().atSlot(VdesSlotClock().slotAt(migrationTarget) - 1), step);
        }
        else if (scenario != "lateMitdma" && scenario != "recheckMitdma")
            scheduleAt(scenario == "priorityReversed" ? SimTime(1) : SimTime(1.6), step);
    }

    virtual void handleMessage(cMessage *) override
    {
        const auto index = stepIndex++;
        if (scenario == "candidate")
            checkAisCandidate(index);
        else if (scenario == "mitdmaTier")
            checkMitdmaTier(index);
        else if (scenario == "asmRestart")
            exerciseAsmRestart(index);
        else if (scenario == "migration") {
            // A fixture-controlled RF commitment models the case where ASM did not
            // know the Class A reservation before committing the burst.
            ASSERT(firstMac->hasEquipmentCommitment(migrationTarget, migrationTarget + SimTime(1, SIMTIME_MS)));
            checkAsmAdmission(getVdesPhyMode(3).getDuration(), true);
            auto message = makeShared<AsmMitdmaMessage>();
            message->setSessionId(7);
            message->setSourceId(244001001);
            message->setBlockCounter(1);
            message->setBlockId(1);
            message->setApplicationBitsArraySize(8);
            submitExternalAsm(encodeAsmMitdmaFrame(3, message));
        }
        else if (scenario == "recheckMitdma") {
            const VdesSlotClock clock;
            if (index == 0) {
                submitAis(peerMac, par("announce").boolValue() ? 1 : 0);
                // Run after normal radio delivery and before the ASM timer at priority 20.
                step->setSchedulingPriority(15);
                scheduleAt(clock.atSlot(continuationSlot), step);
            }
            else {
                using State = ais::AisMac::EquipmentSlotState;
                const auto start = clock.atSlot(continuationSlot);
                const auto end = clock.atSlot(continuationSlot + 1);
                ASSERT(firstMac->getEquipmentSlotState(0, start, end) ==
                    (par("announce").boolValue() ? State::UNAVAILABLE : State::FREE));
            }
        }
        else if (scenario == "priorityQueued" || scenario == "priorityReversed") {
            if (simTime() < SimTime(1.6))
                scheduleAt(SimTime(1.6), step);
            else
                submitAis(firstMac);
        }
        else if (scenario == "priority" || scenario == "late") {
            if (index == 0) {
                if (scenario == "late")
                    checkAsmAdmission(SimTime(0.06), true);
                submitAis(firstMac);
                scheduleAt(SimTime(1.61), step);
            }
            else if (index == 1) {
                checkAsmAdmission(SimTime(0.01), false);
                scheduleAt(SimTime(1.71), step);
            }
            else
                checkAsmAdmission(SimTime(0.01), true);
        }
        else if (scenario == "cosite") {
            if (index == 0) {
                submitAis(firstMac);
                scheduleAt(SimTime(1.601), step);
            }
            else if (index == 1) {
                submitExternalAsm();
                scheduleAt(SimTime(1.7), step);
            }
            else
                submitExternalAsm();
        }
        else if (scenario == "cositeMatrix") {
            const auto recovery = localStart + SimTime(localService == 3 || peerService == 3 ? 0.5 : 0.1);
            if (wantedBefore && simTime() < localStart) {
                submitWanted();
                scheduleAt(localService == 0 ? localStart : recovery, step);
            }
            else if (simTime() == localStart) {
                submitAis(firstMac);
                scheduleAt(wantedBefore ? recovery : localStart + SimTime(1, SIMTIME_MS), step);
            }
            else {
                submitWanted();
                if (simTime() < recovery)
                    scheduleAt(recovery, step);
            }
        }
        else if (scenario == "noise") {
            if (index == 0) {
                verifyNoise("asmRadio", -118.938);
                verifyNoise("radio", -117);
            }
            else {
                verifyNoise("radio", -117);
                verifyNoise("asmRadio", -118.938);
            }
            if ((index == 0) == par("announce").boolValue())
                submitAis(peerMac);
            else
                submitExternalAsm();
            if (index == 0)
                scheduleAt(SimTime(1.7), step);
        }
        else if (scenario == "restart") {
            if (index == 0) {
                submitAis(firstMac);
                scheduleAt(SimTime(1.612), step);
            }
            else if (index == 1) {
                checkAsmAdmission(SimTime(0.005), false);
                scheduleAt(SimTime(1.75), step);
            }
            else
                checkAsmAdmission(SimTime(0.005), true);
        }
        else if (scenario == "lateMitdma") {
            submitAis(firstMac);
            if (index == 0)
                scheduleAt(recoveryStart, step);
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == IRadioMedium::signalAddedSignal) {
            const auto tx = check_and_cast<const ITransmission *>(value);
            const auto radio = medium->getRadio(tx->getTransmitterRadioId());
            const auto node = findContainingNode(dynamic_cast<const cModule *>(radio));
            const auto packet = tx->getPacket();
            bursts.push_back({node == nullptr ? "" : node->getName(), packet->getName(),
                tx->getStartTime(), tx->getEndTime()});
            if ((scenario == "recheckMitdma" || scenario == "asmRestart") && continuationSlot == -1 && node && strcmp(node->getName(), "first") == 0 &&
                strcmp(packet->getName(), "ASM Message 1") == 0) {
                const auto frame = decodeAsmMitdmaFrame(*packet);
                ASSERT(frame && frame->getBlockCounter() > 1);
                const VdesSlotClock clock;
                continuationSlot = clock.slotAt(tx->getStartTime()) + frame->getReservations(0).increment;
                if (scenario == "recheckMitdma") {
                    const auto target = clock.atSlot(continuationSlot);
                    ASSERT(coordinator->getAsmCandidateTier(target, clock.atSlot(continuationSlot + 1), true) != 0);
                    const auto report = makeAisReport(peerMac, par("announce").boolValue() ? 1 : 0);
                    const auto duration = ais::aisBitTime(8) + ais::aisBitTime(ais::encodeAisFrame(report)->getChunkLength().get<b>());
                    const auto propagation = SimTime(200.0 / 299792458.0);
                    const auto sendTime = target - duration - propagation;
                    ASSERT(clock.slotAt(sendTime) == continuationSlot - 1);
                    scheduleAt(sendTime, step);
                }
                else {
                    originalRfEnd = tx->getEndTime();
                    scheduleAt((par("announce").boolValue() ? tx->getStartTime() : tx->getEndTime()) + SimTime(1, SIMTIME_MS), step);
                }
            }
            if (scenario == "recheckMitdma" && node && strcmp(node->getName(), "peer") == 0 &&
                strcmp(packet->getName(), "AIS VHF burst") == 0 && stepIndex == 1) {
                const auto port = firstMac->getParentModule()->getSubmodule("radio");
                const auto receiver = check_and_cast<const IRadio *>(port->getSubmodule("receiver", 0));
                ASSERT(medium->getArrival(receiver, tx)->getEndTime() == VdesSlotClock().atSlot(continuationSlot));
            }
            if (scenario == "migration" && strcmp(packet->getName(), "Scripted external ASM") == 0)
                originalRfEnd = tx->getEndTime();
            if (scenario == "migration" && node && strcmp(node->getName(), "first") == 0 &&
                strcmp(packet->getName(), "AIS VHF burst") == 0 && simTime() >= migrationTarget) {
                const auto report = dynamicPtrCast<const ais::AisClassAPositionReport>(ais::decodeAisFrame(*packet));
                if (simTime() == migrationTarget) {
                    ASSERT(report);
                    retirementSent = report->getMessageId() == 1 && (report->getCommunicationState() & 0x1FFFF) == 0;
                }
                else if (report && report->getMessageId() == 3 && (report->getCommunicationState() & 1) != 0 &&
                    simTime() < migrationTarget + SimTime(20))
                    migrationRecovered = true;
            }
            if (scenario == "cositeMatrix" && localService == 3 && localStart == SIMTIME_ZERO &&
                node && strcmp(node->getName(), "first") == 0 && strcmp(packet->getName(), "VDE-SAT RAC") == 0) {
                localStart = tx->getStartTime();
                scheduleAt(localStart + SimTime(1, SIMTIME_MS), step);
            }
            if (scenario == "lateMitdma" && node && strcmp(node->getName(), "first") == 0 &&
                strcmp(packet->getName(), "ASM Message 1") == 0 && lateStart == SIMTIME_ZERO &&
                tx->getEndTime() - tx->getStartTime() > SimTime(50, SIMTIME_MS)) {
                const VdesSlotClock clock;
                const auto slot = clock.slotAt(tx->getStartTime());
                lateStart = clock.atSlot(slot + 1);
                recoveryStart = clock.atSlot(clock.slotAt(tx->getEndTime()) + 1);
                ASSERT(lateStart < tx->getEndTime());
                scheduleAt(lateStart, step);
            }
        }
        else {
            const auto conflict = check_and_cast<const VdesTransmissionCoordinator::Conflict *>(value);
            if (conflict->requested.service != VdesTransmissionCoordinator::Service::AIS ||
                conflict->active.service != VdesTransmissionCoordinator::Service::ASM)
                throw cRuntimeError("Expected an AIS request blocked by active ASM");
            if (scenario == "migration")
                ASSERT(conflict->requested.start == migrationTarget && conflict->active.end == originalRfEnd &&
                    migrationTarget < originalRfEnd);
            lateConflicts++;
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, intval_t value, cObject *) override
    {
        coSiteDrops += value;
    }

    virtual void finish() override
    {
        if (scenario == "priority") {
            if (!hasBurst("first", SimTime(1.6), SimTime(1.601)) || lateConflicts != 0)
                throw cRuntimeError("Expected uncontested AIS transmission at 1.6 s");
        }
        else if (scenario == "priorityQueued" || scenario == "priorityReversed") {
            const VdesSlotClock clock;
            if (!hasBurst("first", clock.atSlot(60), clock.atSlot(61)) || lateConflicts != 0 ||
                hasBurst("first", clock.atSlot(60), clock.atSlot(65), "ASM broadcast") ||
                !hasBurst("first", clock.atSlot(65), clock.atSlot(66), "ASM broadcast"))
                throw cRuntimeError("Expected AIS in slot 60 and deferred ASM in slot 65");
        }
        else if (scenario == "late") {
            if (hasBurst("first", SimTime(1.6), SimTime(1.66)) || lateConflicts != 1)
                throw cRuntimeError("Expected one late AIS conflict and no preemption");
        }
        else if (scenario == "lateMitdma") {
            ASSERT(lateStart > SimTime(60) && lateConflicts == 1);
            ASSERT(!hasBurst("first", lateStart, recoveryStart));
            ASSERT(hasBurst("first", recoveryStart, recoveryStart + SimTime::fromRaw(1)));
        }
        else if (scenario == "mitdmaTier") {
            if (stepIndex != 3)
                throw cRuntimeError("Incomplete MITDMA tier test");
        }
        else if (scenario == "migration") {
            const auto impaired = par("announce").boolValue();
            ASSERT(lateConflicts == (impaired ? 1 : 0) && migrationRecovered && retirementSent != impaired);
            if (impaired)
                ASSERT(!hasBurst("first", migrationTarget, originalRfEnd));
        }
        else if (scenario == "asmRestart") {
            ASSERT(stepIndex == 5 && continuationSlot >= 0);
            const auto crash = par("announce").boolValue();
            const auto expected = crash ? std::vector<AsmServiceResult>{ASM_SUCCESS} :
                std::vector<AsmServiceResult>{ASM_INTERRUPTED, ASM_SUCCESS};
            ASSERT(asmApp->outcomes == expected && lateConflicts == (crash ? 1 : 0));
            ASSERT(!hasBurst("first", originalRfEnd, recoveryStart, "ASM Message 1"));
            ASSERT(hasBurst("first", recoveryStart, simTime(), "ASM Message 1"));
        }
        else if (scenario == "recheckMitdma") {
            ASSERT(stepIndex == 2 && continuationSlot >= 0);
            const auto target = VdesSlotClock().atSlot(continuationSlot);
            ASSERT(hasBurst("first", target, target + SimTime::fromRaw(1), "ASM Message 1") != par("announce").boolValue());
        }
        else if (scenario == "cosite")
            ASSERT(coSiteDrops == 1 && hasBurst("first", SimTime(1.6), SimTime(1.601)));
        else if (scenario == "cositeMatrix") {
            static const char *names[] = {"AIS VHF burst", "ASM broadcast", "VDE-TER bulletin", "VDE-SAT RAC"};
            const auto expected = ideal && localService != peerService ? 0 : 1;
            if (coSiteDrops != expected ||
                !hasBurst("first", localStart, localStart + SimTime::fromRaw(1), names[localService]))
                throw cRuntimeError("Equipment overlap %d -> %d emitted %d drops, expected %d",
                    localService, peerService, coSiteDrops, expected);
        }
        else if (scenario == "noise") {
            const auto aisStart = SimTime(par("announce").boolValue() ? 1.6 : 1.7);
            const auto asmStart = aisStart == SimTime(1.6) ? SimTime(1.7) : SimTime(1.6);
            ASSERT(hasBurst("peer", aisStart, aisStart + SimTime(1, SIMTIME_MS)) &&
                hasBurst("", asmStart, asmStart + SimTime(1, SIMTIME_MS), "Scripted external ASM"));
        }
        else if (scenario == "restart")
            ASSERT(hasBurst("first", SimTime(1.6), SimTime(1.601)));
        else if (scenario == "aisAdmission") {
            ASSERT(aisDenials == 1 && aisAdmissions > 0);
            ASSERT(!hasBurst("first", deniedAt, deniedAt + SimTime::fromRaw(1)));
        }
        EV << "VDES equipment observations passed\n";
    }

  public:
    virtual bool admitAis(simtime_t start, simtime_t end) override
    {
        Enter_Method_Silent();
        if (aisDenials == 0) {
            aisDenials++;
            deniedAt = start;
            return false;
        }
        aisAdmissions++;
        return coordinator->admitAis(start, end);
    }

    virtual ~EquipmentProbe() { cancelAndDelete(step); }
};

Define_Module(EquipmentProbe);

} // namespace inet::vdes::test

#endif
