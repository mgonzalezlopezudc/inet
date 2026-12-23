//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYTESTSUPPORT_H
#define __INET_FLEXRAYTESTSUPPORT_H

#include "ProtocolTest.h"

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Message.h"
#include "inet/common/packet/PacketFilter.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/common/packet/printer/PacketPrinter.h"
#include "inet/linklayer/flexray/FlexRayController.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"
#include "inet/physicallayer/wired/flexray/FlexRayPhy.h"

namespace inet::flexray {

class FlexRayTestHost : public cSimpleModule, public cListener
{
  public:
    struct TransmittedFrame {
        simtime_t time;
        int channel;
        int frameId;
        int cycle;
        bool startup;
        bool sync;
        bool nonNull;
    };

  protected:
    void initialize() override
    {
        registerProtocol(flexrayProtocol, gate("flexrayIn"), SP_INDICATION);
        controller = getParentModule()->getSubmodule("flexray")->getSubmodule("controller");
        controller->subscribe("frameRejected", this);
        controller->subscribe("frameSent", this);
        controller->subscribe("cycleStarted", this);
        auto interface = getParentModule()->getSubmodule("flexray");
        for (auto channel : {0, 1}) {
            phys[channel] = interface->getSubmodule(channel == 0 ? "phyA" : "phyB");
            if (phys[channel] != nullptr) {
                phys[channel]->subscribe("wireTransmissionStarted", this);
                phys[channel]->subscribe("wireTransmissionEnded", this);
                phys[channel]->subscribe("wireReceptionStarted", this);
                phys[channel]->subscribe("wireReceptionUpdated", this);
            }
        }
    }

    void handleMessage(cMessage *message) override
    {
        if (auto packet = dynamic_cast<Packet *>(message))
            emit(packetReceivedFromLowerSignal, packet);
        else {
            const auto& status = check_and_cast<Message *>(message)->getTag<FlexRayStatusInd>();
            if (status->getStatus() == FLEXRAY_REMOTE_WAKEUP)
                remoteWakeups.at(status->getChannel()).push_back(simTime());
            else
                wakeupResults.emplace_back(status->getChannel(), status->getResult());
        }
        delete message;
    }

    void receiveSignal(cComponent *source, simsignal_t signal, const char *reason, cObject *details) override
    {
        rejections.emplace_back(reason);
    }

    void receiveSignal(cComponent *source, simsignal_t signal, intval_t cycle, cObject *details) override
    {
        if (std::string(getSignalName(signal)) == "wireTransmissionEnded") {
            int channel = source == phys[0].getNullable() ? 0 : 1;
            transmissionEnds[channel].emplace_back(cycle, simTime());
        }
        else
            cycleStarts.emplace_back(cycle, simTime());
    }

    opp_component_ptr<cModule> controller;
    std::array<opp_component_ptr<cModule>, 2> phys;

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override
    {
        std::string name = getSignalName(signal);
        if (name == "frameSent") {
            const auto& header = check_and_cast<Packet *>(object)->peekAtFront<FlexRayHeader>(B(5));
            sentIds.push_back(header->getFrameId());
            sentCycles.push_back(header->getCycleCount());
        }
        else {
            int channel = source == phys[0].getNullable() ? 0 : 1;
            auto wire = check_and_cast<FlexRayWireSignal *>(object);
            if (name == "wireReceptionUpdated") {
                updates[channel].push_back(simTime() + wire->getRemainingDuration());
                updateIds[channel].push_back(wire->getTransmissionId());
            }
            else if (name == "wireReceptionStarted") {
                if (captureReceivedBits)
                    receivedBits[channel].push_back(wire->bits);
                receivedIds[channel].push_back(wire->getTransmissionId());
                receivedStarts[channel].push_back(simTime());
                receivedDurations[channel].push_back(wire->getDuration());
            }
            else if (wire->isFrame()) {
                auto frame = check_and_cast<const Packet *>(wire->getEncapsulatedPacket());
                if (frame->findTag<PacketProtocolTag>() != nullptr || frame->findTag<DispatchProtocolReq>() != nullptr)
                    throw cRuntimeError("A local tag escaped onto the FlexRay wire");
                const auto& header = frame->peekAtFront<FlexRayHeader>(B(5));
                transmissionIds[channel].push_back(wire->getId());
                transmittedFrames.push_back({simTime(), channel, header->getFrameId(), header->getCycleCount(),
                    header->getStartup(), header->getSync(), header->getNonNull()});
                starts[channel].push_back(simTime());
                durations[channel].push_back(wire->getDuration());
            }
            else {
                lowStarts[channel].push_back(simTime());
                lowDurations[channel].push_back(wire->getDuration());
            }
        }
    }

  public:
    std::vector<std::string> rejections;
    std::array<std::vector<simtime_t>, 2> starts, updates;
    std::array<std::vector<long>, 2> transmissionIds, receivedIds, updateIds;
    bool captureReceivedBits = false;
    std::array<std::vector<std::vector<bool>>, 2> receivedBits;
    std::array<std::vector<std::pair<long, simtime_t>>, 2> transmissionEnds;
    std::array<std::vector<simtime_t>, 2> receivedStarts, receivedDurations;
    std::array<std::vector<simtime_t>, 2> durations;
    std::array<std::vector<simtime_t>, 2> lowStarts, lowDurations, remoteWakeups;
    std::vector<std::pair<int, int>> wakeupResults;
    std::vector<std::pair<int, simtime_t>> cycleStarts;
    std::vector<int> sentIds, sentCycles;
    std::vector<TransmittedFrame> transmittedFrames;

    ~FlexRayTestHost()
    {
        if (controller != nullptr) {
            controller->unsubscribe("frameRejected", this);
            controller->unsubscribe("frameSent", this);
            controller->unsubscribe("cycleStarted", this);
        }
        for (auto& phy : phys) {
            if (phy != nullptr) {
                phy->unsubscribe("wireTransmissionStarted", this);
                phy->unsubscribe("wireTransmissionEnded", this);
                phy->unsubscribe("wireReceptionStarted", this);
                phy->unsubscribe("wireReceptionUpdated", this);
            }
        }
    }

    void write(int slot, int channel, int repetition, int offset, const std::vector<uint8_t>& bytes, bool invalidate)
    {
        auto packet = new Packet("hostWrite");
        if (!bytes.empty())
            packet->insertAtBack(makeShared<BytesChunk>(bytes));
        auto request = packet->addTag<FlexRayReq>();
        request->setSlotId(slot);
        request->setChannel(channel);
        request->setCycleRepetition(repetition);
        request->setCycleOffset(offset);
        request->setInvalidate(invalidate);
        auto dispatch = packet->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(packet, "flexrayOut");
    }

    void command(FlexRayHostCommand command, int channel)
    {
        auto message = new Message("testHostCommand");
        auto request = message->addTag<FlexRayCommandReq>();
        request->setCommand(command);
        request->setChannel(channel);
        auto dispatch = message->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(message, "flexrayOut");
    }
};

Define_Module(FlexRayTestHost);

class FlexRayTestSupport
{
  public:
    static protocoltest::Action epoch(const char *controller, int cycle, simtime_t time, bool synchronize = false)
    {
        return protocoltest::action().at(0).run<FlexRayController>(controller, [cycle, time, synchronize](FlexRayController& cc) {
            cc.startAtEpoch(cycle, cc.clock->computeClockTimeFromSimTime(time), synchronize);
        });
    }

    static protocoltest::Action epochAt(const char *controller, simtime_t invokeTime, int cycle, simtime_t time, bool synchronize = false)
    {
        return protocoltest::action().at(invokeTime.dbl()).run<FlexRayController>(controller, [cycle, time, synchronize](FlexRayController& cc) {
            cc.startAtEpoch(cycle, cc.clock->computeClockTimeFromSimTime(time), synchronize);
        });
    }

    static int macrotick(const FlexRayController& controller) { return controller.getMacrotick(); }
    static int state(const FlexRayController& controller) { return controller.state; }
    static int passiveRecoveryPairs(const FlexRayController& controller) { return controller.passiveRecoveryPairs; }
    static int missingDoubleCycles(const FlexRayController& controller) { return controller.missingDoubleCycles; }

    static protocoltest::Action command(const char *host, simtime_t time, FlexRayHostCommand command, int channel = 0)
    {
        return protocoltest::action().at(time.dbl()).run<FlexRayTestHost>(host, [=](FlexRayTestHost& endpoint) {
            endpoint.command(command, channel);
        });
    }

    static protocoltest::Action write(const char *host, simtime_t time, int slot, int channel, std::vector<uint8_t> bytes,
            int repetition = 1, int offset = 0, bool invalidate = false)
    {
        return protocoltest::action().at(time.dbl()).run<FlexRayTestHost>(host, [=](FlexRayTestHost& endpoint) {
            endpoint.write(slot, channel, repetition, offset, bytes, invalidate);
        });
    }

    static bool isPayload(const protocoltest::MatchContext& context, int slot, int channel, int cycle, const std::vector<uint8_t>& prefix, int wordCount = 8)
    {
        const auto packet = context.event.packet;
        const auto& indication = packet->getTag<FlexRayInd>();
        const auto& bytes = packet->peekDataAsBytes()->getBytes();
        return indication->getSlotId() == slot && indication->getChannel() == channel && indication->getCycleCount() == cycle &&
            bytes.size() == static_cast<size_t>(2 * wordCount) && bytes.size() >= prefix.size() &&
            std::equal(prefix.begin(), prefix.end(), bytes.begin()) &&
            std::all_of(bytes.begin() + prefix.size(), bytes.end(), [](auto byte) { return byte == 0; });
    }

    static bool inspectFrame(const Packet *packet, int slot)
    {
        PacketFilter filter;
        filter.setExpression(("flexray.frameId == " + std::to_string(slot)).c_str());
        PacketPrinter printer;
        std::unique_ptr<Packet> copy(packet->dup());
        return filter.matches(packet) && printer.printPacketToString(copy.get()).find("Frame ID " + std::to_string(slot)) != std::string::npos;
    }

    static void markAssembledFrame(FlexRayController& controller, int channel)
    {
        auto& frame = controller.slots.at(channel).outgoing;
        if (frame == nullptr || !inspectFrame(frame.get(), 2) ||
            controller.staticSlotStart != SimTime(45, SIMTIME_US))
            throw cRuntimeError("Expected slot 2 frame assembled at 45 us");
        frame->addTag<DispatchProtocolReq>()->setProtocol(&flexrayProtocol);
    }

    static void sendLow(FlexRayPhy& phy, simtime_t duration)
    {
        auto signal = new FlexRayWireSignal("scriptedLow");
        phy.send(signal, SendOptions().transmissionId(signal->getId()).duration(duration), "wire$o");
    }

    static long sendFrame(FlexRayPhy& phy, int slot, int count, int channel, bool nonNull = true, bool sync = false,
            bool startup = false, bool preamble = false, bool reserved = false, bool badCrc = false, int encodedBits = -1,
            bool dynamic = false, int payloadWords = 8, int wireMicroseconds = 0, bool badHeaderCrc = false, bool badFollowingBss = false)
    {
        auto header = makeShared<FlexRayHeader>();
        header->setFrameId(slot);
        header->setCycleCount(count);
        header->setPayloadWords(payloadWords);
        header->setNonNull(nonNull);
        header->setSync(sync);
        header->setStartup(startup);
        header->setPayloadPreamble(preamble);
        header->setReserved(reserved);
        header->setHeaderCrc(computeFlexRayHeaderCrc(*header) ^ badHeaderCrc);
        Packet packet("scriptedFrame", header);
        if (payloadWords != 0)
            packet.insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(2 * payloadWords, 0)));
        auto trailer = makeShared<FlexRayTrailer>();
        trailer->setFrameCrc(computeFlexRayFrameCrc(packet.peekAllAsBytes()->getBytes(), static_cast<FlexRayChannel>(channel)) ^ badCrc);
        packet.insertAtBack(trailer);
        auto signal = new FlexRayWireSignal("scriptedFrame");
        FlexRayPhy::encodeFrame(*signal, packet.peekAllAsBytes()->getBytes(), 11, dynamic);
        if (badFollowingBss)
            signal->bits[signal->tssBits + 51] = false;
        int durationBits = encodedBits == -1 ? signal->getBitLength() : encodedBits;
        auto duration = wireMicroseconds ? SimTime(wireMicroseconds, SIMTIME_US) : SimTime(100 * durationBits, SIMTIME_NS);
        signal->encodingDuration = SimTime(100 * signal->getBitLength(), SIMTIME_NS);
        long id = signal->getId();
        phy.send(signal, SendOptions().transmissionId(id).duration(duration), "wire$o");
        return id;
    }

    static void shorten(FlexRayPhy& phy, long id)
    {
        phy.send(new FlexRayWireSignal("testShortening"), SendOptions().finishTx(id), "wire$o");
    }
};

} // namespace inet::flexray

#endif
