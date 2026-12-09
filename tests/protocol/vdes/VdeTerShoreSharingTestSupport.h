// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERSHORESHARINGTESTSUPPORT_H
#define __INET_VDETERSHORESHARINGTESTSUPPORT_H

#include "VdeTerShortTestSupport.h"
#include "inet/linklayer/vdes/ter/VdeTerResourceMessage_m.h"

namespace inet::vdes::test {

class VdeTerShoreSharingProbe : public cSimpleModule, public cListener
{
  private:
    std::array<VdeTerMac *, 2> macs{};
    std::array<VdeTerSocketProbe *, 2> apps{};
    std::array<VdeTerSocketProbe *, 2> shoreApps{};
    std::array<int, 2> allocations{};
    std::array<int, 2> firstFragments{};
    std::array<int, 2> acknowledgments{};
    bool expire = false;
    int handoffCase = 0;
    int predecessorFragment = 0;
    int transmittedOverrides = 0;
    int postHandoffShortBursts = 0;
    int step = 0;
    int overlapTransmissionsAfterExpiry = 0;
    unsigned request = 0;
    unsigned postHandoffRequest = 0;
    cMessage *action = nullptr;

    void expectShore(int vessel, uint32_t expected) const
    {
        const auto board = macs[vessel]->getActiveBoard();
        const auto actual = board ? std::get<0>(board->identity) : 0;
        if (actual != expected)
            throw cRuntimeError("Vessel %d selected shore %u instead of %u", vessel, actual, expected);
    }

    void transmitControl(const Ptr<const VdeTerMessage>& message, const char *name, int mode, Hz frequency, Hz bandwidth)
    {
        auto packet = new Packet(name, encodeVdeTerFrame(mode, message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(frequency);
        band->setBandwidth(bandwidth);
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "scriptedOut");
    }

    void submitOverride()
    {
        expectShore(0, 244000002);
        auto control = makeShared<VdeTerMacControl>();
        control->setSourceId(handoffCase == 1 ? 244000001 : 244000002);
        control->setShortDataLimit(0);
        transmitControl(control, "Scripted shore handoff override", 17, getVdeTerDataFrequency(VdeTerLeg::LOWER), Hz(100000));
    }

    void sendPredecessorFragment()
    {
        VdeTerBulletin bulletin;
        bulletin.lifetimeMinutes = 3;
        bulletin.priority = 3;
        bulletin.east = 2702;
        const auto bytes = bulletin.encode();
        Ptr<const VdeTerMessage> message;
        if (predecessorFragment == 0) {
            auto start = makeShared<VdeTerTbbStart>();
            start->setSourceId(244000001);
            start->setControllerId(1);
            start->setVersion(0);
            start->setFragmentCount(4);
            start->setPayloadArraySize(38);
            for (int i = 0; i < 38; i++)
                start->setPayload(i, bytes[i]);
            start->setChunkLength(B(50));
            message = start;
        }
        else {
            auto continuation = makeShared<VdeTerTbbContinuation>();
            continuation->setMessageType(predecessorFragment == 3 ? 22 : 21);
            continuation->setSourceId(244000001);
            continuation->setControllerId(1);
            continuation->setVersion(0);
            continuation->setFragmentNumber(predecessorFragment);
            const auto size = predecessorFragment == 3 ? 1 : 39;
            continuation->setPayloadArraySize(size);
            for (int i = 0; i < size; i++)
                continuation->setPayload(i, bytes[38 + (predecessorFragment - 1) * 39 + i]);
            continuation->setChunkLength(B(11 + size));
            message = continuation;
        }
        transmitControl(message, "Scripted predecessor bulletin", 11, getVdeTerBbscFrequency(VdeTerLeg::UPPER), Hz(25000));
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        const auto network = getParentModule();
        for (int i = 0; i < 2; i++) {
            const auto vessel = network->getSubmodule("vessel", i);
            macs[i] = check_and_cast<VdeTerMac *>(vessel->getSubmodule("terMac"));
            apps[i] = check_and_cast<VdeTerSocketProbe *>(vessel->getSubmodule("terApp"));
            shoreApps[i] = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("shore", i)->getSubmodule("terApp"));
        }
        expire = par("expire");
        handoffCase = par("handoffCase");
        network->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        action = new cMessage("Shore selection checkpoint");
        scheduleAt(handoffCase == 3 ? VdesSlotClock().atSlot(552) : SimTime(24), action);
    }

    virtual void handleMessage(cMessage *) override
    {
        if (handoffCase == 3 && predecessorFragment < 4) {
            sendPredecessorFragment();
            const std::array<int, 3> continuations{630, 636, 642};
            predecessorFragment++;
            scheduleAt(predecessorFragment == 4 ? SimTime(24) : VdesSlotClock().atSlot(continuations[predecessorFragment - 1]), action);
            return;
        }
        switch (step++) {
            case 0:
                expectShore(0, 244000001);
                expectShore(1, 244000002);
                for (int i = 0; i < 2; i++)
                    apps[i]->submitSegment(244000001 + i, std::vector<uint8_t>(300, 17 + i));
                scheduleAt(SimTime(55), action);
                break;
            case 1:
                for (int i = 0; i < 2; i++) {
                    if (shoreApps[i]->segments.size() != 1 || allocations[i] == 0 || firstFragments[i] == 0 || acknowledgments[i] == 0)
                        throw cRuntimeError("Shore %d did not use its disjoint allocation", i);
                    expectShore(i, 244000001 + i);
                }
                if (expire)
                    scheduleAt(SimTime(65), action);
                else
                    EV << "Terrestrial shore sharing passed\n";
                break;
            case 2:
                expectShore(0, handoffCase == 3 ? 244000001 : 0);
                if (handoffCase == 3 && std::get<2>(macs[0]->getActiveBoard()->identity) != 0)
                    throw cRuntimeError("The vessel did not select the same-shore predecessor bulletin");
                request = apps[0]->submit(244000001, 1, false, SimTime(75));
                scheduleAt(handoffCase == 1 || handoffCase == 2 ? VdesSlotClock().atSlot(3492) : SimTime(95), action);
                break;
            case 3:
                if (handoffCase == 1 || handoffCase == 2) {
                    submitOverride();
                    scheduleAt(SimTime(95), action);
                    break;
                }
                [[fallthrough]];
            case 4:
                expectShore(0, 244000002);
                if (handoffCase == 3) {
                    if (overlapTransmissionsAfterExpiry != 1 || apps[0]->outcomes.at(request).first != VDE_SUCCESS)
                        throw cRuntimeError("The predecessor bulletin did not permit short-data RF in the overlap");
                }
                else if (overlapTransmissionsAfterExpiry != 0 || apps[0]->outcomes.at(request).first != VDE_EXPIRED)
                    throw cRuntimeError("Vessel transmitted while its locked shore had no usable bulletin");
                postHandoffRequest = apps[0]->submit(244000002, 1, false, SimTime(105));
                step = 5;
                scheduleAt(SimTime(108), action);
                break;
            case 5: {
                const bool blocked = handoffCase == 2;
                const int expectedBursts = blocked ? 0 : 1;
                if (transmittedOverrides != (handoffCase == 1 || handoffCase == 2 ? 1 : 0) ||
                    postHandoffShortBursts != expectedBursts || shoreApps[1]->received.size() != static_cast<size_t>(expectedBursts) ||
                    apps[0]->outcomes.at(postHandoffRequest).first != (blocked ? VDE_EXPIRED : VDE_SUCCESS))
                    throw cRuntimeError("The post-handoff outcome did not match the override sender");
                EV << "Terrestrial shore sharing passed\n";
                break;
            }
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        if (std::string(packet->getName()) == "Scripted shore handoff override") {
            const auto control = dynamicPtrCast<const VdeTerMacControl>(decodeVdeTerFrame(*packet));
            if (!control || control->getShortDataLimit() != 0 ||
                control->getSourceId() != (handoffCase == 1 ? 244000001u : 244000002u))
                throw cRuntimeError("Invalid scripted override RF");
            transmittedOverrides++;
        }
        const auto node = findContainingNode(dynamic_cast<const cModule *>(tx->getTransmitterRadio()));
        if (!node)
            return;
        const auto protocol = packet->findTag<PacketProtocolTag>();
        if (!protocol || protocol->getProtocol() != &vdeTerProtocol)
            return;
        const auto index = node->getIndex();
        const VdesSlotClock clock(946684800);
        const auto slot = VdeTerSlot::fromAbsoluteSlot(clock.slotAt(tx->getStartTime()));
        if (std::string(node->getName()) == "vessel" && index == 0 && expire && SimTime(60) <= tx->getStartTime() && tx->getStartTime() < SimTime(80))
            overlapTransmissionsAfterExpiry++;
        if (std::string(node->getName()) == "shore" && std::string(packet->getName()) == "VDE-TER bulletin" &&
            (slot.cyclicFrame != index * 3 && slot.cyclicFrame != index * 3 + 1))
            throw cRuntimeError("Shore bulletin did not follow its configured frame offset");
        for (const auto& message : decodeVdeTerFrames(*packet)) {
            if (message->getMessageType() == 93 && std::string(node->getName()) == "vessel" && index == 0) {
                const auto data = staticPtrCast<const VdeTerShortData>(message);
                if (tx->getStartTime() >= SimTime(95))
                    postHandoffShortBursts++;
                else if (handoffCase == 3 && tx->getStartTime() >= SimTime(65) &&
                    (data->getDestinationId() != 244000001 ||
                     getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, clock.slotAt(tx->getStartTime())).function != VdeTerSlotFunction::RAC))
                    throw cRuntimeError("The predecessor request did not use western short-data access on RAC");
            }
            if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message)) {
                if (std::string(node->getName()) == "shore" && slot.tdmaChannel == 0) {
                    if ((index == 0 ? slot.frameSlot > 11 : slot.frameSlot < 12) ||
                        (index == 0 ? grant->getTransmitChannel() > 5 : grant->getTransmitChannel() < 7))
                        throw cRuntimeError("Shore advertised a grant outside its configured ASC or DC");
                    allocations[index]++;
                }
            }
            if (message->getMessageType() == 74 && std::string(node->getName()) == "vessel") {
                if (index == 0 ? slot.tdmaChannel > 2 : slot.tdmaChannel < 3)
                    throw cRuntimeError("Vessel used a different shore's assigned DC");
                firstFragments[index]++;
            }
            if (message->getMessageType() == 13 && std::string(node->getName()) == "shore" && slot.tdmaChannel != 0)
                acknowledgments[index]++;
        }
    }

  public:
    virtual ~VdeTerShoreSharingProbe() { cancelAndDelete(action); }
};

Define_Module(VdeTerShoreSharingProbe);

} // namespace inet::vdes::test

#endif
