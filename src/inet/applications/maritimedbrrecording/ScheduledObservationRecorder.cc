// SPDX-License-Identifier: LGPL-3.0-or-later

#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <vector>

#include "inet/applications/dtn/BundleEncoding.h"
#include "inet/applications/dtn/BundleUdpCla.h"
#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

using namespace dtn;

/**
 * @ingroup maritime_observations
 *
 * Correlates source, forwarding and delivery events along a scheduled observation path.
 */
class ScheduledObservationRecorder : public cSimpleModule, public cListener
{
  private:
    std::map<int, std::string> components;
    std::map<uint64_t, std::vector<uint8_t>> offered;
    std::map<uint64_t, std::vector<uint8_t>> bundles;
    std::map<std::string, std::set<uint64_t>> seen;
    std::ofstream output;
    bool expectDelivery = false;
    simsignal_t dtnHandoff = SIMSIGNAL_NULL;
    simsignal_t bundleSubmitted = SIMSIGNAL_NULL;
    simsignal_t bundleReceived = SIMSIGNAL_NULL;
    simsignal_t estimateSignal = SIMSIGNAL_NULL;
    RuntimeRangePositionEstimator *estimator = nullptr;

    uint64_t number(const std::vector<uint8_t>& bytes, size_t offset, size_t length) const;
    uint64_t checkObservation(const std::vector<uint8_t>& bytes);
    void captureEstimate();

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, long value, cObject *details) override;
    using cListener::finish;
    virtual void finish() override;

  public:
    virtual ~ScheduledObservationRecorder() override { unsubscribeAll(); }
};

Define_Module(ScheduledObservationRecorder);

uint64_t ScheduledObservationRecorder::number(const std::vector<uint8_t>& bytes, size_t offset, size_t length) const
{
    if (offset > bytes.size() || length > bytes.size() - offset)
        throw cRuntimeError("Truncated scheduled observation");
    uint64_t result = 0;
    for (size_t i = 0; i < length; ++i)
        result = (result << 8) | bytes[offset + i];
    return result;
}

uint64_t ScheduledObservationRecorder::checkObservation(const std::vector<uint8_t>& bytes)
{
    if (bytes.size() != 28 || bytes[0] != 1 || number(bytes, 1, 4) != 42 ||
        number(bytes, 21, 2) != 5 || std::string(bytes.begin() + 23, bytes.end()) != "water")
        throw cRuntimeError("Invalid source observation bytes");
    auto sequence = number(bytes, 5, 8);
    if (sequence >= 4 || number(bytes, 13, 8) != 2430000000ULL + sequence * 2000000000ULL)
        throw cRuntimeError("Invalid source observation identity or creation tick");
    return sequence;
}

void ScheduledObservationRecorder::initialize(int stage)
{
    if (stage == INITSTAGE_LAST) {
        captureEstimate();
        return;
    }
    if (stage != INITSTAGE_LOCAL)
        return;
    expectDelivery = par("expectDelivery");
    output.open(par("outputFile").stringValue(), std::ios::out | std::ios::trunc);
    if (!output)
        throw cRuntimeError("Cannot create scheduled observation capture");
    output << "event,tick,origin,sequence,creation_tick,contact,service_finish_tick,forecast_arrival_tick,wire_bytes,status,x,y,z,expiry_tick\n";
    dtnHandoff = registerSignal("dtnHandoff");
    bundleSubmitted = registerSignal("bundleSubmitted");
    bundleReceived = registerSignal("bundleReceived");
    estimator = dynamic_cast<RuntimeRangePositionEstimator *>(getModuleByPath(par("estimatorModule").stringValue()));
    if (!estimator)
        throw cRuntimeError("Invalid position estimator recorder module");
    estimateSignal = registerSignal("positionEstimateChanged");
    estimator->subscribe(estimateSignal, this);
    for (const char *name : {"sourceModule", "relayModule", "surfaceModule", "gatewayModule",
                             "surfaceClaModule", "relayClaModule", "shoreClaModule", "shoreSinkModule"}) {
        auto module = getModuleByPath(par(name).stringValue());
        if (!module || !components.emplace(module->getId(), name).second)
            throw cRuntimeError("Invalid or repeated scheduled observation recorder module '%s'", name);
        if (std::string(name) == "sourceModule" || std::string(name) == "relayModule")
            module->subscribe(packetSentSignal, this);
        else if (std::string(name) == "surfaceModule" || std::string(name) == "shoreSinkModule")
            module->subscribe(packetReceivedSignal, this);
        else if (std::string(name) == "gatewayModule")
            module->subscribe(dtnHandoff, this);
        else if (std::string(name) == "shoreClaModule")
            module->subscribe(bundleReceived, this);
        else
            module->subscribe(bundleSubmitted, this);
    }
}

void ScheduledObservationRecorder::captureEstimate()
{
    const auto position = estimator->getResult();
    output << "estimate," << simTime().raw() << ",,,,,,,," << static_cast<int>(position.status) << ',';
    if (position.position)
        output << std::setprecision(17) << (*position.position)[0] << ',' << (*position.position)[1] << ',' << (*position.position)[2];
    else
        output << ",,";
    output << ',';
    if (position.expiry)
        output << position.expiry->raw();
    output << '\n';
}

void ScheduledObservationRecorder::receiveSignal(cComponent *source, simsignal_t signal, long, cObject *)
{
    if (source == estimator && signal == estimateSignal)
        captureEstimate();
}

void ScheduledObservationRecorder::receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *details)
{
    auto component = components.find(source->getId());
    if (component == components.end())
        return;
    const auto packet = check_and_cast<const Packet *>(value);
    const auto bytes = packet->peekDataAsBytes()->getBytes();
    const auto& kind = component->second;
    std::vector<uint8_t> observation;
    const BundleScheduledSubmission *submission = nullptr;
    uint64_t sequence = 0;
    if (kind == "sourceModule" || kind == "relayModule" || kind == "surfaceModule") {
        if (bytes.size() < 30 || bytes[0] != 1 || number(bytes, 4, 4) != 42 ||
            number(bytes, 28, 2) != bytes.size() - 30)
            throw cRuntimeError("Invalid DBR observation packet");
        observation.assign(bytes.begin() + 30, bytes.end());
        sequence = checkObservation(observation);
        if (number(bytes, 8, 8) != sequence || number(bytes, 16, 8) != number(observation, 13, 8))
            throw cRuntimeError("DBR identity or creation tick changed");
        if (kind == "sourceModule") {
            if (simTime().raw() != static_cast<int64_t>(number(observation, 13, 8)) ||
                !offered.emplace(sequence, observation).second)
                throw cRuntimeError("Duplicate or mistimed offered observation");
        }
    }
    else if (kind == "gatewayModule" || kind == "shoreSinkModule") {
        observation = bytes;
        sequence = checkObservation(observation);
    }
    else {
        auto decoded = BundleEncoding::decode(bytes, 1000 + simTime().raw() / SimTime(1, SIMTIME_MS).raw());
        if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.primary.source != "dtn://surface/" ||
            decoded.primary.destination != "dtn://shore/app")
            throw cRuntimeError("Invalid bundle on scheduled path");
        observation.assign(bytes.begin() + decoded.payloadOffset, bytes.begin() + decoded.payloadOffset + decoded.payloadLength);
        sequence = checkObservation(observation);
        if (kind == "surfaceClaModule") {
            if (!bundles.emplace(sequence, bytes).second)
                throw cRuntimeError("Duplicate scheduled first-hop bundle");
        }
        else if (!bundles.count(sequence) || bundles.at(sequence) != bytes)
            throw cRuntimeError("Scheduled forwarding changed bundle bytes");
        if (kind != "shoreClaModule") {
            submission = dynamic_cast<const BundleScheduledSubmission *>(details);
            const char *expected = kind == "surfaceClaModule" ? "surface-relay" : "relay-shore";
            if (!submission || submission->contactId != expected || submission->start != simTime())
                throw cRuntimeError("Wrong scheduled contact selection");
        }
    }
    if (!offered.count(sequence) || offered.at(sequence) != observation)
        throw cRuntimeError("Observation bytes differ from source");
    if (!seen[kind].insert(sequence).second)
        throw cRuntimeError("Duplicate scheduled observation path event");
    output << kind << ',' << simTime().raw() << ",42," << sequence << ','
           << number(observation, 13, 8) << ',';
    if (submission)
        output << submission->contactId << ',' << submission->finish.raw() << ',' << submission->arrival.raw();
    else
        output << ",,";
    output << ',' << bytes.size() << ",,,,,\n";
}

void ScheduledObservationRecorder::finish()
{
    const std::set<uint64_t> all = {0, 1, 2, 3};
    const std::set<uint64_t> expected = expectDelivery ? std::set<uint64_t>{1, 3} : std::set<uint64_t>{};
    if (seen["sourceModule"] != all)
        throw cRuntimeError("Four offered observations were not recorded");
    for (const char *name : {"relayModule", "surfaceModule", "gatewayModule", "surfaceClaModule",
                             "relayClaModule", "shoreClaModule", "shoreSinkModule"})
        if (seen[name] != expected)
            throw cRuntimeError("Missing or unexpected observation at %s", name);
    output << "finish," << simTime().raw() << ",,,,,,,,,,,,\n";
    output.close();
    if (!output)
        throw cRuntimeError("Failed to write scheduled observation capture");
}

} // namespace inet
