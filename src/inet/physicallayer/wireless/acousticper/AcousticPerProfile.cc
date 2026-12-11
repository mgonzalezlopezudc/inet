// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticper/AcousticPerProfile.h"

#include <climits>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace inet::physicallayer {

AcousticPerProfile::AcousticPerProfile(const char *fileName)
{
    std::ifstream input(fileName);
    if (!input)
        throw cRuntimeError("Cannot open acoustic PER metadata '%s'", fileName);
    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        auto separator = line.find('=');
        if (separator == std::string::npos || separator == 0 || separator + 1 == line.size() ||
            !values.emplace(line.substr(0, separator), line.substr(separator + 1)).second)
            throw cRuntimeError("Invalid acoustic PER metadata row '%s'", line.c_str());
    }
    auto required = [&values](const char *key) -> const std::string& {
        auto it = values.find(key);
        if (it == values.end() || it->second.empty())
            throw cRuntimeError("Missing acoustic PER metadata '%s'", key);
        return it->second;
    };
    auto number = [&required](const char *key, bool allowZero = false) {
        const auto& text = required(key);
        std::istringstream parser(text);
        double result;
        if (!(parser >> result) || !(parser >> std::ws).eof() || !std::isfinite(result) ||
            result < 0 || (!allowZero && result == 0))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
        return result;
    };
    const auto& schema = required("schema");
    phasedTiming = schema == "acoustic-per-v2";
    if ((!phasedTiming && schema != "acoustic-per-v1") || required("conditioning") != "conditional-on-attempt" ||
        required("snirUnits") != "dB" || required("window") != "whole" || required("channel") != "stationary-awgn")
        throw cRuntimeError("Unsupported acoustic PER metadata schema, conditioning or SNIR units");
    profileId = required("profileId");
    statistic = required("statistic");
    if (statistic != "min" && statistic != "mean")
        throw cRuntimeError("Unsupported acoustic PER SNIR statistic");
    centerFrequencyHz = number("centerFrequencyHz");
    bandwidthHz = number("bandwidthHz");
    double payload = number("payloadBits");
    double frame = number("frameBits");
    if (payload != std::floor(payload) || frame != std::floor(frame) || frame < payload || frame > INT_MAX)
        throw cRuntimeError("Invalid acoustic PER packet lengths");
    payloadBits = static_cast<int>(payload);
    frameBits = static_cast<int>(frame);
    if (phasedTiming) {
        if (values.find("bitrateBps") != values.end())
            throw cRuntimeError("A phased acoustic PER profile specifies durations instead of bitrate");
        preambleDuration = SimTime(number("preambleDurationSeconds"));
        headerDuration = SimTime(number("headerDurationSeconds", true));
        dataDuration = SimTime(number("dataDurationSeconds"));
        if (preambleDuration == SIMTIME_ZERO || dataDuration == SIMTIME_ZERO)
            throw cRuntimeError("Simulation time resolution cannot represent the acoustic PER phases");
    }
    else {
        bitrate = number("bitrateBps");
        headerDuration = SimTime((frameBits - payloadBits) / bitrate);
        dataDuration = SimTime(payloadBits / bitrate);
    }
    for (const char *key : {"modulation", "encoding", "channel", "window", "sensitivityConvention", "provenance", "license", "toolVersion", "seed", "trials", "uncertainty"})
        required(key);
    auto unsignedInteger = [&required](const char *key, bool positive) {
        const auto& text = required(key);
        if (!std::all_of(text.begin(), text.end(), [](unsigned char ch) { return std::isdigit(ch); }))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
        std::istringstream parser(text);
        unsigned long long value;
        if (!(parser >> value) || !(parser >> std::ws).eof() || (positive && value == 0))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
    };
    unsignedInteger("seed", false);
    unsignedInteger("trials", true);
}

} // namespace inet::physicallayer
