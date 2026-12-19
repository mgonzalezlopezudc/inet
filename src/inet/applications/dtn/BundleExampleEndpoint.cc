//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <memory>
#include <optional>

#include "inet/applications/dtn/BundleErasureCode.h"
#include "inet/applications/dtn/BundleRequest_m.h"
#include "inet/applications/dtn/BundleUdpCla.h"
#include "inet/common/SimpleModule.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Exercises local bundle registration, submission and delivery for simulation scenarios.
 */
class BundleExampleEndpoint : public SimpleModule
{
  private:
    cMessage *action = nullptr;
    std::string role;
    std::optional<simtime_t> requestedAt;
    std::optional<simtime_t> deliveredAt;
    uint64_t acceptedCreationMs = 0;
    uint64_t acceptedSequence = 0;
    uint64_t deliveredCreationMs = 0;
    uint64_t deliveredSequence = 0;
    BundleErasureCode::Bytes payload;
    BundleErasureCode decoder;
    std::string order;
    unsigned int acceptedMask = 0;
    unsigned int receivedMask = 0;
    unsigned int recoveryMask = 0;
    struct BatchRecord {
        BundleErasureCode::Bytes bytes;
        BundleErasureCode decoder;
        unsigned int received = 0;
        unsigned int recovered = 0;
    };
    std::vector<BatchRecord> batch;
    std::vector<bool> replies;
    size_t acceptedSymbols = 0;
    size_t refusedSymbols = 0;

    void submitBatch()
    {
        // Reserve a decodable pair for each selected record before spending
        // remaining slots on a third symbol, in configured priority order.
        size_t budget = par("symbolBudget").intValue() < 0 ? batch.size() * order.size() : par("symbolBudget").intValue();
        auto modules = cStringTokenizer(par("forecastModules").stringValue()).asVector();
        if (!modules.empty()) {
            std::vector<simtime_t> ready(std::min(budget, batch.size() * order.size()), simTime());
            // BPv7 creation times are truncated to milliseconds. The first
            // expired instant is the millisecond after the lifetime ends.
            auto created = simTime().inUnit(SIMTIME_MS);
            auto lifetime = par("lifetimeMs").intValue();
            if (lifetime >= SimTime::getMaxTime().inUnit(SIMTIME_MS) - created)
                throw cRuntimeError("Batch expiry exceeds the simulation time domain");
            auto expiry = SimTime(created + lifetime + 1, SIMTIME_MS);
            for (const auto& module : modules) {
                auto cla = check_and_cast<BundleUdpCla *>(getModuleByPath(module.c_str()));
                ready = cla->forecastArrivals(par("destination").stringValue(), ready, par("forecastHopDelay"), expiry);
            }
            budget = ready.size();
            recordScalar("forecastSlots", budget);
        }
        size_t records = std::min(batch.size(), budget / 2);
        size_t extra = order.size() == 3 ? std::min(records, budget - 2 * records) : 0;
        replies.resize(2 * records + extra);
        std::vector<BundleErasureCode::Symbols> symbols;
        for (size_t i = 0; i < records; i++)
            symbols.push_back(BundleErasureCode::encode(batch[i].bytes));
        size_t request = 0;
        bool interleave = par("batchSchedule").stdstringValue() == "interleave";
        for (size_t position = 0; position < records * order.size(); position++) {
            size_t i = interleave ? position % records : position / order.size();
            size_t round = interleave ? position / records : position % order.size();
            if (round == 2 && i >= extra)
                continue;
            auto& symbol = symbols[i][order[round] - '0'];
            // Version 2 wraps a complete version 1 symbol with a batch-local record index.
            symbol.insert(symbol.begin(), {2, static_cast<uint8_t>(i)});
            submit(++request, symbol);
        }
    }

    void receiveBatch(const BundleDelivery& delivery)
    {
        if (delivery.getAduArraySize() < 7 || delivery.getAdu(0) != 2 || delivery.getAdu(1) >= batch.size())
            throw cRuntimeError("Invalid batch symbol header");
        auto& record = batch[delivery.getAdu(1)];
        BundleErasureCode::Bytes symbol(delivery.getAduArraySize() - 2);
        for (size_t i = 0; i < symbol.size(); i++)
            symbol[i] = delivery.getAdu(i + 2);
        auto decoded = record.decoder.receive(symbol);
        record.received |= 1U << symbol[1];
        if (decoded) {
            if (record.recovered || *decoded != record.bytes)
                throw cRuntimeError("Reconstructed batch record does not match the example payload");
            record.recovered = record.received;
        }
    }

    void submit(uint64_t requestId, const BundleErasureCode::Bytes& data)
    {
        auto request = new BundleRequest("sample observation");
        request->setProducerId("sample");
        request->setDestination(par("destination").stringValue());
        request->setRequestId(requestId);
        request->setLifetimeMs(par("lifetimeMs").intValue());
        request->setAduArraySize(data.size());
        for (size_t i = 0; i < data.size(); i++)
            request->setAdu(i, data[i]);
        send(request, "requestOut");
    }

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            role = par("role").stringValue();
            const auto text = par("codedPayload").stdstringValue();
            if (text.size() > UINT16_MAX)
                throw cRuntimeError("Example coded payload exceeds the 16-bit record length");
            payload.assign(text.begin(), text.end());
            order = par("symbolOrder").stdstringValue();
            const auto records = par("codedBatch").stdstringValue();
            if (*par("forecastModules").stringValue() && (records.empty() || role != "produce"))
                throw cRuntimeError("A batch forecast requires a producer with coded records");
            if (par("symbolBudget").intValue() < -1 || (records.empty() && par("symbolBudget").intValue() != -1))
                throw cRuntimeError("A symbol budget requires a coded batch and must be at least -1");
            if (!records.empty()) {
                if (!payload.empty())
                    throw cRuntimeError("Choose either codedBatch or codedPayload");
                size_t start = 0;
                while (true) {
                    auto end = records.find('|', start);
                    auto bytes = records.substr(start, end - start);
                    if (bytes.empty() || bytes.size() > UINT16_MAX || batch.size() == 256)
                        throw cRuntimeError("Expected up to 256 nonempty 16-bit batch records");
                    batch.push_back({BundleErasureCode::Bytes(bytes.begin(), bytes.end())});
                    if (end == std::string::npos)
                        break;
                    start = end + 1;
                }
            }
            if ((!payload.empty() || !batch.empty()) && role == "produce") {
                auto sorted = order;
                std::sort(sorted.begin(), sorted.end());
                if (sorted != "01" && sorted != "012")
                    throw cRuntimeError("symbolOrder must permute 01 or 012");
            }
            if (par("lifetimeMs").intValue() < 0)
                throw cRuntimeError("Example bundle lifetime cannot be negative");
            if (SimTime::getScaleExp() != -9)
                throw cRuntimeError("Bundle example requires nanosecond simulation ticks");
            action = new cMessage("activate example endpoint");
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER) {
            if (role == "produce")
                scheduleAt(par("startTime"), action);
            else if (role == "consume")
                scheduleAt(simTime(), action);
        }
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == action) {
            if (role == "produce") {
                requestedAt = simTime();
                if (!batch.empty())
                    submitBatch();
                else if (payload.empty())
                    submit(1, {0xaa});
                else {
                    auto symbols = BundleErasureCode::encode(payload);
                    for (char index : order)
                        submit(index - '0' + 1, symbols[index - '0']);
                }
            }
            else {
                auto registration = new BundleRegistration("example consumer");
                registration->setEndpoint(par("destination").stringValue());
                registration->setActive(true);
                send(registration, "registrationOut");
            }
        }
        else {
            const std::unique_ptr<cMessage> owner(msg);
            if (auto result = dynamic_cast<BundleRequestResult *>(msg)) {
                const auto id = result->getRequestId();
                if (!batch.empty()) {
                    if (role != "produce" || !id || id > replies.size() || replies[id - 1])
                        throw cRuntimeError("Unexpected batch submission result");
                    replies[id - 1] = true;
                    if (result->getOutcome() == BUNDLE_FULL)
                        refusedSymbols++;
                    else if (result->getOutcome() == BUNDLE_ACCEPTED && std::string(result->getSource()) == par("expectedSource").stringValue())
                        acceptedSymbols++;
                    else
                        throw cRuntimeError("Unexpected batch admission outcome");
                    return;
                }
                if (role != "produce" || !requestedAt || id < 1 || id > (payload.empty() ? 1 : order.size()) ||
                    result->getOutcome() != BUNDLE_ACCEPTED || (acceptedMask & (1U << (id - 1))) ||
                    std::string(result->getSource()) != par("expectedSource").stringValue())
                    throw cRuntimeError("Example bundle request was not accepted as configured");
                acceptedMask |= 1U << (id - 1);
                if (id == 1) {
                    acceptedCreationMs = result->getCreationMs();
                    acceptedSequence = result->getSequence();
                }
            }
            else if (auto result = dynamic_cast<BundleRegistrationResult *>(msg)) {
                if (role != "consume" || !result->getAccepted())
                    throw cRuntimeError("Example consumer registration was refused");
            }
            else {
                auto delivery = check_and_cast<BundleDelivery *>(msg);
                if (role != "consume" || std::string(delivery->getSource()) != par("expectedSource").stringValue())
                    throw cRuntimeError("Unexpected example ADU delivery");
                if (!batch.empty()) {
                    receiveBatch(*delivery);
                    return;
                }
                if (payload.empty()) {
                    if (deliveredAt || delivery->getAduArraySize() != 1 || delivery->getAdu(0) != 0xaa)
                        throw cRuntimeError("Unexpected example ADU delivery");
                }
                else {
                    BundleErasureCode::Bytes symbol(delivery->getAduArraySize());
                    for (size_t i = 0; i < symbol.size(); i++)
                        symbol[i] = delivery->getAdu(i);
                    auto decoded = decoder.receive(symbol);
                    receivedMask |= 1U << symbol[1];
                    if (!decoded)
                        return;
                    if (deliveredAt || *decoded != payload)
                        throw cRuntimeError("Reconstructed observation does not match the example payload");
                    recoveryMask = receivedMask;
                }
                deliveredAt = simTime();
                deliveredCreationMs = delivery->getCreationMs();
                deliveredSequence = delivery->getSequence();
            }
        }
    }

    void finish() override
    {
        if (!batch.empty() && role == "produce") {
            recordScalar("plannedSymbols", replies.size());
            recordScalar("acceptedSymbols", acceptedSymbols);
            recordScalar("refusedSymbols", refusedSymbols);
        }
        if (!batch.empty() && role == "consume") {
            size_t recovered = 0;
            size_t bytes = 0;
            for (size_t i = 0; i < batch.size(); i++) {
                const auto prefix = "record" + std::to_string(i);
                recordScalar((prefix + "ReceivedMask").c_str(), batch[i].received);
                recordScalar((prefix + "RecoveryMask").c_str(), batch[i].recovered);
                if (batch[i].recovered) {
                    recovered++;
                    bytes += batch[i].bytes.size();
                }
            }
            recordScalar("recoveredRecords", recovered);
            recordScalar("reconstructedBytes", bytes);
        }
        if (!payload.empty() && role == "produce")
            recordScalar("acceptedSymbolMask", acceptedMask);
        if (!payload.empty() && role == "consume") {
            recordScalar("receivedSymbolMask", receivedMask);
            recordScalar("recoverySymbolMask", recoveryMask);
            recordScalar("reconstructedBytes", deliveredAt ? payload.size() : 0);
        }
        if (requestedAt) {
            recordScalar("requestId", 1);
            recordScalar("requestedAtNs", requestedAt->raw());
        }
        if (acceptedCreationMs != 0) {
            recordScalar("acceptedCreationMs", acceptedCreationMs);
            recordScalar("acceptedSequence", acceptedSequence);
        }
        if (deliveredAt) {
            recordScalar("deliveredAtNs", deliveredAt->raw());
            recordScalar("deliveredCreationMs", deliveredCreationMs);
            recordScalar("deliveredSequence", deliveredSequence);
        }
    }

  public:
    ~BundleExampleEndpoint() override { cancelAndDelete(action); }
};

Define_Module(BundleExampleEndpoint);

} // namespace inet::dtn
