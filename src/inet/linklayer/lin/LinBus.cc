//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/lin/LinFrame.h"
#include "inet/linklayer/lin/LinSchedule.h"

namespace inet::lin {

class LinBus : public SimpleModule
{
  private:
    using Kind = LinSchedule::Kind;
    struct Update {
        simtime_t time;
        int id;
        std::vector<uint8_t> data;
    };
    struct MasterFrame {
        std::vector<uint8_t> data;
        bool pending = false;
    };
    LinSchedule schedule;
    const LinSchedule::Table *table = nullptr;
    size_t index = 0;
    const LinSchedule::Table *requested = nullptr;
    const LinSchedule::Table *resolution = nullptr;
    size_t poll = 0;
    const LinSchedule::Slot *slot = nullptr;
    int id = -1;
    std::vector<Update> updates;
    size_t nextUpdate = 0;
    std::map<int, MasterFrame> masterFrames;
    double bitrate = 0;
    simtime_t headerTime;
    simtime_t headerEnd;
    simtime_t responseDelay;
    simtime_t wakeDelay;
    simtime_t inactivityTimeout;
    cMessage *slotTimer = nullptr;
    cMessage *inactivityTimer = nullptr;
    Packet *pendingFrame = nullptr;
    bool awaitingResponse = false;
    bool collided = false;
    bool sleeping = false;
    const simsignal_t headerSignal = registerSignal("linHeader");
    const simsignal_t frameSignal = registerSignal("linFrame");
    const simsignal_t responseSignal = registerSignal("linResponse");
    const simsignal_t missingSignal = registerSignal("linMissingResponse");
    const simsignal_t invalidSignal = registerSignal("linInvalidResponse");
    const simsignal_t collisionSignal = registerSignal("linCollision");
    const simsignal_t sleepingSignal = registerSignal("linSleeping");
    const simsignal_t sleepByteSignal = registerSignal("linSleepByte");
    const simsignal_t wakeSignal = registerSignal("linWake");

    void broadcast(Packet *packet, simtime_t delay)
    {
        for (int i = 0; i < gateSize("port"); ++i)
            sendDelayed(packet->dup(), delay, "port$o", i);
        delete packet;
    }

    void sleep()
    {
        cancelEvent(slotTimer);
        cancelEvent(inactivityTimer);
        awaitingResponse = false;
        sleeping = true;
        emit(sleepingSignal, true);
    }

    void wakeUp()
    {
        if (sleeping) {
            sleeping = false;
            emit(sleepingSignal, false);
            scheduleAfter(wakeDelay, slotTimer);
            scheduleAfter(inactivityTimeout, inactivityTimer);
        }
    }

    void recordActivity(simtime_t end)
    {
        // Silence starts after the last bit, even for a response whose
        // transmission spans the timeout. Legacy tables never suspend.
        if (schedule.hasNamedTables())
            rescheduleAt(end + inactivityTimeout, inactivityTimer);
    }

    void scheduleResponse(Packet *packet, simtime_t end)
    {
        pendingFrame = packet;
        scheduleAt(end, pendingFrame);
        recordActivity(end);
    }

    const LinSchedule::Slot *selectSlot()
    {
        // LIN 2.2A §§2.3.3.2 and 2.4.3. Application requests take
        // precedence, otherwise run the resolver once and resume at the
        // next entry in the interrupted schedule.
        if (requested) {
            table = requested;
            requested = resolution = nullptr;
            index = 0;
        }
        if (resolution) {
            auto result = &resolution->at(poll++);
            if (poll == resolution->size())
                resolution = nullptr;
            return result;
        }
        auto result = &table->at(index);
        index = (index + 1) % table->size();
        return result;
    }

    void sampleMasterUpdates()
    {
        while (nextUpdate < updates.size() && updates[nextUpdate].time <= simTime()) {
            const auto& update = updates[nextUpdate++];
            auto& frame = masterFrames.at(update.id);
            frame.data = update.data;
            frame.pending = true;
        }
    }

    int selectSporadic() const
    {
        // LIN 2.2A §2.3.3.3. Leave lower-priority updates pending.
        for (int member : slot->members)
            if (masterFrames.at(member).pending)
                return member;
        return -1;
    }

    void startSlot()
    {
        if (awaitingResponse && slot->kind != Kind::EVENT)
            emit(missingSignal, static_cast<long>(id));
        awaitingResponse = collided = false;
        slot = selectSlot();
        scheduleAfter(slot->duration, slotTimer);
        sampleMasterUpdates();
        id = slot->kind == Kind::SPORADIC ? selectSporadic() : slot->id;
        if (id < 0)
            return;
        auto pid = protectedIdentifier(id);
        emit(headerSignal, static_cast<long>(pid));
        auto header = new Packet("LIN-header");
        header->insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>{0x55, pid}));
        headerEnd = simTime() + headerTime;
        if (slot->kind == Kind::SLEEP || masterFrames.count(id)) {
            // LIN 2.2A §2.3.3.3. A sporadic member retains its master
            // publisher when another table polls that ID unconditionally.
            broadcast(header->dup(), headerTime);
            const bool goToSleep = slot->kind == Kind::SLEEP;
            auto data = goToSleep ? std::vector<uint8_t>{0, 255, 255, 255, 255, 255, 255, 255} : masterFrames.at(id).data;
            auto duration = SimTime(10.0 * (data.size() + 1) / bitrate);
            data.push_back(checksum(pid, data.data(), data.size(), goToSleep || schedule.getFrame(id).classic));
            header->setName("LIN-frame");
            header->insertAtBack(makeShared<BytesChunk>(data));
            scheduleResponse(header, headerEnd + responseDelay + duration);
        }
        else {
            awaitingResponse = true;
            recordActivity(headerEnd);
            broadcast(header, headerTime);
        }
    }

    void receiveResponse(Packet *packet)
    {
        if (masterFrames.count(id))
            throw cRuntimeError("Only the LIN master may publish sporadic member %d", id);
        if (!awaitingResponse || simTime() != headerEnd)
            throw cRuntimeError("Frame %d requires a valid publisher and direct LIN connections", id);
        emit(responseSignal, packet);
        if (pendingFrame || collided) {
            if (slot->kind != Kind::EVENT)
                throw cRuntimeError("Multiple LIN publishers for unconditional frame %d", id);
            delete packet;
            if (!collided) {
                cancelAndDelete(pendingFrame);
                pendingFrame = nullptr;
                collided = true;
                resolution = &schedule.getTable(slot->resolver);
                poll = 0;
                emit(collisionSignal, static_cast<long>(id));
            }
        }
        else
            scheduleResponse(packet, headerEnd + responseDelay + SimTime(10.0 * (slot->response.length + 1) / bitrate));
    }

    bool isValid(const std::vector<uint8_t>& frame) const
    {
        const auto& expected = slot->kind == Kind::SPORADIC ? schedule.getFrame(id) : slot->response;
        if (frame.size() != expected.length + 3 || frame[0] != 0x55 || frame[1] != protectedIdentifier(id) ||
            frame.back() != checksum(frame[1], &frame[2], expected.length, expected.classic))
            return false;
        if (slot->kind == Kind::EVENT) {
            auto associated = frame[2] & 0x3f;
            return frame[2] == protectedIdentifier(associated) &&
                   std::find(slot->members.begin(), slot->members.end(), associated) != slot->members.end();
        }
        return true;
    }

    void completeFrame()
    {
        auto packet = pendingFrame;
        pendingFrame = nullptr;
        awaitingResponse = false;
        if (slot->kind != Kind::SLEEP && !isValid(packet->peekDataAsBytes()->getBytes())) {
            emit(invalidSignal, static_cast<long>(id));
            delete packet;
            return;
        }
        if (auto it = masterFrames.find(id); it != masterFrames.end())
            it->second.pending = false;
        emit(frameSignal, packet);
        if (slot->kind == Kind::SLEEP) {
            const auto data = packet->peekDataAsBytes();
            const auto& bytes = data->getBytes();
            for (size_t i = 2; i + 1 < bytes.size(); ++i)
                emit(sleepByteSignal, static_cast<long>(bytes[i]));
        }
        broadcast(packet, SIMTIME_ZERO);
        if (slot->kind == Kind::SLEEP)
            sleep();
    }

  protected:
    virtual void initialize() override
    {
        SimpleModule::initialize();
        bitrate = par("bitrate");
        responseDelay = par("responseDelay");
        inactivityTimeout = par("inactivityTimeout");
        wakeDelay = par("wakeDelay");
        if (!std::isfinite(bitrate) || bitrate <= 0 || bitrate > 20000 || responseDelay < SIMTIME_ZERO ||
            wakeDelay < SIMTIME_ZERO || wakeDelay > SimTime(100, SIMTIME_MS) ||
            inactivityTimeout < SimTime(4) || inactivityTimeout > SimTime(10))
            throw cRuntimeError("Invalid LIN bitrate, response delay, wake delay or inactivity timeout");
        schedule.configure(this);
        table = &schedule.getTable(par("activeSchedule").stdstringValue());
        for (auto member : schedule.getSporadicMembers())
            masterFrames[member].data.resize(schedule.getFrame(member).length, 0);
        auto samples = check_and_cast<cValueArray *>(par("masterUpdates").objectValue());
        for (int i = 0; i < samples->size(); ++i) {
            auto sample = check_and_cast<cValueMap *>(samples->get(i).objectValue());
            auto time = SimTime(sample->get("time").doubleValueInUnit("s"));
            auto member = sample->get("id").intValue();
            if (time < SIMTIME_ZERO || (!updates.empty() && time < updates.back().time) || member < 0 || member > 59)
                throw cRuntimeError("Expected ordered LIN master updates with a valid frame ID");
            if (!masterFrames.count(member))
                throw cRuntimeError("LIN master update requires a sporadic member, got %d", static_cast<int>(member));
            updates.push_back({time, static_cast<int>(member), readData(sample->get("data"), schedule.getFrame(member).length)});
        }
        headerTime = 34.0 / bitrate;
        slotTimer = new cMessage("LIN-slot");
        inactivityTimer = new cMessage("LIN-inactivity");
        scheduleAt(simTime(), slotTimer);
        recordActivity(simTime());
    }

    virtual void handleParameterChange(const char *name) override
    {
        if (name && !strcmp(name, "activeSchedule"))
            requested = &schedule.getTable(par("activeSchedule").stdstringValue());
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message == slotTimer)
            startSlot();
        else if (message == inactivityTimer)
            sleep();
        else if (message == pendingFrame)
            completeFrame();
        else if (!message->isPacket() && message->isName("LIN-wake")) {
            emit(wakeSignal, 1L);
            delete message;
            wakeUp();
        }
        else
            receiveResponse(check_and_cast<Packet *>(message));
    }

  public:
    virtual ~LinBus()
    {
        cancelAndDelete(slotTimer);
        cancelAndDelete(inactivityTimer);
        cancelAndDelete(pendingFrame);
    }
};

Define_Module(LinBus);

} // namespace inet::lin
