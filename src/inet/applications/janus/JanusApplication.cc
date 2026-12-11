// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/janus/JanusApplication.h"

#include "inet/common/ProtocolTag_m.h"
#include "inet/linklayer/janus/JanusHeaderSerializer.h"
#include "inet/linklayer/janus/JanusScheduleReq_m.h"

namespace inet::janus {

Define_Module(JanusApplication);

simsignal_t JanusApplication::baselineReceivedSignal = registerSignal("baselineReceived");

JanusApplication::~JanusApplication()
{
    cancelAndDelete(sendTimer);
}

void JanusApplication::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        consumer.reference(gate("out"), true);
        const auto classUserId = par("classUserId").intValue();
        const auto applicationType = par("applicationType").intValue();
        const auto applicationData = par("applicationData").intValue();
        if (classUserId < 0 || classUserId > 255 || applicationType < 0 || applicationType > 63 ||
            applicationData < 0 || uint64_t(applicationData) >= (1ULL << 34))
            throw cRuntimeError("JANUS application parameters do not fit their baseline fields");
        auto header = makeShared<JanusHeader>();
        header->setClassUserId(classUserId);
        header->setApplicationType(applicationType);
        header->setApplicationData(applicationData);
        header->setMobilityFlag(par("mobilityFlag").boolValue());
        header->setCrc(computeJanusCrc(*header));
        header->markImmutable();
        baselineHeader = header;

        if (par("announceSingleRepeat").boolValue()) {
            if (uint64_t(applicationData) >= (1ULL << 26))
                throw cRuntimeError("A JANUS single-repeat observation must fit in 26 application-data bits");
            auto announcement = makeShared<JanusHeader>(*header);
            announcement->setScheduleFlag(true);
            // Repeat selector and Annex C index 35 occupy the high eight bits.
            announcement->setApplicationData(((0x80ULL + 35) << 26) | uint64_t(applicationData));
            announcement->setCrc(computeJanusCrc(*announcement));
            announcement->markImmutable();
            repeatAnnouncement = announcement;
        }

        sendInterval = par("sendInterval");
        if (sendInterval <= SIMTIME_ZERO)
            throw cRuntimeError("JANUS sendInterval must be positive");
        sendTimer = new cMessage("Generate JANUS baseline message");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        simtime_t startTime = par("startTime");
        if (startTime < SIMTIME_ZERO)
            throw cRuntimeError("JANUS startTime must be nonnegative");
        scheduleAt(startTime, sendTimer);
    }
}

void JanusApplication::handleMessage(cMessage *message)
{
    if (message == sendTimer) {
        if (repeatAnnouncement != nullptr) {
            enqueueBaseline(repeatAnnouncement);
            enqueueBaseline(baselineHeader, true);
        }
        else {
            enqueueBaseline(baselineHeader);
            scheduleAfter(sendInterval, sendTimer);
        }
    }
    else {
        auto packet = check_and_cast<Packet *>(message);
        emit(baselineReceivedSignal, packet);
        delete packet;
    }
}

void JanusApplication::enqueueBaseline(const Ptr<const JanusHeader>& header, bool followUp)
{
    auto packet = std::make_unique<Packet>("JANUS baseline", header);
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (repeatAnnouncement != nullptr) {
        auto request = packet->addTag<JanusScheduleReq>();
        request->setAnnouncementId(1);
        request->setFollowUp(followUp);
    }
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
}

queueing::IPassivePacketSink *JanusApplication::getConsumer(const cGate *gate)
{
    return gate == this->gate("out") ? consumer.getNullable() : nullptr;
}

void JanusApplication::handleCanPushPacketChanged(const cGate *)
{
}

void JanusApplication::handlePushPacketProcessed(Packet *, const cGate *, bool)
{
}

} // namespace inet::janus
