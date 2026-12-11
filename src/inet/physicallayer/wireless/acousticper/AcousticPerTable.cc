// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticper/AcousticPerTable.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace inet::physicallayer {

AcousticPerTable::AcousticPerTable(const char *fileName)
{
    std::ifstream input(fileName);
    if (!input)
        throw cRuntimeError("Cannot open acoustic PER table '%s'", fileName);
    std::string line;
    if (!std::getline(input, line))
        throw cRuntimeError("Acoustic PER table must begin with snir_db,per");
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    if (line != "snir_db,per")
        throw cRuntimeError("Acoustic PER table must begin with snir_db,per");
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        std::istringstream row(line);
        double x, y;
        char comma;
        if (!(row >> x >> comma >> y) || comma != ',' || !(row >> std::ws).eof() ||
            !std::isfinite(x) || !std::isfinite(y) || y < 0 || y > 1 ||
            (!points.empty() && x <= points.back().first))
            throw cRuntimeError("Invalid acoustic PER table row '%s'", line.c_str());
        points.emplace_back(x, y);
    }
    if (points.size() < 2)
        throw cRuntimeError("Acoustic PER table requires at least two rows");
}

std::pair<double, bool> AcousticPerTable::lookup(double linearSnir) const
{
    if (std::isnan(linearSnir) || linearSnir < 0)
        throw cRuntimeError("Invalid linear SNIR %g", linearSnir);
    double db = linearSnir == 0 ? -INFINITY : 10 * std::log10(linearSnir);
    if (db < points.front().first)
        return {points.front().second, true};
    if (db > points.back().first)
        return {points.back().second, true};
    auto upper = std::lower_bound(points.begin(), points.end(), db,
        [](const auto& point, double value) { return point.first < value; });
    if (upper == points.begin() || upper->first == db)
        return {upper->second, false};
    auto lower = upper - 1;
    double fraction = (db - lower->first) / (upper->first - lower->first);
    return {lower->second + fraction * (upper->second - lower->second), false};
}

} // namespace inet::physicallayer
