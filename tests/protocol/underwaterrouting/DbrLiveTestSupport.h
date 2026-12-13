// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_DBRLIVETESTSUPPORT_H
#define __INET_DBRLIVETESTSUPPORT_H

#include <algorithm>
#include <iostream>
#include <string_view>
#include <tuple>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace dbrtest {

using namespace inet;
using namespace inet::physicallayer;

inline simtime_t atMs(int value) { return SimTime(value, SIMTIME_MS); }
inline simtime_t atNs(int64_t value) { return SimTime(value, SIMTIME_NS); }

class WireProbe : public ApplicationBase, public cListener
{
    using cListener::finish;
    UdpSocket socket;
    cMessage *timer = new cMessage("inject DBR record");
    int interfaceId = -1;
    size_t nextOffer = 0;
    using Delivery = std::tuple<simtime_t, uint8_t, uint32_t>;
    std::vector<Delivery> submissions;
    std::vector<Delivery> receipts;
    std::vector<simtime_t> departures;

  protected:
    struct Offer {
        simtime_t time;
        uint8_t sequence;
        uint32_t depthMm;
        uint8_t budget = 1;
    };
    int scenario = -1;
    std::vector<Offer> offers;
    std::vector<Delivery> expected;
    virtual void configure() = 0;

    void handleStartOperation(LifecycleOperation *) override
    {
        scenario = par("scenario");
        auto table = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
        interfaceId = table->findInterfaceByName("wlan0")->getInterfaceId();
        socket.setOutputGate(gate("socketOut"));
        socket.bind(5555);
        socket.setTimeToLive(1);
        auto network = getParentModule()->getParentModule();
        network->getSubmodule("relay")->getSubmodule("app", 0)->subscribe(packetSentSignal, this);
        network->getSubmodule("sink")->getSubmodule("app", 0)->subscribe(packetReceivedSignal, this);
        network->getSubmodule("acousticMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        configure();
        if (!offers.empty())
            scheduleAt(offers.front().time, timer);
    }

    void handleStopOperation(LifecycleOperation *) override { cancelEvent(timer); socket.close(); }
    void handleCrashOperation(LifecycleOperation *) override { cancelEvent(timer); }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (message != timer) {
            socket.processMessage(message);
            return;
        }
        const auto& offer = offers.at(nextOffer++);
        const auto depth = offer.depthMm;
        std::vector<uint8_t> bytes = {
            1, 1, 0, offer.budget,
            0, 0, 0, 42, 0, 0, 0, 0, 0, 0, 0, offer.sequence,
            0, 0, 0, 0, 0x1d, 0xcd, 0x65, 0,
            static_cast<uint8_t>(depth >> 24), static_cast<uint8_t>(depth >> 16),
            static_cast<uint8_t>(depth >> 8), static_cast<uint8_t>(depth),
            0, 5, 'w', 'a', 't', 'e', 'r'
        };
        auto packet = new Packet("DBR test input", makeShared<BytesChunk>(std::move(bytes)));
        packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        socket.sendTo(packet, Ipv4Address::ALLONES_ADDRESS, 5555);
        if (nextOffer < offers.size())
            scheduleAt(offers.at(nextOffer).time, timer);
    }

    void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        if (signal == IRadioMedium::signalAddedSignal) {
            auto transmission = check_and_cast<const ITransmission *>(value);
            auto radio = check_and_cast<const cModule *>(transmission->getTransmitterRadio());
            if (std::string_view(radio->getParentModule()->getParentModule()->getName()) == "relay")
                departures.push_back(transmission->getStartTime());
            return;
        }
        const auto bytes = check_and_cast<Packet *>(value)->peekDataAsBytes()->getBytes();
        const std::vector<uint8_t> tail{0, 5, 'w', 'a', 't', 'e', 'r'};
        if (bytes.size() != 35 || bytes[0] != 1 || bytes[1] != 1 || bytes[2] != 0 || bytes[3] != 0 ||
            bytes[4] != 0 || bytes[5] != 0 || bytes[6] != 0 || bytes[7] != 42 ||
            bytes[8] != 0 || bytes[9] != 0 || bytes[10] != 0 || bytes[11] != 0 ||
            bytes[12] != 0 || bytes[13] != 0 || bytes[14] != 0 ||
            bytes[16] != 0 || bytes[17] != 0 || bytes[18] != 0 || bytes[19] != 0 ||
            bytes[20] != 0x1d || bytes[21] != 0xcd || bytes[22] != 0x65 || bytes[23] != 0 ||
            !std::equal(tail.begin(), tail.end(), bytes.begin() + 28))
            throw cRuntimeError("Relayed DBR record changed the wire contract");
        const uint32_t depth = (uint32_t(bytes[24]) << 24) | (uint32_t(bytes[25]) << 16) |
            (uint32_t(bytes[26]) << 8) | uint32_t(bytes[27]);
        auto& deliveries = signal == packetSentSignal ? submissions : receipts;
        deliveries.emplace_back(simTime(), bytes[15], depth);
    }

    void finish() override
    {
        std::vector<simtime_t> expectedDepartures;
        auto expectedReceipts = expected;
        for (auto& delivery : expectedReceipts) {
            expectedDepartures.push_back(std::get<0>(delivery));
            std::get<0>(delivery) += atMs(70);
        }
        if (nextOffer != offers.size() || submissions != expected || departures != expectedDepartures ||
            receipts != expectedReceipts)
            throw cRuntimeError("Unexpected offers, relay submissions, radio departures or unique receipts in case %d: %zu/%zu/%zu/%zu",
                    scenario, nextOffer, submissions.size(), departures.size(), receipts.size());
        std::cout << "DBR wire checks passed for scenario " << scenario << std::endl;
    }

  public:
    ~WireProbe() override { unsubscribeAll(); cancelAndDelete(timer); }
};

} // namespace dbrtest

#endif
