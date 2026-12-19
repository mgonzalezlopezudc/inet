//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/lin/LinFrame.h"

namespace inet::lin {

class LinNode : public SimpleModule
{
  private:
    struct Update {
        simtime_t time;
        std::vector<uint8_t> data;
    };
    int frameId = -1;
    int eventId = -1;
    std::vector<uint8_t> data;
    std::vector<Update> updates;
    size_t nextUpdate = 0;
    bool updated = false;
    bool transmitting = false;
    cMessage *wake = nullptr;
    const simsignal_t receivedSignal = registerSignal("linFrameReceived");

    void updateData(const std::vector<uint8_t>& bytes)
    {
        if (frameId == -1 || bytes.size() != data.size())
            throw cRuntimeError("A LIN update must match the configured publisher and data size");
        data = bytes;
        updated = true;
        // A sample changed during transmission still needs to be sent.
        transmitting = false;
    }

    void sampleUpdates()
    {
        while (nextUpdate < updates.size() && updates[nextUpdate].time <= simTime())
            updateData(updates[nextUpdate++].data);
    }

    void receiveFrame(Packet *packet)
    {
        auto bytes = packet->peekDataAsBytes();
        const auto& frame = bytes->getBytes();
        if (frame.size() < 4)
            throw cRuntimeError("Incomplete LIN frame");
        auto id = frame[1] & 0x3f;
        // An event response embeds its associated unconditional PID.
        // Leave the actual wire header unchanged for observers.
        if (transmitting && (id == frameId || (id == eventId && frame[2] == protectedIdentifier(frameId)))) {
            transmitting = false;
            updated = false;
        }
        auto hexData = [&]() {
            std::string hex;
            for (size_t i = 2; i < frame.size() - 1; ++i)
                hex += opp_stringf("%02x", static_cast<unsigned>(frame[i]));
            return hex;
        };
        EV_INFO << "LIN received id=" << id << " data=" << hexData() << endl;
        emit(receivedSignal, packet);
    }

    void receiveHeader(Packet *packet)
    {
        sampleUpdates();
        transmitting = false;
        auto header = packet->peekDataAsBytes();
        auto pid = header->getByte(1);
        auto id = pid & 0x3f;
        if (frameId < 0 || header->getByte(0) != 0x55 || pid != protectedIdentifier(id) ||
            par("suppressResponse").boolValue() || (id != frameId && !(id == eventId && updated))) {
            delete packet;
            return;
        }
        auto response = data;
        if (eventId >= 0)
            response[0] = protectedIdentifier(frameId);
        auto sum = checksum(pid, response.data(), response.size(), par("classicChecksum"));
        if (par("corruptChecksum").boolValue())
            sum ^= 1;
        response.push_back(sum);
        packet->setName("LIN-frame");
        packet->insertAtBack(makeShared<BytesChunk>(response));
        transmitting = true;
        send(packet, "bus$o");
    }

  protected:
    virtual void initialize() override
    {
        SimpleModule::initialize();
        auto id = par("frameId").intValue();
        auto event = par("eventId").intValue();
        auto values = check_and_cast<cValueArray *>(par("data").objectValue());
        if (id < -1 || id > 59 || values->size() > 8 || ((id == -1) != (values->size() == 0)))
            throw cRuntimeError("Expected frame ID 0..59 with 1..8 bytes or -1 with no data");
        if (event < -1 || event > 59 || (event >= 0 && (event == id || values->size() < 2)))
            throw cRuntimeError("A LIN event publisher requires a distinct event ID and a byte for its unconditional PID");
        frameId = id;
        eventId = event;
        data = readData(par("data").getValue(), values->size());
        updated = par("initiallyUpdated");
        auto samples = check_and_cast<cValueArray *>(par("dataUpdates").objectValue());
        for (int i = 0; i < samples->size(); ++i) {
            auto sample = check_and_cast<cValueMap *>(samples->get(i).objectValue());
            auto time = SimTime(sample->get("time").doubleValueInUnit("s"));
            if (frameId < 0 || time < SIMTIME_ZERO || (!updates.empty() && time < updates.back().time))
                throw cRuntimeError("LIN publisher updates require ordered nonnegative times");
            updates.push_back({time, readData(sample->get("data"), data.size())});
        }
        simtime_t wakeTime = par("wakeTime");
        simtime_t duration = par("wakeDuration");
        if (duration < SimTime(250, SIMTIME_US) || duration > SimTime(5, SIMTIME_MS))
            throw cRuntimeError("LIN wake pulse duration must be from 250 us to 5 ms");
        if (wakeTime >= SIMTIME_ZERO) {
            // The master detects a wake pulse at its trailing edge.
            wake = new cMessage("LIN-wake");
            scheduleAt(wakeTime + duration, wake);
        }
    }

    virtual void handleParameterChange(const char *name) override
    {
        if (name && !strcmp(name, "data")) {
            sampleUpdates();
            updateData(readData(par("data").getValue(), data.size()));
        }
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message == wake) {
            send(wake, "bus$o");
            wake = nullptr;
            return;
        }
        auto packet = check_and_cast<Packet *>(message);
        if (packet->arrivedOn("dataIn")) {
            sampleUpdates();
            updateData(packet->peekDataAsBytes()->getBytes());
        }
        else if (packet->getDataLength() == B(2)) {
            receiveHeader(packet);
            return;
        }
        else
            receiveFrame(packet);
        delete packet;
    }

  public:
    virtual ~LinNode() { cancelAndDelete(wake); }
};

Define_Module(LinNode);

} // namespace inet::lin
