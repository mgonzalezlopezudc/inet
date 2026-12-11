// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONTIMING_H
#define __INET_MARINEOBSERVATIONTIMING_H

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::marineobservation {

struct AvailabilityInterval {
    simtime_t start;
    simtime_t end;
};

inline simtime_t readDuration(const cPar& parameter)
{
    auto seconds = parameter.doubleValue();
    if (!std::isfinite(seconds))
        throw cRuntimeError("Nonfinite %s", parameter.getName());
    auto duration = SimTime(seconds);
    auto tickSeconds = static_cast<double>(duration.raw()) / SimTime::getScale();
    // NED unit conversion can introduce one double rounding step.
    if (seconds != tickSeconds && std::nextafter(seconds, tickSeconds) != tickSeconds)
        throw cRuntimeError("%s is not representable at the simulation time resolution", parameter.getName());
    return duration;
}

// Parse decimal configuration times as ticks without rounding through double.
inline simtime_t parseAvailabilityTime(const std::string& token)
{
    auto invalid = [&]() {
        return cRuntimeError("Invalid or unrepresentable availability time '%s'", token.c_str());
    };
    auto unitPosition = token.find_first_not_of("0123456789.");
    auto unit = unitPosition == std::string::npos ? std::string() : token.substr(unitPosition);
    auto digits = token.substr(0, unitPosition);
    int scale = 0;
    if (!unit.empty() && unit != "s") {
        static const char *const units[] = {"ms", "us", "ns", "ps", "fs", "as"};
        auto it = std::find(std::begin(units), std::end(units), unit);
        if (it == std::end(units))
            throw invalid();
        scale = -3 * (it - std::begin(units) + 1);
    }
    auto dot = digits.find('.');
    if (digits.empty() || dot == 0 || (dot != std::string::npos &&
        (dot + 1 == digits.size() || digits.find('.', dot + 1) != std::string::npos)))
        throw invalid();
    int exponent = scale - SimTime::getScaleExp();
    if (dot != std::string::npos) {
        exponent -= static_cast<int>(digits.size() - dot - 1);
        digits.erase(dot, 1);
    }
    while (!digits.empty() && digits.back() == '0') {
        digits.pop_back();
        exponent++;
    }
    if (digits.empty())
        return SIMTIME_ZERO;
    int64_t value;
    auto result = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (result.ec != std::errc() || exponent < 0)
        throw invalid();
    for (int i = 0; i < exponent; i++) {
        if (value > std::numeric_limits<int64_t>::max() / 10)
            throw invalid();
        value *= 10;
    }
    return SimTime::fromRaw(value);
}

inline std::vector<AvailabilityInterval> readAvailability(const char *text)
{
    std::vector<AvailabilityInterval> availability;
    std::istringstream input(text);
    std::string startText, endText;
    while (input >> startText) {
        if (!(input >> endText))
            throw cRuntimeError("Each availability interval must have a start and an end");
        auto start = parseAvailabilityTime(startText);
        auto end = parseAvailabilityTime(endText);
        if (start >= end || (!availability.empty() && start < availability.back().end))
            throw cRuntimeError("Availability intervals must be sorted, disjoint and nonempty");
        if (!availability.empty() && start == availability.back().end)
            availability.back().end = end;
        else
            availability.push_back({start, end});
    }
    return availability;
}

inline std::optional<simtime_t> getNextServiceTime(std::optional<simtime_t> nextEligible, simtime_t now, const std::vector<AvailabilityInterval>& availability)
{
    if (!nextEligible)
        return std::nullopt;
    auto earliest = std::max(now, *nextEligible);
    if (availability.empty())
        return earliest;
    for (const auto& interval : availability) {
        if (earliest < interval.end)
            return std::max(earliest, interval.start);
    }
    return std::nullopt;
}

} // namespace inet::marineobservation

#endif
