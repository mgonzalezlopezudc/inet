//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/linklayer/common/UserPriorityTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

namespace inet {

/**
 * Replay workload generator and receiver for ITS-G5 MAC/DCC performance experiments.
 *
 * Emits fixed-size broadcast workloads tagged with mapped EDCA user priorities,
 * subscribes to radio transmission and DCC deferral signals, and records packet
 * counts, airtime, and mean delivery delay scalars at finish.
 */
class ItsG5ReplayEndpoint : public SimpleModule, public cListener
{
  protected:
    cMessage *timer = nullptr;                        ///< Self-message timer pacing workload packet generation.
    opp_component_ptr<cModule> radio;                 ///< Local radio module monitored for transmissionEndedSignal.
    opp_component_ptr<cModule> channelAccess;         ///< Local DCC/channel access module monitored for deferrals.
    int total = 0;                                    ///< Total number of workload packets to generate.
    int payloadBytes = 0;                             ///< Fixed payload size in bytes per generated packet.
    int trafficClass = 0;                             ///< Configured ITS-G5 traffic class index in [0, 3].
    int submitted = 0;                                ///< Count of workload packets submitted to lower layers.
    int transmitted = 0;                              ///< Count of completed radio transmissions observed.
    int received = 0;                                 ///< Count of workload packets received from peers.
    int deferred = 0;                                 ///< Count of DCC deferral signals observed.
    simtime_t airtime;                                ///< Cumulative observed radio transmission airtime.
    simtime_t delay;                                  ///< Cumulative end-to-end delivery delay of received packets.
    simtime_t interval;                               ///< Inter-packet generation interval.

    /**
     * Validates workload parameters, subscribes to radio and DCC signals, and schedules generation.
     */
    virtual void initialize() override
    {
        SimpleModule::initialize();
        total = par("packetCount");
        payloadBytes = par("payloadBytes");
        trafficClass = par("trafficClass");
        interval = par("packetInterval");
        if (total < 0 || payloadBytes <= 0 || payloadBytes > 1400 || interval <= SIMTIME_ZERO ||
            trafficClass < 0 || trafficClass > 3)
            throw cRuntimeError("Invalid ITS-G5 replay workload");
        radio = getModuleFromPar<cModule>(par("radioModule"), this);
        radio->subscribe(transmissionEndedSignal, this);
        channelAccess = getModuleFromPar<cModule>(par("channelAccessModule"), this);
        channelAccess->subscribe("dataTransmissionDeferred", this);
        registerProtocol(Protocol::ipv4, gate("out"), gate("in"));
        if (total > 0) {
            timer = new cMessage("itsG5Replay");
            scheduleAt(par("startTime"), timer);
        }
    }

    /**
     * Generates tagged broadcast workload packets on timer ticks or accounts received packets.
     *
     * @param message Generation timer or incoming Packet message.
     */
    virtual void handleMessage(cMessage *message) override
    {
        if (message == timer) {
            constexpr int priorities[] = {7, 5, 3, 1};
            const auto name = std::string("workload-") + std::to_string(++submitted);
            auto packet = new Packet(name.c_str(), makeShared<BytesChunk>(std::vector<uint8_t>(payloadBytes, 0)));
            packet->addTag<PacketProtocolTag>()->setProtocol(&Protocol::ipv4);
            packet->addTag<UserPriorityReq>()->setUserPriority(priorities[trafficClass]);
            packet->addTag<MacAddressReq>()->setDestAddress(MacAddress::BROADCAST_ADDRESS);
            EV_INFO << "ITS-G5 offered " << name << " " << simTime() << " " << MacAddress::BROADCAST_ADDRESS
                    << " " << trafficClass << " " << packet->getDataLength() << endl;
            send(packet, "out");
            if (submitted < total)
                scheduleAfter(interval, timer);
        }
        else {
            auto packet = check_and_cast<Packet *>(message);
            ++received;
            delay += simTime() - packet->getCreationTime();
            delete packet;
        }
    }

    /**
     * Accumulates transmitted packet count and airtime when a radio transmission completes.
     *
     * @param value Completed ITransmission object.
     */
    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto transmission = check_and_cast<const physicallayer::ITransmission *>(value);
        ++transmitted;
        airtime += transmission->getEndTime() - transmission->getStartTime();
    }

    /**
     * Increments the DCC deferral counter when a transmission deferral signal is emitted.
     */
    virtual void receiveSignal(cComponent *, simsignal_t, intval_t, cObject *) override { ++deferred; }

    /**
     * Records packet counters, cumulative airtime, and mean delivery delay scalars.
     */
    virtual void finish() override
    {
        recordScalar("submitted", submitted);
        recordScalar("transmitted", transmitted);
        recordScalar("received", received);
        recordScalar("deferred", deferred);
        recordScalar("airtime", airtime.dbl(), "s");
        if (received > 0)
            recordScalar("meanDeliveryDelay", (delay / received).dbl(), "s");
    }

  public:
    virtual ~ItsG5ReplayEndpoint()
    {
        cancelAndDelete(timer);
        if (radio)
            radio->unsubscribe(transmissionEndedSignal, this);
        if (channelAccess)
            channelAccess->unsubscribe("dataTransmissionDeferred", this);
    }
};

Define_Module(ItsG5ReplayEndpoint);

} // namespace inet
