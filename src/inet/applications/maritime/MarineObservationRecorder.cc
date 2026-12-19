// SPDX-License-Identifier: LGPL-3.0-or-later

#include <fstream>
#include <locale>
#include <map>
#include <set>

#include "inet/applications/maritime/MarineObservationSink.h"
#include "inet/applications/maritime/MarineObservationSource.h"
#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"

namespace inet {

static simsignal_t observationRefusedSignal = cComponent::registerSignal("observationRefused");

/**
 * @ingroup maritime_observations
 *
 * Records packet events and independent sink totals for an observation experiment.
 */
class MarineObservationRecorder : public cSimpleModule, public cListener
{
  private:
    std::map<int, uint32_t> sources;
    std::map<int, size_t> relays;
    simsignal_t dtnHandoff = SIMSIGNAL_NULL;
    int sinkId = -1;
    std::ofstream output;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    using cListener::finish;
    virtual void finish() override;
    virtual void receiveSignal(cComponent *component, simsignal_t signal, cObject *value, cObject *details) override;

  public:
    virtual ~MarineObservationRecorder() override;
};

Define_Module(MarineObservationRecorder);

MarineObservationRecorder::~MarineObservationRecorder()
{
    unsubscribeAll();
}

void MarineObservationRecorder::initialize(int stage)
{
    if (stage != INITSTAGE_LOCAL)
        return;
    auto sink = dynamic_cast<MarineObservationSink *>(getModuleByPath(par("sinkModule").stringValue()));
    if (!sink)
        throw cRuntimeError("sinkModule must refer to a MarineObservationSink");
    std::set<uint32_t> origins;
    cStringTokenizer tokens(par("sourceModules").stringValue());
    while (tokens.hasMoreTokens()) {
        const char *path = tokens.nextToken();
        auto source = dynamic_cast<MarineObservationSource *>(getModuleByPath(path));
        if (!source)
            throw cRuntimeError("'%s' must refer to a MarineObservationSource", path);
        auto origin = source->par("sourceId").intValue();
        if (origin <= 0 || origin > UINT32_MAX || !origins.insert(static_cast<uint32_t>(origin)).second)
            throw cRuntimeError("Source IDs must be distinct nonzero uint32 values");
        sources.emplace(source->getId(), static_cast<uint32_t>(origin));
    }
    if (sources.empty())
        throw cRuntimeError("Specify at least one observation source");
    output.imbue(std::locale::classic());
    output.open(par("outputFile").stringValue(), std::ios::out | std::ios::trunc);
    if (!output)
        throw cRuntimeError("Cannot create observation capture '%s'", par("outputFile").stringValue());
    output << "kind,origin,timeSeconds,recordHex,total\n";
    for (const auto& entry : sources) {
        output << "source," << entry.second << ",,,\n";
        auto component = getSimulation()->getComponent(entry.first);
        component->subscribe(packetSentSignal, this);
        component->subscribe(observationRefusedSignal, this);
    }
    sinkId = sink->getId();
    sink->subscribe(packetReceivedSignal, this);
    cStringTokenizer intermediates(par("relayModules").stringValue());
    while (intermediates.hasMoreTokens()) {
        const char *path = intermediates.nextToken();
        auto relay = getModuleByPath(path);
        if (!relay || sources.count(relay->getId()) || relay == sink ||
            !relays.emplace(relay->getId(), relays.size()).second)
            throw cRuntimeError("Expected a distinct intermediate application at '%s'", path);
        dtnHandoff = registerSignal("dtnHandoff");
        relay->subscribe(packetReceivedSignal, this);
        relay->subscribe(packetSentSignal, this);
        relay->subscribe(dtnHandoff, this);
    }
}

void MarineObservationRecorder::receiveSignal(cComponent *component, simsignal_t signal, cObject *value, cObject *)
{
    auto id = component->getId();
    auto source = sources.find(id);
    auto relay = relays.find(id);
    if (source == sources.end() && relay == relays.end() && id != sinkId)
        return;
    auto packet = check_and_cast<Packet *>(value);
    Ptr<const BytesChunk> wire;
    try {
        wire = packet->peekDataAsBytes();
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Observation capture skipped a record: " << error.what() << endl;
        return;
    }
    if (source != sources.end())
        output << (signal == observationRefusedSignal ? "refused," : "sent,") << source->second << ",";
    else if (relay != relays.end())
        output << (signal == packetReceivedSignal ? "ingress" : signal == dtnHandoff ? "bundle" : "egress")
               << relay->second << ",,";
    else
        output << "received,,";
    output << simTime().str() << ",";
    static constexpr char hex[] = "0123456789abcdef";
    for (uint8_t byte : wire->getBytes())
        output << hex[byte >> 4] << hex[byte & 15];
    output << ",\n";
}

void MarineObservationRecorder::finish()
{
    for (const auto& entry : sources) {
        if (auto source = dynamic_cast<MarineObservationSource *>(getSimulation()->getComponent(entry.first)))
            output << "sourceTotal," << entry.second << ",,," << source->getGeneratedCount() << "\n";
    }
    if (auto sink = dynamic_cast<MarineObservationSink *>(getSimulation()->getComponent(sinkId)))
        output << "sinkTotal,,,," << sink->getReceivedCount() << "\n";
    output << "finished,," << simTime().str() << ",,\n";
    output.close();
    if (!output)
        throw cRuntimeError("Failed to write observation capture");
}

} // namespace inet
