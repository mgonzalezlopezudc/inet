// SPDX-License-Identifier: LGPL-3.0-or-later

#include <fstream>
#include <locale>
#include <map>
#include <set>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationSink.h"
#include "inet/applications/maritime/MarineObservationSource.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/applications/maritimevde/MarineBearerEvent.h"
#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/contract/IInterfaceTable.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Correlates gateway service events with observation identities observed at one sink.
 */
class MarineBearerRecorder : public cSimpleModule, public cListener
{
  private:
    std::map<int, uint32_t> sources;
    int gatewayId = -1;
    int sinkId = -1;
    std::ofstream output;
    simsignal_t refusedSignal = registerSignal("observationRefused");
    simsignal_t handoffSignal = registerSignal("bearerHandoff");
    simsignal_t completionSignal = registerSignal("bearerCompletion");
    simsignal_t queueSignal = registerSignal("queueLength");

    static const char *bearerName(marineobservation::BearerId bearer);
    static std::string hexWire(const Ptr<const Chunk>& wire);
    void writeRow(const char *event, const std::string& sourceId = "", const std::string& sequence = "",
            const char *bearer = "", const std::string& request = "", const std::string& result = "",
            const std::string& wire = "", const std::string& readyMask = "");
    const char *sourceBearer(cComponent *component, const Packet *packet, unsigned& mask) const;
    void recordPacket(const char *event, const char *bearer, Packet *packet, const std::string& ready = "");

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    using cListener::finish;
    virtual void finish() override;
    virtual void receiveSignal(cComponent *component, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void receiveSignal(cComponent *component, simsignal_t signal, intval_t value, cObject *details) override;

  public:
    virtual ~MarineBearerRecorder() override { unsubscribeAll(); }
};

Define_Module(MarineBearerRecorder);

const char *MarineBearerRecorder::bearerName(marineobservation::BearerId bearer)
{
    switch (bearer) {
        case marineobservation::BearerId::ACOUSTIC: return "acoustic";
        case marineobservation::BearerId::OPTICAL: return "optical";
        case marineobservation::BearerId::UDP: return "udp";
        case marineobservation::BearerId::TER: return "ter";
        case marineobservation::BearerId::SAT: return "sat";
        case marineobservation::BearerId::DTN: return "dtn";
    }
    throw cRuntimeError("Unknown bearer in observation capture");
}

std::string MarineBearerRecorder::hexWire(const Ptr<const Chunk>& wire)
{
    Packet packet("captured observation", wire);
    const auto data = packet.peekDataAsBytes();
    static constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(data->getBytes().size() * 2);
    for (auto byte : data->getBytes()) {
        result.push_back(hex[byte >> 4]);
        result.push_back(hex[byte & 15]);
    }
    return result;
}

void MarineBearerRecorder::writeRow(const char *event, const std::string& sourceId, const std::string& sequence,
        const char *bearer, const std::string& request, const std::string& result, const std::string& wire,
        const std::string& readyMask)
{
    output << event << ',' << simTime().raw() << ',' << SimTime::getScaleExp() << ',' << sourceId << ',' << sequence << ','
           << bearer << ',' << request << ',' << result << ',' << wire << ',' << readyMask << '\n';
    if (!output)
        throw cRuntimeError("Failed to write observation bearer capture");
}

void MarineBearerRecorder::initialize(int stage)
{
    if (stage != INITSTAGE_LOCAL)
        return;
    auto gateway = dynamic_cast<MarineMultiBearerGateway *>(getModuleByPath(par("gatewayModule").stringValue()));
    auto sink = dynamic_cast<MarineObservationSink *>(getModuleByPath(par("sinkModule").stringValue()));
    if (!gateway || !sink)
        throw cRuntimeError("Configure a marine multi-bearer gateway and final observation sink");
    std::set<uint32_t> origins;
    cStringTokenizer tokens(par("sourceModules").stringValue());
    while (tokens.hasMoreTokens()) {
        auto source = dynamic_cast<MarineObservationSource *>(getModuleByPath(tokens.nextToken()));
        if (!source)
            throw cRuntimeError("Each source path must name a MarineObservationSource");
        auto origin = source->par("sourceId").intValue();
        if (origin <= 0 || origin > UINT32_MAX || !origins.insert(origin).second)
            throw cRuntimeError("Observation source IDs must be distinct and nonzero");
        sources.emplace(source->getId(), origin);
        source->subscribe(packetSentSignal, this);
        source->subscribe(refusedSignal, this);
    }
    if (sources.empty())
        throw cRuntimeError("Specify at least one observation source");
    gatewayId = gateway->getId();
    sinkId = sink->getId();
    gateway->subscribe(packetReceivedSignal, this);
    gateway->subscribe(handoffSignal, this);
    gateway->subscribe(completionSignal, this);
    gateway->subscribe(queueSignal, this);
    sink->subscribe(packetReceivedSignal, this);
    output.imbue(std::locale::classic());
    output.open(par("outputFile").stringValue(), std::ios::out | std::ios::trunc);
    if (!output)
        throw cRuntimeError("Cannot create observation bearer capture '%s'", par("outputFile").stringValue());
    output << "event,time_ticks,scale_exp,source_id,sequence,bearer,request_id,result,wire_hex,ready_mask\n";
    writeRow("queue", "", "", "", "", "0");
}

const char *MarineBearerRecorder::sourceBearer(cComponent *component, const Packet *packet, unsigned& mask) const
{
    auto source = check_and_cast<MarineObservationSource *>(component);
    auto tag = packet->findTag<InterfaceReq>();
    auto table = L3AddressResolver().interfaceTableOf(getContainingNode(source));
    auto acoustic = table->findInterfaceByName(source->par("acousticInterface").stringValue());
    auto optical = table->findInterfaceByName(source->par("opticalInterface").stringValue());
    if (!tag || !acoustic || !optical)
        throw cRuntimeError("Source bearer capture requires both configured interfaces and an interface request");
    // Check the physical opportunities independently at the packet signal.
    const auto bytes = packet->getDataLength().get<B>() + 28;
    auto ready = [bytes](const NetworkInterface *interface) {
        return interface->isUp() && interface->hasCarrier() && !interface->getIpv4Address().isUnspecified() &&
               (interface->getMtu() == 0 || bytes <= interface->getMtu());
    };
    auto windows = marineobservation::readAvailability(source->par("opticalAvailability").stringValue());
    bool open = marineobservation::getNextServiceTime(simTime(), simTime(), windows) == simTime();
    mask = (ready(acoustic) ? 1u : 0u) | (open && ready(optical) ? 2u : 0u);
    if (tag->getInterfaceId() == acoustic->getInterfaceId())
        return "acoustic";
    if (tag->getInterfaceId() == optical->getInterfaceId())
        return "optical";
    throw cRuntimeError("Source bearer capture saw an unexpected interface");
}

void MarineBearerRecorder::recordPacket(const char *event, const char *bearer, Packet *packet, const std::string& ready)
{
    simtime_t created;
    auto header = MarineObservationCodec::readHeader(*packet, MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES, simTime(), created);
    if (!header)
        throw cRuntimeError("Observation bearer capture received a malformed record");
    writeRow(event, std::to_string(header->getSourceId()), std::to_string(header->getSequence()), bearer,
            "", "", hexWire(packet->peekData()), ready);
}

void MarineBearerRecorder::receiveSignal(cComponent *component, simsignal_t signal, cObject *value, cObject *)
{
    auto id = component->getId();
    if (sources.count(id) && (signal == packetSentSignal || signal == refusedSignal)) {
        auto packet = check_and_cast<Packet *>(value);
        if (signal == refusedSignal)
            recordPacket("refused", "", packet);
        else {
            unsigned mask = 0;
            auto bearer = sourceBearer(component, packet, mask);
            recordPacket("sent", bearer, packet, std::to_string(mask));
        }
    }
    else if (signal == packetReceivedSignal && (id == gatewayId || id == sinkId))
        recordPacket(id == gatewayId ? "admission" : "receipt", "", check_and_cast<Packet *>(value));
    else if (id == gatewayId && (signal == handoffSignal || signal == completionSignal)) {
        auto event = check_and_cast<MarineBearerEvent *>(value);
        writeRow(signal == handoffSignal ? "handoff" : "completion", std::to_string(event->sourceId),
                std::to_string(event->sequence), bearerName(event->bearer),
                event->requestId ? std::to_string(*event->requestId) : "",
                event->result ? std::to_string(*event->result) : "",
                event->wire ? hexWire(event->wire) : "",
                signal == handoffSignal ? std::to_string(event->readyMask) : "");
    }
}

void MarineBearerRecorder::receiveSignal(cComponent *component, simsignal_t signal, intval_t value, cObject *)
{
    if (component->getId() == gatewayId && signal == queueSignal)
        writeRow("queue", "", "", "", "", std::to_string(value));
}

void MarineBearerRecorder::finish()
{
    for (const auto& entry : sources) {
        auto source = check_and_cast<MarineObservationSource *>(getSimulation()->getComponent(entry.first));
        writeRow("sourceTotal", std::to_string(entry.second), "", "", "", std::to_string(source->getGeneratedCount()));
    }
    auto sink = check_and_cast<MarineObservationSink *>(getSimulation()->getComponent(sinkId));
    writeRow("sinkTotal", "", "", "", "", std::to_string(sink->getReceivedCount()));
    writeRow("finished");
    output.close();
    if (!output)
        throw cRuntimeError("Failed to close observation bearer capture");
}

} // namespace inet
