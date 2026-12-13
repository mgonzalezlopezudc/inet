// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <regex>
#include <set>
#include <sstream>

#include "inet/common/InitStages.h"
#include "inet/mobility/static/StationaryMobility.h"
#include "inet/physicallayer/wireless/acousticimport/ChannelSha256.h"
#include "inet/physicallayer/wireless/acousticimport/MobileAcousticMobility.h"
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

/**
 * @ingroup maritime_acoustic
 *
 * Reads the acoustic dataset under file and byte limits before its contents are used for replay.
 */
class BoundedDatasetFiles
{
  private:
    std::filesystem::path root;
    size_t remainingBytes;

  public:
    BoundedDatasetFiles(const std::string& directory, size_t byteLimit) :
        root(std::filesystem::canonical(directory)), remainingBytes(byteLimit) {}

    std::filesystem::path resolve(const std::string& name) const
    {
        const auto candidate = std::filesystem::canonical(root / name);
        auto relative = candidate.lexically_relative(root);
        if (relative.empty() || *relative.begin() == ".." || !std::filesystem::is_regular_file(candidate))
            throw cRuntimeError("Expected a regular file inside the dataset directory: %s", name.c_str());
        return candidate;
    }

    std::string read(const std::filesystem::path& path)
    {
        const auto length = std::filesystem::file_size(path);
        if (length > remainingBytes || length > static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max()))
            throw cRuntimeError("Channel dataset exceeds the input byte limit");
        remainingBytes -= length;
        std::ifstream input(path, std::ios::binary);
        std::string bytes(length, '\0');
        if (!input || !input.read(bytes.data(), bytes.size()) || input.peek() != std::char_traits<char>::eof() || input.bad())
            throw cRuntimeError("Cannot read complete bounded dataset file '%s'", path.string().c_str());
        return bytes;
    }
};

AcousticChannelData::Track readTrack(BoundedDatasetFiles& files, const Json& endpoint,
        std::set<std::filesystem::path>& trackPaths, simtime_t domainEnd)
{
    if (!endpoint["relativeTrackPath"].is_string())
        throw cRuntimeError("Expected a relative .trace path");
    const auto name = endpoint["relativeTrackPath"].get<std::string>();
    const std::filesystem::path relative(name);
    if (name.empty() || name.find_first_of("\\:") != std::string::npos || name.find('\0') != std::string::npos ||
        relative.has_root_path() || relative.extension() != ".trace" ||
        relative.lexically_normal().generic_string() != name ||
        std::find(relative.begin(), relative.end(), "..") != relative.end())
        throw cRuntimeError("Expected a normalized relative .trace path");
    const auto path = files.resolve(name);
    if (!trackPaths.insert(path).second)
        throw cRuntimeError("Duplicate track binding '%s'", name.c_str());
    checkHash(endpoint["sha256"]);
    auto bytes = files.read(path);
    if (channelimport::sha256(bytes) != endpoint["sha256"].get<std::string>())
        throw cRuntimeError("Track SHA-256 mismatch '%s'", name.c_str());
    if (!bytes.empty() && bytes.back() == '\n')
        bytes.pop_back();
    if (bytes.empty() || std::any_of(bytes.begin(), bytes.end(), [](unsigned char ch) {
            return ch != '\t' && (ch < 32 || ch > 126);
        }))
        throw cRuntimeError("Track requires one nonempty ASCII line");

    AcousticChannelData::Track result;
    result.path = path.string();
    std::istringstream input(std::move(bytes));
    input.imbue(std::locale::classic());
    std::string timeText, x, y, z;
    double previousSeconds = 0, maximumPlaybackSpeed = 0, maximumDeclaredSpeed = 0;
    Coord previousPosition;
    while (input >> timeText) {
        if (!(input >> x >> y >> z))
            throw cRuntimeError("Expected complete time/x/y/z quadruples in '%s'", name.c_str());
        const auto time = timeValue(timeText, -9);
        const double seconds = decimalNumber(timeText);
        const Coord position(decimalNumber(x), decimalNumber(y), decimalNumber(z));
        if (time < SIMTIME_ZERO || SimTime(seconds) != time)
            throw cRuntimeError("BonnMotion changes or collapses a timestamp");
        if (result.times.empty()) {
            if (time != SIMTIME_ZERO)
                throw cRuntimeError("BonnMotion track must start at zero");
        }
        else {
            if (time <= result.times.back() || seconds <= previousSeconds)
                throw cRuntimeError("BonnMotion timestamps must increase strictly");
            const double distance = position.distance(previousPosition);
            maximumPlaybackSpeed = std::max(maximumPlaybackSpeed, distance / (seconds - previousSeconds));
            maximumDeclaredSpeed = std::max(maximumDeclaredSpeed, distance / (time - result.times.back()).dbl());
        }
        result.times.push_back(time);
        result.playback.insert(result.playback.end(), {seconds, position.x, position.y, position.z});
        previousSeconds = seconds;
        previousPosition = position;
    }
    if (result.times.empty() || result.times.back() < domainEnd)
        throw cRuntimeError("BonnMotion track ends before the departure interval");
    if (!std::isfinite(maximumPlaybackSpeed) || maximumPlaybackSpeed < maximumDeclaredSpeed)
        throw cRuntimeError("BonnMotion maximum speed does not bound playback");
    return result;
}

AcousticChannelData::Dataset readDatasetVersion(const std::string& directory,
        const AcousticChannelData::LoadLimits *limits)
{
    try {
        std::optional<BoundedDatasetFiles> files;
        if (limits != nullptr) {
            if (!limits->bytes || !limits->rows || !limits->endpoints || !limits->links)
                throw cRuntimeError("Mobile dataset limits must be positive");
            files.emplace(directory, limits->bytes);
        }
        std::vector<std::set<std::string>> names;
        auto callback = [&names, limits](int depth, Json::parse_event_t event, Json& value) {
            if (limits && depth > 16)
                throw cRuntimeError("Mobile manifest exceeds the supported nesting depth");
            if (event == Json::parse_event_t::object_start)
                names.emplace_back();
            else if (event == Json::parse_event_t::object_end)
                names.pop_back();
            else if (event == Json::parse_event_t::key && !names.back().insert(value.get<std::string>()).second)
                throw cRuntimeError("Duplicate JSON member '%s'", value.get<std::string>().c_str());
            return true;
        };
        Json manifest;
        if (files)
            manifest = Json::parse(files->read(files->resolve("manifest.json")), callback);
        else {
            std::ifstream manifestFile(directory + "/manifest.json", std::ios::binary);
            if (!manifestFile)
                throw cRuntimeError("Cannot open manifest.json");
            manifest = Json::parse(manifestFile, callback);
        }
        std::set<std::string> keys {"schemaVersion", "datasetId", "sources", "coordinateFrame", "validTimeS",
            "endpoints", "positionToleranceM", "linksSha256", "timeReference", "simulationTimeScaleExponent",
            "referenceDistanceM", "gainConvention", "pathAggregation", "antennaGainConvention",
            "frequencyInterpolation", "frequencyRangeHz", "referenceFrequencyHz", "timeSelection",
            "missingLinkPolicy", "maxDelayS"};
        if (limits != nullptr)
            keys.insert({"maxPacketDurationSeconds", "maxSnapshotAgeSeconds"});
        requireKeys(manifest, keys, limits ? std::set<std::string>{"description", "interpolationIntervals"} :
                std::set<std::string>{"description"});
        if (!manifest["schemaVersion"].is_number_integer() || manifest["schemaVersion"] != (limits ? 2 : 1))
            throw cRuntimeError("Unsupported channel schema version");
        if (manifest.contains("description") && !manifest["description"].is_string())
            throw cRuntimeError("Description must be a string");
        AcousticChannelData::Dataset result;
        result.id = identifier(manifest["datasetId"]);
        const auto& scale = manifest["simulationTimeScaleExponent"];
        if (!scale.is_number_integer() || scale < -18 || scale > 0)
            throw cRuntimeError("Unsupported time exponent");
        int exponent = scale.get<int>();
        if (limits != nullptr && (exponent != -9 || SimTime::getScaleExp() != -9))
            throw cRuntimeError("Mobile replay requires a 1 ns time scale");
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
        result.frameId = identifier(frame["frameId"]);
        number(frame["surfaceZ"]);
        if (!manifest["endpoints"].is_array() || manifest["endpoints"].size() < 2)
            throw cRuntimeError("At least two endpoints are required");
        if (!limits) {
            for (const auto& endpoint : manifest["endpoints"]) {
                requireKeys(endpoint, {"id", "positionM"});
                auto id = identifier(endpoint["id"]);
                auto position = endpoint["positionM"];
                if (!position.is_array() || position.size() != 3 ||
                    !result.endpoints.emplace(id, Coord(number(position[0]), number(position[1]), number(position[2]))).second)
                    throw cRuntimeError("Invalid or duplicate endpoint '%s'", id.c_str());
            }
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
            if (files) {
                const auto name = source["name"].get<std::string>();
                if (name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos ||
                    name.find('\0') != std::string::npos)
                    throw cRuntimeError("Expected a local source filename");
                if (channelimport::sha256(files->read(files->resolve(name))) != source["sha256"].get<std::string>())
                    throw cRuntimeError("Source SHA-256 mismatch '%s'", name.c_str());
            }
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
        if (limits != nullptr) {
            if (!manifest["maxPacketDurationSeconds"].is_string() || !manifest["maxSnapshotAgeSeconds"].is_string())
                throw cRuntimeError("Mobile duration and age limits must be decimal strings");
            result.maxPacketDuration = timeValue(manifest["maxPacketDurationSeconds"].get<std::string>(), -9);
            result.maxSnapshotAge = timeValue(manifest["maxSnapshotAgeSeconds"].get<std::string>(), -9);
            if (result.maxPacketDuration <= SIMTIME_ZERO || result.maxSnapshotAge <= SIMTIME_ZERO)
                throw cRuntimeError("Mobile duration and age limits must be positive");
            const auto timeAvailable = SimTime::getMaxTime() - (result.end - SimTime::fromRaw(1));
            if (result.maxPacketDuration > timeAvailable || result.maxDelay > timeAvailable - result.maxPacketDuration)
                throw cRuntimeError("Latest mobile arrival exceeds the simulation range");
            const size_t count = manifest["endpoints"].size();
            if (count > limits->endpoints || count > limits->links / (count - 1))
                throw cRuntimeError("Mobile endpoint or directed link count exceeds its limit");
            std::set<std::filesystem::path> trackPaths;
            for (const auto& endpoint : manifest["endpoints"]) {
                requireKeys(endpoint, {"id", "relativeTrackPath", "sha256"});
                auto id = identifier(endpoint["id"]);
                if (result.mobileTracks.count(id))
                    throw cRuntimeError("Duplicate mobile endpoint '%s'", id.c_str());
                auto track = readTrack(*files, endpoint, trackPaths, result.end);
                result.endpoints.emplace(id, Coord(track.playback[1], track.playback[2], track.playback[3]));
                result.mobileTracks.emplace(std::move(id), std::move(track));
            }
        }
        auto band = manifest["frequencyRangeHz"];
        if (!band.is_array() || band.size() != 2)
            throw cRuntimeError("Frequency range requires two numbers");
        result.lowFrequencyHz = number(band[0]);
        result.highFrequencyHz = number(band[1]);
        result.referenceFrequencyHz = number(manifest["referenceFrequencyHz"]);
        if (result.lowFrequencyHz <= 0 || result.lowFrequencyHz >= result.highFrequencyHz ||
            result.referenceFrequencyHz < result.lowFrequencyHz || result.referenceFrequencyHz > result.highFrequencyHz)
            throw cRuntimeError("Invalid frequency range");

        std::string bytes;
        if (files) {
            bytes = files->read(files->resolve("links.csv"));
            if (channelimport::sha256(bytes) != manifest["linksSha256"].get<std::string>())
                throw cRuntimeError("links.csv SHA-256 mismatch");
        }
        else {
            std::ifstream links(directory + "/links.csv", std::ios::binary);
            if (!links)
                throw cRuntimeError("Cannot open links.csv");
            bytes.assign(std::istreambuf_iterator<char>(links), {});
        }
        if (bytes.empty() || bytes.back() != '\n' || bytes.find('\r') != std::string::npos)
            throw cRuntimeError("links.csv requires LF and a final newline");
        std::istringstream input(bytes);
        std::string line;
        std::getline(input, line);
        if (csvFields(line) != std::vector<std::string>{"tx_id", "rx_id", "time_s", "frequency_hz", "power_gain", "delay_s", "delay_spread_s"})
            throw cRuntimeError("Invalid links.csv header");
        std::optional<std::tuple<std::string, std::string, simtime_t, double>> previous;
        size_t rowCount = 0;
        while (std::getline(input, line)) {
            if (limits && ++rowCount > limits->rows)
                throw cRuntimeError("Mobile channel CSV exceeds the frequency row limit");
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
            auto precedingTime = link.second.front().time;
            for (const auto& snapshot : link.second) {
                if (limits && snapshot.time.raw() - precedingTime.raw() - 1 > result.maxSnapshotAge.raw())
                    throw cRuntimeError("Mobile snapshot age leaves an uncovered interior departure");
                precedingTime = snapshot.time;
                if (snapshot.samples.front().frequencyHz != result.lowFrequencyHz ||
                    snapshot.samples.back().frequencyHz != result.highFrequencyHz)
                    throw cRuntimeError("Incomplete frequency range");
                bool nonzero = std::any_of(snapshot.samples.begin(), snapshot.samples.end(),
                    [](const auto& sample) { return sample.powerGain > 0; });
                if (nonzero != snapshot.delaySpread.has_value() ||
                    (nonzero && result.gainAt(snapshot, result.referenceFrequencyHz) == 0))
                    throw cRuntimeError("Invalid zero-gain snapshot or reference frequency");
            }
            if (limits && result.end.raw() - precedingTime.raw() - 1 > result.maxSnapshotAge.raw())
                throw cRuntimeError("Mobile snapshot age leaves an uncovered final departure");
        }
        for (const auto& tx : result.endpoints) {
            for (const auto& rx : result.endpoints) {
                if (tx.first != rx.first && !result.links.count({tx.first, rx.first}))
                    throw cRuntimeError("Missing directed link %s to %s", tx.first.c_str(), rx.first.c_str());
            }
        }
        if (manifest.contains("interpolationIntervals")) {
            const auto& intervals = manifest["interpolationIntervals"];
            if (!intervals.is_array() || intervals.size() > rowCount)
                throw cRuntimeError("Invalid interpolation interval list");
            for (const auto& interval : intervals) {
                requireKeys(interval, {"txId", "rxId", "leftTimeSeconds", "rightTimeSeconds"});
                const auto linkKey = std::make_pair(identifier(interval.at("txId")), identifier(interval.at("rxId")));
                const auto leftTime = timeValue(interval.at("leftTimeSeconds").get<std::string>(), exponent);
                const auto rightTime = timeValue(interval.at("rightTimeSeconds").get<std::string>(), exponent);
                const auto link = result.links.find(linkKey);
                if (link == result.links.end())
                    throw cRuntimeError("Unknown interpolation link");
                const auto& snapshots = link->second;
                const auto left = std::lower_bound(snapshots.begin(), snapshots.end(), leftTime,
                    [](const auto& sample, simtime_t time) { return sample.time < time; });
                if (left == snapshots.end() || left->time != leftTime ||
                    std::next(left) == snapshots.end() || std::next(left)->time != rightTime)
                    throw cRuntimeError("Interpolation requires adjacent snapshot knots");
                const auto& right = *std::next(left);
                if (result.gainAt(*left, result.referenceFrequencyHz) <= 0 ||
                    result.gainAt(right, result.referenceFrequencyHz) <= 0 ||
                    left->samples.size() != right.samples.size() ||
                    !std::equal(left->samples.begin(), left->samples.end(), right.samples.begin(),
                        [](const auto& a, const auto& b) { return a.frequencyHz == b.frequencyHz; }))
                    throw cRuntimeError("Interpolation requires positive reference gain and identical frequency grids");
                if (!result.interpolationStarts[linkKey].insert(leftTime).second)
                    throw cRuntimeError("Duplicate interpolation interval");
            }
        }
        return result;
    }
    catch (const std::exception& error) {
        throw cRuntimeError("Channel dataset '%s': %s", directory.c_str(), error.what());
    }
}

} // namespace

AcousticChannelData::Dataset AcousticChannelData::readDataset(const std::string& directory)
{
    return readDatasetVersion(directory, nullptr);
}

AcousticChannelData::Dataset AcousticChannelData::readMobileDataset(const std::string& directory, const LoadLimits& limits)
{
    return readDatasetVersion(directory, &limits);
}

Coord AcousticChannelData::Track::positionAt(simtime_t time) const
{
    const auto position = [&](size_t index) {
        return Coord(playback[4 * index + 1], playback[4 * index + 2], playback[4 * index + 3]);
    };
    if (time < times.front() || time > times.back())
        throw cRuntimeError("Mobile track position query is outside its time domain");
    const auto right = std::lower_bound(times.begin(), times.end(), time);
    const size_t index = right - times.begin();
    if (*right == time)
        return position(index);
    const auto left = right - 1;
    const double fraction = static_cast<double>((time - *left).raw()) / (*right - *left).raw();
    const auto start = position(index - 1);
    return start + (position(index) - start) * fraction;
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

AcousticChannelData::SnapshotSelection AcousticChannelData::Dataset::selectSnapshot(const std::string& tx,
        const std::string& rx, simtime_t departure, bool interpolate) const
{
    const auto& left = lookup(tx, rx, departure);
    if (!interpolate || departure == left.time)
        return &left;
    const auto allowed = interpolationStarts.find({tx, rx});
    if (allowed == interpolationStarts.end() || !allowed->second.count(left.time))
        return &left;
    const auto& right = *std::next(&left); // Validated adjacent elements of the same snapshot vector.
    const uint64_t span = (right.time - left.time).raw();
    const uint64_t elapsed = (departure - left.time).raw();
    // Both weights are nonnegative and sum to span. Delays fit in a signed tick.
    using Wide = __uint128_t;
    const Wide weightedDelay = Wide(span - elapsed) * left.delay.raw() + Wide(elapsed) * right.delay.raw();
    auto delay = static_cast<int64_t>(weightedDelay / span);
    const Wide twiceRemainder = 2 * (weightedDelay % span);
    if (twiceRemainder > span || (twiceRemainder == span && delay % 2 != 0))
        delay++;
    Snapshot output {departure, SimTime::fromRaw(delay), std::nullopt, left.samples};
    const double fraction = static_cast<double>(elapsed) / span;
    for (size_t i = 0; i < output.samples.size(); ++i)
        output.samples[i].powerGain = (1 - fraction) * left.samples[i].powerGain + fraction * right.samples[i].powerGain;
    return output;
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

void AcousticChannelData::ensureDatasetLoaded()
{
    if (datasetLoaded)
        return;
    if (par("mobileReplayEnabled").boolValue() && !par("preloadMobileTracks").boolValue())
        throw cRuntimeError("Mobile acoustic replay requires validated version 2 tracks");
    if (par("interpolateSnapshots").boolValue() && !par("mobileReplayEnabled").boolValue())
        throw cRuntimeError("Snapshot interpolation requires mobile acoustic replay");
    const auto directory = resolveResourcePath(par("datasetDirectory"));
    if (par("preloadMobileTracks").boolValue()) {
        const auto limit = [&](const char *parameter) {
            const auto value = par(parameter).intValue();
            if (value <= 0 || static_cast<uintmax_t>(value) > SIZE_MAX)
                throw cRuntimeError("Invalid mobile data limit '%s'", parameter);
            return static_cast<size_t>(value);
        };
        dataset = readMobileDataset(directory, {limit("maxDatasetBytes"), limit("maxFrequencyRows"),
                limit("maxEndpoints"), limit("maxDirectedLinks")});
    }
    else
        dataset = readDataset(directory);
    datasetLoaded = true;
}

const AcousticChannelData::Track& AcousticChannelData::requireMobileTrack(const char *id)
{
    if (!par("preloadMobileTracks").boolValue())
        throw cRuntimeError("Mobile acoustic playback requires a version 2 dataset owner");
    ensureDatasetLoaded();
    const auto track = dataset.mobileTracks.find(id);
    if (track == dataset.mobileTracks.end())
        throw cRuntimeError("Dataset '%s': unknown mobile endpoint '%s'", dataset.id.c_str(), id);
    return track->second;
}

void AcousticChannelData::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL)
        ensureDatasetLoaded();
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
            if (dataset.mobileTracks.empty()) {
                auto stationary = dynamic_cast<StationaryMobility *>(mobility);
                if (!stationary || typeid(*stationary) != typeid(StationaryMobility) ||
                    stationary->par("initFromDisplayString").boolValue() ||
                    stationary->par("updateFromDisplayString").boolValue() ||
                    !endpointByMobility.emplace(mobility, id).second ||
                    mobility->getCurrentPosition().distance(position->second) > dataset.positionToleranceM)
                    throw cRuntimeError("Dataset '%s': invalid stationary endpoint '%s'", dataset.id.c_str(), id.c_str());
            }
            else {
                auto mobile = dynamic_cast<MobileAcousticMobility *>(mobility);
                if (!mobile || !mobile->isBoundTo(this, id) || !endpointByMobility.emplace(mobile, id).second ||
                    mobile->getCurrentPosition().distance(position->second) > dataset.positionToleranceM)
                    throw cRuntimeError("Dataset '%s': invalid mobile endpoint '%s'", dataset.id.c_str(), id.c_str());
            }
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

void AcousticChannelData::validateLookup(const ITransmission *transmission, const std::string& tx, const std::string& rx) const
{
    if (!dataset.mobileTracks.empty() && !par("mobileReplayEnabled").boolValue())
        throw cRuntimeError("Version 2 acoustic replay is unavailable in the reader-only configuration");
    validateRadios();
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
}

const AcousticChannelData::Snapshot& AcousticChannelData::lookup(const ITransmission *transmission,
        const IMobility *receiverMobility) const
{
    const auto& tx = getEndpoint(transmission->getTransmitterRadio()->getAntenna()->getMobility());
    const auto& rx = getEndpoint(receiverMobility);
    validateLookup(transmission, tx, rx);
    return dataset.lookup(tx, rx, transmission->getStartTime());
}

AcousticChannelData::SnapshotSelection AcousticChannelData::selectSnapshot(const ITransmission *transmission,
        const IMobility *receiverMobility) const
{
    const auto& tx = getEndpoint(transmission->getTransmitterRadio()->getAntenna()->getMobility());
    const auto& rx = getEndpoint(receiverMobility);
    validateLookup(transmission, tx, rx);
    return dataset.selectSnapshot(tx, rx, transmission->getStartTime(), par("interpolateSnapshots").boolValue());
}

void AcousticChannelData::validateDepartureGeometry(const ITransmission *transmission, const IMobility *receiverMobility,
        const Coord& receiverPosition) const
{
    if (dataset.mobileTracks.empty())
        return;
    const auto departure = transmission->getStartTime();
    if (departure != simTime())
        throw cRuntimeError("Dataset '%s': mobile arrival must be registered at departure", dataset.id.c_str());
    const auto& tx = getEndpoint(transmission->getTransmitterRadio()->getAntenna()->getMobility());
    const auto& rx = getEndpoint(receiverMobility);
    const auto checkPosition = [&](const std::string& endpoint, const Coord& position) {
        const double difference = dataset.mobileTracks.at(endpoint).positionAt(departure).distance(position);
        if (!std::isfinite(difference) || difference > dataset.positionToleranceM)
            throw cRuntimeError("Dataset '%s': mobile endpoint '%s' disagrees with its track at departure %s",
                    dataset.id.c_str(), endpoint.c_str(), departure.str().c_str());
    };
    checkPosition(tx, transmission->getStartPosition());
    checkPosition(rx, receiverPosition);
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
