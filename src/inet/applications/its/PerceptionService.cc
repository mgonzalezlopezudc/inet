//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>
#include <memory>

#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

/**
 * Periodic pedestrian and ideal sensor reports on private single-hop BTP-B
 * ports. The format is documented in examples/automotive/awareness.
 */
class PerceptionService : public SimpleModule, public BtpSocket::ICallback
{
  protected:
    static constexpr uint8_t formatVersion = 1;
    static constexpr int maxObjects = 48;
    static constexpr int headerBytes = 15;
    static constexpr int objectBytes = 20;
    BtpSocket socket;
    cMessage *sampleTimer = nullptr;
    uint32_t stationId = 0;
    int port = 0;
    bool collective = false;
    simtime_t interval;
    double sensorRange = 0;
    opp_component_ptr<IMobility> mobility;
    std::vector<opp_component_ptr<IMobility>> targets;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage != INITSTAGE_LAST)
            return;
        const auto service = par("service").stdstringValue();
        const auto id = par("stationId").intValue();
        const auto localPort = par("port").intValue();
        if ((service != "vam" && service != "cpm") || id < 0 || id > UINT32_MAX || localPort < 1 || localPort > UINT16_MAX)
            throw cRuntimeError("Invalid perception service, station identifier or port");
        stationId = id;
        port = localPort;
        collective = service == "cpm";
        socket.setOutputGate(gate("lowerLayerOut"));
        socket.setCallback(this);
        socket.bind(port);
        if (!par("generationEnabled"))
            return;

        mobility = getModuleFromPar<IMobility>(par("mobilityModule"), this);
        interval = par("interval");
        const simtime_t delay = par("startDelay");
        sensorRange = par("sensorRange");
        if (interval <= SIMTIME_ZERO || delay < SIMTIME_ZERO || !std::isfinite(sensorRange) || sensorRange < 0)
            throw cRuntimeError("Invalid perception interval, start delay or sensor range");
        for (const auto& path : cStringTokenizer(par("observedMobilityModules")).asVector()) {
            auto target = dynamic_cast<IMobility *>(getModuleByPath(path.c_str()));
            if (!collective || targets.size() == maxObjects || !target || target == mobility.get())
                throw cRuntimeError("Expected up to %d CPM mobility targets, invalid entry '%s'", maxObjects, path.c_str());
            for (const auto& other : targets)
                if (other.get() == target)
                    throw cRuntimeError("Duplicate CPM mobility target '%s'", path.c_str());
            targets.emplace_back(target);
        }
        sampleTimer = new cMessage("samplePerception");
        scheduleAfter(delay, sampleTimer);
    }

    // Offset binary avoids a signed conversion on the receiving platform.
    static uint32_t encodeComponent(double value)
    {
        double scaled = std::round(value * 100) - INT32_MIN;
        if (!std::isfinite(scaled) || scaled < 0 || scaled > UINT32_MAX)
            throw cRuntimeError("Perception component %g exceeds 32-bit centimetre range", value);
        return static_cast<uint32_t>(scaled);
    }

    static double decodeComponent(MemoryInputStream& in)
    {
        return (static_cast<int64_t>(in.readUint32Be()) + INT32_MIN) / 100.0;
    }

    static void writeObject(MemoryOutputStream& out, uint32_t id, IMobility& source)
    {
        const auto position = source.getCurrentPosition();
        const auto velocity = source.getCurrentVelocity();
        out.writeUint32Be(id);
        out.writeUint32Be(encodeComponent(position.x));
        out.writeUint32Be(encodeComponent(position.y));
        out.writeUint32Be(encodeComponent(velocity.x));
        out.writeUint32Be(encodeComponent(velocity.y));
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message != sampleTimer) {
            socket.processMessage(message);
            return;
        }
        MemoryOutputStream objects;
        if (collective) {
            const auto origin = mobility->getCurrentPosition();
            for (size_t i = 0; i < targets.size(); ++i) {
                if (targets[i] && targets[i]->getCurrentPosition().distance(origin) <= sensorRange)
                    writeObject(objects, i + 1, *targets[i]);
            }
        }
        else
            writeObject(objects, stationId, *mobility);

        MemoryOutputStream out;
        out.writeUint8(formatVersion);
        out.writeUint8(collective ? 2 : 1);
        out.writeUint32Be(stationId);
        out.writeUint64Be(simTime().inUnit(SIMTIME_MS));
        out.writeUint8(objects.getData().size() / objectBytes);
        if (!objects.getData().empty())
            out.writeBytes(objects.getData());
        auto packet = new Packet(collective ? "ExperimentalCPM" : "ExperimentalVAM", makeShared<BytesChunk>(out.getData()));
        packet->addTag<GeoNetworkingReq>()->setLifetime(SimTime(1));
        socket.prepareDatagram(packet, port);
        static const simsignal_t reportSubmittedSignal = registerSignal("reportSubmitted");
        emit(reportSubmittedSignal, packet);
        socket.send(packet);
        scheduleAfter(interval, sampleTimer);
    }

    virtual void socketDataArrived(BtpSocket *, Packet *packet, const BtpInd& btp) override
    {
        std::unique_ptr<Packet> owned(packet);
        const auto geo = packet->findTag<GeoNetworkingInd>();
        if (btp.getInteractive() || btp.getDestinationPort() != port || !geo || geo->getGeoBroadcast() ||
            packet->getDataLength() < B(headerBytes))
            return;
        const auto payload = packet->peekDataAsBytes();
        MemoryInputStream in(payload->getBytes());
        if (in.readUint8() != formatVersion || in.readUint8() != (collective ? 2 : 1))
            return;
        const auto sender = in.readUint32Be();
        const auto generated = in.readUint64Be();
        const auto count = in.readUint8();
        if (generated > static_cast<uint64_t>(simTime().inUnit(SIMTIME_MS)) || count > maxObjects ||
            (!collective && count != 1) || packet->getDataLength() != B(headerBytes + objectBytes * count))
            return;
        static const simsignal_t reportReceivedSignal = registerSignal("reportReceived");
        static const simsignal_t reportAgeSignal = registerSignal("reportAge");
        static const simsignal_t reportedObjectsSignal = registerSignal("reportedObjects");
        static const simsignal_t objectIdSignal = registerSignal("objectId");
        static const simsignal_t objectXSignal = registerSignal("objectX");
        static const simsignal_t objectYSignal = registerSignal("objectY");
        static const simsignal_t objectSpeedSignal = registerSignal("objectSpeed");
        EV_INFO << "Received " << packet->getName() << " from station " << sender << " with " << int(count) << " objects\n";
        emit(reportReceivedSignal, packet);
        emit(reportAgeSignal, simTime() - SimTime(static_cast<int64_t>(generated), SIMTIME_MS));
        emit(reportedObjectsSignal, static_cast<long>(count));
        for (int i = 0; i < count; ++i) {
            emit(objectIdSignal, static_cast<long>(in.readUint32Be()));
            emit(objectXSignal, decodeComponent(in));
            emit(objectYSignal, decodeComponent(in));
            const auto vx = decodeComponent(in);
            const auto vy = decodeComponent(in);
            emit(objectSpeedSignal, std::hypot(vx, vy));
        }
    }

  public:
    virtual ~PerceptionService() { cancelAndDelete(sampleTimer); }
};

Define_Module(PerceptionService);

} // namespace inet
