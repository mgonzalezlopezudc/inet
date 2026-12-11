// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <regex>
#include <set>
#include <sstream>

#include "inet/common/InitStages.h"
#include "inet/mobility/static/StationaryMobility.h"
#include "inet/physicallayer/wireless/acousticimport/vendor/nlohmann/json.hpp"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ICommunicationCache.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet {
namespace physicallayer {

Define_Module(AcousticChannelData);

using Json = nlohmann::json;

namespace {

void requireKeys(const Json& value, const std::set<std::string>& required,
                 const std::set<std::string>& optional = {})
{
    if (!value.is_object())
        throw cRuntimeError("Expected an object");
    for (const auto& key : required) {
        if (!value.contains(key))
            throw cRuntimeError("Missing member '%s'", key.c_str());
    }
    for (auto it = value.begin(); it != value.end(); ++it) {
        if (!required.count(it.key()) && !optional.count(it.key()))
            throw cRuntimeError("Unknown member '%s'", it.key().c_str());
    }
}

std::string identifier(const Json& value)
{
    if (!value.is_string())
        throw cRuntimeError("Expected a string identifier");
    auto text = value.get<std::string>();
    static const std::regex pattern("[A-Za-z0-9_-]+");
    if (!std::regex_match(text, pattern))
        throw cRuntimeError("Invalid identifier '%s'", text.c_str());
    return text;
}

double number(const Json& value)
{
    if (!value.is_number())
        throw cRuntimeError("Expected a numeric value");
    auto result = value.get<double>();
    if (!std::isfinite(result))
        throw cRuntimeError("Nonfinite numeric value");
    return result;
}

void checkHash(const Json& value)
{
    static const std::regex pattern("[0-9a-f]{64}");
    if (!value.is_string() || !std::regex_match(value.get<std::string>(), pattern))
        throw cRuntimeError("Expected a lowercase SHA-256 digest");
}

// Convert decimal text directly to ticks without a floating-point rounding step.
int64_t decimalTicks(const std::string& value, int scaleExponent)
{
    static const std::regex pattern(R"(([+-]?)([0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE]([+-]?[0-9]+))?)");
    std::smatch match;
    if (!std::regex_match(value, match, pattern))
        throw cRuntimeError("Invalid decimal time '%s'", value.c_str());
    int scientificExponent = 0;
    if (match[3].matched) {
        auto exponentText = match[3].str();
        if (exponentText[0] == '+')
            exponentText.erase(0, 1);
        auto result = std::from_chars(exponentText.data(), exponentText.data() + exponentText.size(), scientificExponent);
        if (result.ec != std::errc() || result.ptr != exponentText.data() + exponentText.size())
            throw cRuntimeError("Invalid decimal time exponent '%s'", value.c_str());
    }
    auto digits = match[2].str();
    auto point = digits.find('.');
    auto fractionalDigits = point == std::string::npos ? 0 : digits.size() - point - 1;
    if (point != std::string::npos)
        digits.erase(point, 1);
    auto first = digits.find_first_not_of('0');
    if (first == std::string::npos)
        return 0;
    digits.erase(0, first);
    int64_t exponent = static_cast<int64_t>(scientificExponent) - fractionalDigits - scaleExponent;
    while (!digits.empty() && digits.back() == '0') {
        digits.pop_back();
        exponent++;
    }
    if (exponent < 0 || exponent > 18 || digits.size() > 19)
        throw cRuntimeError("Time '%s' is not exactly representable", value.c_str());
    uint64_t magnitude = 0;
    auto result = std::from_chars(digits.data(), digits.data() + digits.size(), magnitude);
    if (result.ec != std::errc() || magnitude > INT64_MAX)
        throw cRuntimeError("Time '%s' exceeds the simulation range", value.c_str());
    for (int i = 0; i < exponent; i++) {
        if (magnitude > static_cast<uint64_t>(INT64_MAX) / 10)
            throw cRuntimeError("Time '%s' exceeds the simulation range", value.c_str());
        magnitude *= 10;
    }
    return match[1] == "-" ? -static_cast<int64_t>(magnitude) : static_cast<int64_t>(magnitude);
}

simtime_t timeValue(const std::string& value, int datasetExponent)
{
    decimalTicks(value, datasetExponent);
    return SimTime::fromRaw(decimalTicks(value, SimTime::getScaleExp()));
}

double decimalNumber(const std::string& value)
{
    static const std::regex pattern(R"([+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)");
    if (!std::regex_match(value, pattern))
        throw cRuntimeError("Invalid decimal '%s'", value.c_str());
    auto result = std::strtod(value.c_str(), nullptr);
    auto exponent = value.find_first_of("eE");
    auto mantissa = value.substr(0, exponent);
    if (!std::isfinite(result) || (result == 0 && mantissa.find_first_of("123456789") != std::string::npos))
        throw cRuntimeError("Unrepresentable decimal '%s'", value.c_str());
    return result;
}

std::vector<std::string> csvFields(const std::string& line)
{
    std::vector<std::string> fields;
    size_t i = 0;
    while (true) {
        std::string field;
        if (i < line.size() && line[i] == '"') {
            i++;
            bool closed = false;
            while (i < line.size()) {
                if (line[i] != '"')
                    field += line[i++];
                else if (i + 1 < line.size() && line[i + 1] == '"') {
                    field += '"';
                    i += 2;
                }
                else {
                    i++;
                    closed = true;
                    break;
                }
            }
            if (!closed || (i < line.size() && line[i] != ','))
                throw cRuntimeError("Invalid quoted CSV field");
        }
        else {
            while (i < line.size() && line[i] != ',') {
                if (line[i] == '"')
                    throw cRuntimeError("Invalid quote in CSV field");
                field += line[i++];
            }
        }
        if (!field.empty() && (std::isspace(static_cast<unsigned char>(field.front())) ||
                               std::isspace(static_cast<unsigned char>(field.back()))))
            throw cRuntimeError("CSV fields must not have surrounding whitespace");
        fields.push_back(field);
        if (i == line.size())
            break;
        i++;
    }
    return fields;
}

} // namespace

AcousticChannelData::Dataset AcousticChannelData::readDataset(const std::string& directory)
{
    try {
        std::ifstream manifestFile(directory + "/manifest.json", std::ios::binary);
        if (!manifestFile)
            throw cRuntimeError("Cannot open manifest.json");
        std::vector<std::set<std::string>> names;
        auto callback = [&names](int, Json::parse_event_t event, Json& value) {
            if (event == Json::parse_event_t::object_start)
                names.emplace_back();
            else if (event == Json::parse_event_t::object_end)
                names.pop_back();
            else if (event == Json::parse_event_t::key && !names.back().insert(value.get<std::string>()).second)
                throw cRuntimeError("Duplicate JSON member '%s'", value.get<std::string>().c_str());
            return true;
        };
        auto manifest = Json::parse(manifestFile, callback);
        requireKeys(manifest, {"schemaVersion", "datasetId", "sources", "coordinateFrame", "validTimeS",
            "endpoints", "positionToleranceM", "linksSha256", "timeReference", "simulationTimeScaleExponent",
            "referenceDistanceM", "gainConvention", "pathAggregation", "antennaGainConvention",
            "frequencyInterpolation", "frequencyRangeHz", "referenceFrequencyHz", "timeSelection",
            "missingLinkPolicy", "maxDelayS"}, {"description"});
        if (!manifest["schemaVersion"].is_number_integer() || manifest["schemaVersion"] != 1)
            throw cRuntimeError("Unsupported channel schema version");
        if (manifest.contains("description") && !manifest["description"].is_string())
            throw cRuntimeError("Description must be a string");
        Dataset result;
        result.id = identifier(manifest["datasetId"]);
        const auto& scale = manifest["simulationTimeScaleExponent"];
        if (!scale.is_number_integer() || scale < -18 || scale > 0)
            throw cRuntimeError("Unsupported time exponent");
        int exponent = scale.get<int>();
        for (const auto& item : std::map<std::string, std::string>{
                 {"timeReference", "simulation-seconds"}, {"gainConvention", "power-ratio-relative-to-1m-source-level"},
                 {"pathAggregation", "effective-incoherent-power"}, {"antennaGainConvention", "environment-only-unity-transducers"},
                 {"frequencyInterpolation", "linear-power"}, {"timeSelection", "hold-last"}, {"missingLinkPolicy", "error"}}) {
            if (!manifest[item.first].is_string() || manifest[item.first] != item.second)
                throw cRuntimeError("Unsupported '%s'", item.first.c_str());
        }
        if (number(manifest["referenceDistanceM"]) != 1)
            throw cRuntimeError("Reference distance must be one meter");
        result.positionToleranceM = number(manifest["positionToleranceM"]);
        if (result.positionToleranceM < 0)
            throw cRuntimeError("Position tolerance must be nonnegative");
        auto frame = manifest["coordinateFrame"];
        requireKeys(frame, {"type", "frameId", "axes", "units", "surfaceZ"});
        if (frame["type"] != "scene-local-m" || frame["units"] != "m" || frame["axes"] != Json::array({"east", "south", "up"}))
            throw cRuntimeError("Unsupported coordinate frame");
        identifier(frame["frameId"]);
        number(frame["surfaceZ"]);
        if (!manifest["endpoints"].is_array() || manifest["endpoints"].size() < 2)
            throw cRuntimeError("At least two endpoints are required");
        for (const auto& endpoint : manifest["endpoints"]) {
            requireKeys(endpoint, {"id", "positionM"});
            auto id = identifier(endpoint["id"]);
            auto position = endpoint["positionM"];
            if (!position.is_array() || position.size() != 3 ||
                !result.endpoints.emplace(id, Coord(number(position[0]), number(position[1]), number(position[2]))).second)
                throw cRuntimeError("Invalid or duplicate endpoint '%s'", id.c_str());
        }
        if (!manifest["sources"].is_array() || manifest["sources"].empty())
            throw cRuntimeError("At least one source is required");
        std::set<std::string> sourceNames;
        for (const auto& source : manifest["sources"]) {
            requireKeys(source, {"name", "sha256", "license"});
            if (!source["name"].is_string() || !source["license"].is_string() ||
                source["name"].get<std::string>().empty() || source["license"].get<std::string>().empty() ||
                !sourceNames.insert(source["name"].get<std::string>()).second)
                throw cRuntimeError("Invalid source provenance");
            checkHash(source["sha256"]);
        }
        checkHash(manifest["linksSha256"]);
        auto validity = manifest["validTimeS"];
        if (!validity.is_array() || validity.size() != 2 || !validity[0].is_string() || !validity[1].is_string() ||
            !manifest["maxDelayS"].is_string())
            throw cRuntimeError("Validity and delay must be decimal strings");
        result.start = timeValue(validity[0].get<std::string>(), exponent);
        result.end = timeValue(validity[1].get<std::string>(), exponent);
        result.maxDelay = timeValue(manifest["maxDelayS"].get<std::string>(), exponent);
        if (result.start < SIMTIME_ZERO || result.start >= result.end || result.maxDelay < SIMTIME_ZERO)
            throw cRuntimeError("Invalid channel validity or delay bound");
        auto band = manifest["frequencyRangeHz"];
        if (!band.is_array() || band.size() != 2)
            throw cRuntimeError("Frequency range requires two numbers");
        result.lowFrequencyHz = number(band[0]);
        result.highFrequencyHz = number(band[1]);
        result.referenceFrequencyHz = number(manifest["referenceFrequencyHz"]);
        if (result.lowFrequencyHz <= 0 || result.lowFrequencyHz >= result.highFrequencyHz ||
            result.referenceFrequencyHz < result.lowFrequencyHz || result.referenceFrequencyHz > result.highFrequencyHz)
            throw cRuntimeError("Invalid frequency range");

        std::ifstream links(directory + "/links.csv", std::ios::binary);
        if (!links)
            throw cRuntimeError("Cannot open links.csv");
        std::string bytes((std::istreambuf_iterator<char>(links)), {});
        if (bytes.empty() || bytes.back() != '\n' || bytes.find('\r') != std::string::npos)
            throw cRuntimeError("links.csv requires LF and a final newline");
        std::istringstream input(bytes);
        std::string line;
        std::getline(input, line);
        if (csvFields(line) != std::vector<std::string>{"tx_id", "rx_id", "time_s", "frequency_hz", "power_gain", "delay_s", "delay_spread_s"})
            throw cRuntimeError("Invalid links.csv header");
        std::optional<std::tuple<std::string, std::string, simtime_t, double>> previous;
        while (std::getline(input, line)) {
            auto fields = csvFields(line);
            if (fields.size() != 7)
                throw cRuntimeError("Invalid links.csv row");
            const auto& tx = fields[0];
            const auto& rx = fields[1];
            if (!result.endpoints.count(tx) || !result.endpoints.count(rx) || tx == rx)
                throw cRuntimeError("Unknown or identical link endpoints");
            auto time = timeValue(fields[2], exponent);
            auto frequency = decimalNumber(fields[3]);
            auto gain = decimalNumber(fields[4]);
            auto delay = timeValue(fields[5], exponent);
            auto spread = fields[6].empty() ? std::optional<simtime_t>() : std::optional(timeValue(fields[6], exponent));
            auto key = std::make_tuple(tx, rx, time, frequency);
            if (previous && key <= *previous)
                throw cRuntimeError("Duplicate or unordered link row");
            previous = key;
            if (time < result.start || time >= result.end || frequency < result.lowFrequencyHz ||
                frequency > result.highFrequencyHz || gain < 0 || gain > 1 || delay < SIMTIME_ZERO ||
                delay > result.maxDelay || (spread && *spread < SIMTIME_ZERO))
                throw cRuntimeError("Link row is outside the declared domain");
            auto& snapshots = result.links[{tx, rx}];
            if (snapshots.empty() || snapshots.back().time != time)
                snapshots.push_back({time, delay, spread, {}});
            auto& snapshot = snapshots.back();
            if (snapshot.delay != delay || snapshot.delaySpread != spread)
                throw cRuntimeError("Inconsistent delay or spread within snapshot");
            snapshot.samples.push_back({frequency, gain});
        }
        for (const auto& link : result.links) {
            if (link.second.front().time != result.start)
                throw cRuntimeError("Missing initial snapshot for %s to %s", link.first.first.c_str(), link.first.second.c_str());
            for (const auto& snapshot : link.second) {
                if (snapshot.samples.front().frequencyHz != result.lowFrequencyHz ||
                    snapshot.samples.back().frequencyHz != result.highFrequencyHz)
                    throw cRuntimeError("Incomplete frequency range");
                bool nonzero = std::any_of(snapshot.samples.begin(), snapshot.samples.end(),
                    [](const auto& sample) { return sample.powerGain > 0; });
                if (nonzero != snapshot.delaySpread.has_value() ||
                    (nonzero && result.gainAt(snapshot, result.referenceFrequencyHz) == 0))
                    throw cRuntimeError("Invalid zero-gain snapshot or reference frequency");
            }
        }
        for (const auto& tx : result.endpoints) {
            for (const auto& rx : result.endpoints) {
                if (tx.first != rx.first && !result.links.count({tx.first, rx.first}))
                    throw cRuntimeError("Missing directed link %s to %s", tx.first.c_str(), rx.first.c_str());
            }
        }
        return result;
    }
    catch (const std::exception& error) {
        throw cRuntimeError("Channel dataset '%s': %s", directory.c_str(), error.what());
    }
}

const AcousticChannelData::Snapshot& AcousticChannelData::Dataset::lookup(const std::string& tx,
        const std::string& rx, simtime_t departure) const
{
    auto it = links.find({tx, rx});
    if (it == links.end() || departure < start || departure >= end)
        throw cRuntimeError("Dataset '%s': missing link %s to %s at %s", id.c_str(), tx.c_str(), rx.c_str(), departure.str().c_str());
    const auto& snapshots = it->second;
    auto selected = std::upper_bound(snapshots.begin(), snapshots.end(), departure,
        [](simtime_t time, const Snapshot& sample) { return time < sample.time; });
    return *std::prev(selected);
}

double AcousticChannelData::Dataset::gainAt(const Snapshot& snapshot, double frequencyHz) const
{
    if (!std::isfinite(frequencyHz) || frequencyHz < lowFrequencyHz || frequencyHz > highFrequencyHz)
        throw cRuntimeError("Dataset '%s': frequency %g Hz is outside [%g,%g] Hz", id.c_str(), frequencyHz, lowFrequencyHz, highFrequencyHz);
    return snapshot.interpolateGain(frequencyHz);
}

double AcousticChannelData::Snapshot::interpolateGain(double frequencyHz) const
{
    if (!std::isfinite(frequencyHz) || frequencyHz < samples.front().frequencyHz || frequencyHz > samples.back().frequencyHz)
        throw cRuntimeError("Frequency %g Hz is outside the channel snapshot", frequencyHz);
    auto right = std::lower_bound(samples.begin(), samples.end(), frequencyHz,
        [](const FrequencySample& sample, double frequency) { return sample.frequencyHz < frequency; });
    if (right->frequencyHz == frequencyHz)
        return right->powerGain;
    auto left = std::prev(right);
    auto fraction = (frequencyHz - left->frequencyHz) / (right->frequencyHz - left->frequencyHz);
    return left->powerGain + fraction * (right->powerGain - left->powerGain);
}

int AcousticChannelData::numInitStages() const
{
    return NUM_INIT_STAGES;
}

void AcousticChannelData::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL)
        dataset = readDataset(resolveResourcePath(par("datasetDirectory")));
    else if (stage == INITSTAGE_LAST) {
        std::istringstream bindings(par("endpointBindings").stdstringValue());
        std::string binding;
        std::set<std::string> ids;
        while (bindings >> binding) {
            auto equals = binding.find('=');
            if (equals == std::string::npos || equals == 0 || equals + 1 == binding.size())
                throw cRuntimeError("Dataset '%s': invalid endpoint binding '%s'", dataset.id.c_str(), binding.c_str());
            auto id = binding.substr(0, equals);
            auto position = dataset.endpoints.find(id);
            auto module = findModuleByPath(binding.substr(equals + 1).c_str());
            auto radio = dynamic_cast<IRadio *>(module);
            if (position == dataset.endpoints.end() || !ids.insert(id).second || !radio ||
                !boundRadios.insert(radio).second || !radio->getReceiver() || !radio->getAntenna())
                throw cRuntimeError("Dataset '%s': invalid or duplicate radio binding '%s'", dataset.id.c_str(), binding.c_str());
            if (!medium)
                medium = radio->getMedium();
            if (!medium || radio->getMedium() != medium ||
                radio->getAntenna()->getGain()->getMinGain() != 1 ||
                radio->getAntenna()->getGain()->getMaxGain() != 1)
                throw cRuntimeError("Dataset '%s': endpoints require one medium and unity antenna gains", dataset.id.c_str());
            auto mobility = radio->getAntenna()->getMobility();
            auto stationary = dynamic_cast<StationaryMobility *>(mobility);
            if (!stationary || typeid(*stationary) != typeid(StationaryMobility) ||
                stationary->par("initFromDisplayString").boolValue() ||
                stationary->par("updateFromDisplayString").boolValue() ||
                !endpointByMobility.emplace(mobility, id).second ||
                mobility->getCurrentPosition().distance(position->second) > dataset.positionToleranceM)
                throw cRuntimeError("Dataset '%s': invalid stationary endpoint '%s'", dataset.id.c_str(), id.c_str());
        }
        if (ids.size() != dataset.endpoints.size())
            throw cRuntimeError("Dataset '%s': endpoint bindings do not match the manifest", dataset.id.c_str());
        validateRadios();
        const_cast<cModule *>(check_and_cast<const cModule *>(medium))->subscribe(IRadioMedium::radioAddedSignal, this);
    }
}

void AcousticChannelData::handleMessage(cMessage *message)
{
    throw cRuntimeError("Unexpected message '%s' in AcousticChannelData", message->getName());
}

void AcousticChannelData::receiveSignal(cComponent *, simsignal_t, cObject *, cObject *)
{
    throw cRuntimeError("Dataset '%s': radio registration after endpoint binding is unsupported", dataset.id.c_str());
}

const AcousticChannelData::Snapshot& AcousticChannelData::lookup(const ITransmission *transmission,
        const IMobility *receiverMobility) const
{
    validateRadios();
    const auto& tx = getEndpoint(transmission->getTransmitterRadio()->getAntenna()->getMobility());
    const auto& rx = getEndpoint(receiverMobility);
    auto analogModel = check_and_cast<const DimensionalSignalAnalogModel *>(transmission->getAnalogModel());
    double center = analogModel->getCenterFrequency().get();
    double width = analogModel->getBandwidth().get();
    double low = center - width / 2;
    double high = center + width / 2;
    const auto& departure = transmission->getStartTime();
    if (!std::isfinite(center) || !std::isfinite(width) || width <= 0 ||
        low < dataset.lowFrequencyHz || high > dataset.highFrequencyHz)
        throw cRuntimeError("Dataset '%s': link %s to %s at %s has nominal band [%g,%g] Hz outside [%g,%g] Hz",
            dataset.id.c_str(), tx.c_str(), rx.c_str(), departure.str().c_str(), low, high,
            dataset.lowFrequencyHz, dataset.highFrequencyHz);
    return dataset.lookup(tx, rx, departure);
}

const std::string& AcousticChannelData::getEndpoint(const IMobility *mobility) const
{
    auto it = endpointByMobility.find(mobility);
    if (it == endpointByMobility.end())
        throw cRuntimeError("Dataset '%s': unknown endpoint mobility", dataset.id.c_str());
    return it->second;
}

void AcousticChannelData::validateRadios() const
{
    if (!medium || !medium->getCommunicationCache())
        throw cRuntimeError("Dataset '%s': missing radio medium or communication cache", dataset.id.c_str());
    std::set<const IRadio *> registered;
    medium->getCommunicationCache()->mapRadios([&](const IRadio *radio) { registered.insert(radio); });
    if (registered != boundRadios)
        throw cRuntimeError("Dataset '%s': registered radios do not match the endpoint bindings", dataset.id.c_str());
}

} // namespace physicallayer
} // namespace inet
