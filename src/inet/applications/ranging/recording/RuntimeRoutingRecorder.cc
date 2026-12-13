// SPDX-License-Identifier: LGPL-3.0-or-later

#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <string>

#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

namespace inet {

using namespace physicallayer;

/**
 * @ingroup maritime_underwater
 *
 * Records routing decisions and observations during runtime underwater forwarding experiments.
 */
class RuntimeRoutingRecorder : public cSimpleModule, public cListener
{
  private:
    std::ofstream output;
    std::map<int, std::string> forwarders;
    std::map<int, std::string> radios;
    RuntimeRangePositionEstimator *estimator = nullptr;
    simsignal_t estimateSignal = SIMSIGNAL_NULL;

    void captureEstimate();
    void addRadios(const char *paths, const char *kind);

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, long value, cObject *details) override;
    using cListener::finish;
    virtual void finish() override;

  public:
    virtual ~RuntimeRoutingRecorder() override { unsubscribeAll(); }
};

Define_Module(RuntimeRoutingRecorder);

void RuntimeRoutingRecorder::addRadios(const char *paths, const char *kind)
{
    cStringTokenizer tokens(paths);
    while (tokens.hasMoreTokens()) {
        const char *path = tokens.nextToken();
        auto module = getModuleByPath(path);
        if (!module || !radios.emplace(module->getId(), kind).second)
            throw cRuntimeError("Invalid or repeated recorder radio '%s'", path);
        module->subscribe(transmissionStartedSignal, this);
        module->subscribe(transmissionEndedSignal, this);
    }
}

void RuntimeRoutingRecorder::initialize(int stage)
{
    if (stage == INITSTAGE_LAST) {
        captureEstimate();
        return;
    }
    if (stage != INITSTAGE_LOCAL)
        return;
    output.imbue(std::locale::classic());
    output.open(par("outputFile").stringValue(), std::ios::out | std::ios::trunc);
    if (!output)
        throw cRuntimeError("Cannot create runtime routing capture");
    output << "event,tick,node,origin,sequence,created_tick,status,x,y,z,oldest_tick,expiry_tick,tx_id,bytes\n";
    for (auto parameter : {"sourceModule", "relayModule", "sinkModule"}) {
        auto module = getModuleByPath(par(parameter).stringValue());
        if (!module || !forwarders.emplace(module->getId(), parameter).second)
            throw cRuntimeError("Invalid or repeated recorder forwarder '%s'", parameter);
        module->subscribe(packetSentSignal, this);
        module->subscribe(packetReceivedSignal, this);
    }
    estimator = dynamic_cast<RuntimeRangePositionEstimator *>(getModuleByPath(par("estimatorModule").stringValue()));
    if (!estimator)
        throw cRuntimeError("Recorder estimatorModule must name a runtime position estimator");
    estimateSignal = registerSignal("positionEstimateChanged");
    estimator->subscribe(estimateSignal, this);
    addRadios(par("rangingRadioModules").stringValue(), "ranging");
    addRadios(par("ipRadioModules").stringValue(), "ip");
}

void RuntimeRoutingRecorder::captureEstimate()
{
    const auto result = estimator->getResult();
    output << "estimate," << simTime().raw() << ",relay,,,,"
           << static_cast<int>(result.status) << ',';
    if (result.position)
        output << std::setprecision(17) << (*result.position)[0] << ',' << (*result.position)[1] << ',' << (*result.position)[2];
    else
        output << ",,";
    output << ',';
    if (result.oldest)
        output << result.oldest->raw();
    output << ',';
    if (result.expiry)
        output << result.expiry->raw();
    output << ",,\n";
}

void RuntimeRoutingRecorder::receiveSignal(cComponent *source, simsignal_t signal, long, cObject *)
{
    if (source == estimator && signal == estimateSignal)
        captureEstimate();
}

void RuntimeRoutingRecorder::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *)
{
    auto forwarder = forwarders.find(source->getId());
    if (forwarder != forwarders.end() && (signal == packetSentSignal || signal == packetReceivedSignal)) {
        const auto packet = check_and_cast<const Packet *>(value);
        const auto bytes = packet->peekDataAsBytes()->getBytes();
        if (bytes.size() < 24 || bytes[0] != 1)
            throw cRuntimeError("Invalid underwater observation capture");
        auto read = [&](size_t offset, size_t count) {
            uint64_t result = 0;
            for (size_t i = 0; i < count; ++i)
                result = (result << 8) | bytes[offset + i];
            return result;
        };
        output << (signal == packetSentSignal ? "sent" : "received") << ',' << simTime().raw() << ','
               << forwarder->second << ',' << read(4, 4) << ',' << read(8, 8) << ',' << read(16, 8)
               << ",,,,,,,,\n";
    }
    auto radio = radios.find(source->getId());
    if (radio != radios.end() && (signal == transmissionStartedSignal || signal == transmissionEndedSignal)) {
        const auto transmission = check_and_cast<const ITransmission *>(value);
        const auto module = check_and_cast<cModule *>(source);
        output << (signal == transmissionStartedSignal ? "tx_start" : "tx_end") << ','
               << simTime().raw() << ',' << radio->second << '/' << module->getFullPath()
               << ",,,,,,,,,," << transmission->getId() << ','
               << B(transmission->getPacket()->getDataLength()).get() << '\n';
    }
}

void RuntimeRoutingRecorder::finish()
{
    output << "finish," << simTime().raw() << ",,,,,,,,,,,,\n";
    output.close();
    if (!output)
        throw cRuntimeError("Failed to write runtime routing capture");
}

} // namespace inet
