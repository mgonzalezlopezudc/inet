// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/applications/ranging/exchange/SyntheticRangingEndpoint.h"
#include "inet/common/ModuleAccess.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <regex>
#include <set>
#include <sstream>

namespace inet {

Define_Module(RuntimeRangePositionEstimator);

const simsignal_t RuntimeRangePositionEstimator::positionEstimateChangedSignal = registerSignal("positionEstimateChanged");

RuntimeRangePositionEstimator::~RuntimeRangePositionEstimator()
{
    cancelAndDelete(expiryTimer);
}

void RuntimeRangePositionEstimator::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_TRANSPORT_LAYER) {
        const auto path = par("producerModule").stdstringValue();
        if (!path.empty()) {
            auto producer = check_and_cast<SyntheticRangingEndpoint *>(getModuleByPath(path.c_str()));
            const auto backPath = producer->par("estimatorModule").stdstringValue();
            if (backPath.empty() || producer->getModuleByPath(backPath.c_str()) != this ||
                getContainingNode(producer) != getContainingNode(this) || !producer->isSequentialAcquisition() ||
                producer->getFrameId() != frameId || producer->getAnchorIds() != getAnchorIds())
                throw cRuntimeError("Invalid runtime ranging producer association");
            bindProducer(*producer);
        }
        const auto mobPath = par("mobilityModule").stdstringValue();
        if (!mobPath.empty()) {
            auto mobMod = getModuleByPath(mobPath.c_str());
            if (getContainingNode(mobMod) != getContainingNode(this))
                throw cRuntimeError("Runtime ranging mobility module must belong to the same node");
            mobility = check_and_cast<IMobility *>(mobMod);
        }
    }
    if (stage != INITSTAGE_LOCAL)
        return;
    frameId = par("frameId").stdstringValue();
    maxAge = par("maxObservationAge");
    maxResidual = par("maxRangeResidual").doubleValueInUnit("m");
    motionCompensation = par("motionCompensation");
    deadReckoningFusion = par("deadReckoningFusion");
    drFusionAlpha = par("drFusionAlpha");
    drVelocityBias = {
        par("drVelocityBiasX").doubleValueInUnit("mps"),
        par("drVelocityBiasY").doubleValueInUnit("mps"),
        par("drVelocityBiasZ").doubleValueInUnit("mps")
    };
    const auto mobPath = par("mobilityModule").stdstringValue();
    if (frameId.empty() || maxAge < SIMTIME_ZERO || !std::isfinite(maxResidual) || maxResidual < 0 ||
        !std::isfinite(drFusionAlpha) || drFusionAlpha <= 0 || drFusionAlpha > 1 ||
        !std::isfinite(drVelocityBias[0]) || !std::isfinite(drVelocityBias[1]) || !std::isfinite(drVelocityBias[2]) ||
        ((motionCompensation || deadReckoningFusion) && mobPath.empty()) ||
        (deadReckoningFusion && !motionCompensation))
        throw cRuntimeError("Invalid runtime ranging estimator configuration");
    const auto text = par("anchorPositions").stdstringValue();
    const std::regex referencePattern("[A-Za-z0-9_-]{1,64}");
    const std::regex numberPattern("[+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?");
    size_t begin = 0;
    while (begin < text.size()) {
        const auto end = text.find('\n', begin);
        const auto line = text.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
        const auto first = line.find(',');
        const auto second = first == std::string::npos ? first : line.find(',', first + 1);
        const auto third = second == std::string::npos ? second : line.find(',', second + 1);
        if (first == std::string::npos || second == std::string::npos || third == std::string::npos || line.find(',', third + 1) != std::string::npos)
            throw cRuntimeError("Invalid estimator anchor record");
        const auto id = line.substr(0, first);
        std::array<std::string, 3> values = {line.substr(first + 1, second - first - 1), line.substr(second + 1, third - second - 1), line.substr(third + 1)};
        std::array<double, 3> position;
        for (size_t i = 0; i < 3; ++i) {
            std::istringstream input(values[i]);
            input.imbue(std::locale::classic());
            input >> std::noskipws >> position[i];
            if (!std::regex_match(values[i], numberPattern) || !input || !input.eof() || !std::isfinite(position[i]) || std::abs(position[i]) > 1e6)
                throw cRuntimeError("Invalid estimator anchor coordinate");
        }
        if (!std::regex_match(id, referencePattern) || !anchors.emplace(id, position).second || anchors.size() > 64)
            throw cRuntimeError("Invalid estimator anchor identity");
        if (end == std::string::npos)
            break;
        begin = end + 1;
    }
    if (anchors.size() < 4)
        throw cRuntimeError("Runtime ranging estimator requires at least four anchors");
    expiryTimer = new cMessage("range observation expiry");
}

std::vector<std::string> RuntimeRangePositionEstimator::getAnchorIds() const
{
    std::vector<std::string> ids;
    for (const auto& [id, position] : anchors)
        ids.push_back(id);
    return ids;
}

void RuntimeRangePositionEstimator::bindProducer(const cModule& producer)
{
    if (producerId != -1 && producerId != producer.getId())
        throw cRuntimeError("Runtime ranging estimator already has a producer");
    producerId = producer.getId();
}

void RuntimeRangePositionEstimator::validateCaller(const cModule *caller, const cModule& producer) const
{
    if (producerId == -1 || producer.getId() != producerId || caller != &producer)
        throw cRuntimeError("Unauthorized runtime ranging observation producer");
}

void RuntimeRangePositionEstimator::acceptObservationGroup(const cModule& producer, const SyntheticRangeObservationGroup& group)
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    validateCaller(caller, producer);
    if (!isUp())
        return;
    const auto stamp = group.getObservationTime();
    if (group.getFrameId() != frameId || group.getObservations().empty() || stamp < SIMTIME_ZERO || stamp > simTime() ||
        maxAge.raw() >= SimTime::getMaxTime().raw() - stamp.raw())
        throw cRuntimeError("Invalid runtime ranging observation group");
    const auto expiry = SimTime::fromRaw(stamp.raw() + maxAge.raw() + 1);
    std::set<std::string> ids;
    for (const auto& item : group.getObservations()) {
        if (!anchors.count(item.referenceId) || !ids.insert(item.referenceId).second ||
            (item.valid && (!std::isfinite(item.valueM) || item.valueM < 0 || item.valueM > 2e6)))
            throw cRuntimeError("Invalid runtime ranging observation");
    }
    const auto previous = result;
    for (auto it = samples.begin(); it != samples.end(); ) {
        if (it->second.expiry <= simTime())
            it = samples.erase(it);
        else
            ++it;
    }
    if (expiry > simTime()) {
        const auto drAtStamp = (motionCompensation || deadReckoningFusion) ?
            getDeadReckonedPosition(stamp) : std::array<double, 3>{0, 0, 0};
        for (const auto& item : group.getObservations()) {
            auto it = samples.find(item.referenceId);
            if (it == samples.end() || it->second.timestamp < stamp)
                samples[item.referenceId] = {stamp, expiry, item.valueM, item.valid, false, drAtStamp};
            else if (it->second.timestamp == stamp && !it->second.conflict &&
                     (it->second.valid != item.valid || (item.valid && it->second.range != item.valueM))) {
                it->second.valid = false;
                it->second.conflict = true;
            }
        }
    }
    reevaluate();
    scheduleExpiry();
    notifyResultChange(previous);
}

void RuntimeRangePositionEstimator::withdraw(const cModule& producer)
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    validateCaller(caller, producer);
    if (!isUp())
        return;
    const auto previous = result;
    samples.clear();
    fusedFix.reset();
    reevaluate();
    scheduleExpiry();
    notifyResultChange(previous);
}

void RuntimeRangePositionEstimator::notifyResultChange(const Result& previous)
{
    if (previous.status == result.status && previous.references == result.references &&
        previous.oldest == result.oldest && previous.newest == result.newest &&
        previous.residual == result.residual && previous.position == result.position && previous.expiry == result.expiry)
        return;
    if (resultRevision == std::numeric_limits<long>::max())
        throw cRuntimeError("Runtime ranging estimate revision exhausted");
    ++resultRevision;
    emit(positionEstimateChangedSignal, resultRevision);
}

std::array<double, 3> RuntimeRangePositionEstimator::getDeadReckonedPosition(simtime_t at) const
{
    ASSERT(mobility != nullptr);
    const Coord pos = mobility->getCurrentPosition();
    const Coord vel = mobility->getCurrentVelocity();
    const double backDt = (simTime() - at).dbl();
    const double driftDt = (at - drEpoch).dbl();
    return {
        pos.x - vel.x * backDt + drVelocityBias[0] * driftDt,
        pos.y - vel.y * backDt + drVelocityBias[1] * driftDt,
        pos.z - vel.z * backDt + drVelocityBias[2] * driftDt
    };
}

void RuntimeRangePositionEstimator::reevaluate()
{
    result = {};
    std::vector<std::pair<std::array<double, 3>, double>> usable;
    std::vector<MobileObservation> mobileUsable;
    std::array<double, 3> refDrPos = {};
    for (const auto& [id, sample] : samples) {
        if (!sample.valid || sample.expiry <= simTime())
            continue;
        result.references.push_back(id);
        result.oldest = result.oldest ? std::min(*result.oldest, sample.timestamp) : sample.timestamp;
        if (!result.newest || sample.timestamp >= *result.newest) {
            result.newest = sample.timestamp;
            refDrPos = sample.drPosition;
        }
        usable.emplace_back(anchors.at(id), sample.range);
        if (motionCompensation)
            mobileUsable.push_back({anchors.at(id), sample.range, sample.drPosition});
    }
    const auto fit = motionCompensation ?
        solveMobileRanges(mobileUsable, refDrPos, maxResidual) : solveRanges(usable, maxResidual);
    result.status = fit.status;
    result.residual = fit.residual;
    result.position = fit.position;
    if (result.status == Status::VALID) {
        result.expiry = SimTime::fromRaw(result.oldest->raw() + maxAge.raw() + 1);
        if (deadReckoningFusion && result.position) {
            std::array<double, 3> fused = *result.position;
            if (fusedFix && fusedFix->expiry > simTime() && drFusionAlpha < 1.0) {
                for (size_t j = 0; j < 3; ++j) {
                    const double prior = fusedFix->position[j] + (refDrPos[j] - fusedFix->drPosition[j]);
                    fused[j] = drFusionAlpha * fused[j] + (1.0 - drFusionAlpha) * prior;
                }
            }
            fusedFix = FusedFix{fused, refDrPos, *result.expiry};
            result.position = fused;
        }
    }
    else if (deadReckoningFusion)
        fusedFix.reset();
}

RuntimeRangePositionEstimator::Result RuntimeRangePositionEstimator::solveMobileRanges(
        const std::vector<MobileObservation>& observations,
        const std::array<double, 3>& referenceDrPosition, double maxResidual)
{
    for (double c : referenceDrPosition) {
        if (!std::isfinite(c)) {
            Result invalid;
            invalid.status = Status::INVALID_SOLUTION;
            return invalid;
        }
    }
    std::vector<std::pair<std::array<double, 3>, double>> shifted;
    shifted.reserve(observations.size());
    for (const auto& obs : observations) {
        std::array<double, 3> virtualAnchor = {};
        for (size_t j = 0; j < 3; ++j) {
            if (!std::isfinite(obs.drPosition[j])) {
                Result invalid;
                invalid.status = Status::INVALID_SOLUTION;
                return invalid;
            }
            virtualAnchor[j] = obs.anchor[j] + (referenceDrPosition[j] - obs.drPosition[j]);
        }
        shifted.emplace_back(virtualAnchor, obs.range);
    }
    return solveRanges(shifted, maxResidual);
}

RuntimeRangePositionEstimator::Result RuntimeRangePositionEstimator::solveRanges(
        const std::vector<std::pair<std::array<double, 3>, double>>& usable, double maxResidual)
{
    Result result;
    if (!std::isfinite(maxResidual) || maxResidual < 0 || usable.size() > 64) {
        result.status = Status::INVALID_SOLUTION;
        return result;
    }
    for (const auto& [anchor, range] : usable) {
        if (!std::isfinite(range) || range < 0 || range > 2e6) {
            result.status = Status::INVALID_SOLUTION;
            return result;
        }
        for (const double coordinate : anchor) {
            if (!std::isfinite(coordinate) || std::abs(coordinate) > 1e6) {
                result.status = Status::INVALID_SOLUTION;
                return result;
            }
        }
    }
    if (usable.size() < 4)
        return result;
    const size_t rows = usable.size() - 1;
    std::vector<std::array<double, 3>> matrix(rows);
    std::vector<double> rhs(rows);
    const auto& origin = usable[0].first;
    for (size_t i = 0; i < rows; ++i) {
        double norm = 0;
        for (size_t j = 0; j < 3; ++j) {
            const auto delta = usable[i + 1].first[j] - origin[j];
            matrix[i][j] = 2 * delta;
            norm += delta * delta;
        }
        rhs[i] = norm + usable[0].second * usable[0].second - usable[i + 1].second * usable[i + 1].second;
    }
    std::array<int, 3> permutation = {0, 1, 2};
    for (size_t col = 0; col < 3; ++col) {
        size_t pivot = col;
        double best = -1;
        for (size_t candidate = col; candidate < 3; ++candidate) {
            double norm = 0;
            for (size_t i = col; i < rows; ++i)
                norm += matrix[i][candidate] * matrix[i][candidate];
            if (norm > best) {
                best = norm;
                pivot = candidate;
            }
        }
        for (auto& row : matrix)
            std::swap(row[col], row[pivot]);
        std::swap(permutation[col], permutation[pivot]);
        double norm = 0;
        for (size_t i = col; i < rows; ++i)
            norm = std::hypot(norm, matrix[i][col]);
        if (norm == 0) {
            result.status = Status::RANK_DEFICIENT;
            return result;
        }
        const double alpha = -std::copysign(norm, matrix[col][col]);
        std::vector<double> reflector(rows - col);
        for (size_t i = col; i < rows; ++i)
            reflector[i - col] = matrix[i][col];
        reflector[0] -= alpha;
        double square = 0;
        for (double v : reflector)
            square += v * v;
        for (size_t j = col; j < 3; ++j) {
            double dot = 0;
            for (size_t i = col; i < rows; ++i)
                dot += reflector[i - col] * matrix[i][j];
            for (size_t i = col; i < rows; ++i)
                matrix[i][j] -= 2 * reflector[i - col] * dot / square;
        }
        double dot = 0;
        for (size_t i = col; i < rows; ++i)
            dot += reflector[i - col] * rhs[i];
        for (size_t i = col; i < rows; ++i)
            rhs[i] -= 2 * reflector[i - col] * dot / square;
    }
    const double smallest = std::min({std::abs(matrix[0][0]), std::abs(matrix[1][1]), std::abs(matrix[2][2])});
    const double largest = std::max({std::abs(matrix[0][0]), std::abs(matrix[1][1]), std::abs(matrix[2][2])});
    if (largest == 0 || smallest / largest < 1e-10) {
        result.status = Status::RANK_DEFICIENT;
        return result;
    }
    std::array<double, 3> y{}, position{};
    for (int i = 2; i >= 0; --i) {
        double value = rhs[i];
        for (int j = i + 1; j < 3; ++j)
            value -= matrix[i][j] * y[j];
        y[i] = value / matrix[i][i];
    }
    for (size_t i = 0; i < 3; ++i)
        position[permutation[i]] = y[i] + origin[permutation[i]];
    for (double coordinate : position) {
        if (!std::isfinite(coordinate) || std::abs(coordinate) > 1e6) {
            result.status = Status::INVALID_SOLUTION;
            return result;
        }
    }
    double squared = 0;
    for (const auto& [anchor, range] : usable) {
        const double difference = std::hypot(std::hypot(position[0] - anchor[0], position[1] - anchor[1]), position[2] - anchor[2]) - range;
        squared += difference * difference;
    }
    const double residual = std::sqrt(squared / usable.size());
    if (!std::isfinite(residual)) {
        result.status = Status::INVALID_SOLUTION;
        return result;
    }
    result.residual = residual;
    if (residual > maxResidual) {
        result.status = Status::RESIDUAL_EXCEEDED;
        return result;
    }
    result.status = Status::VALID;
    result.position = position;
    return result;
}

void RuntimeRangePositionEstimator::scheduleExpiry()
{
    cancelEvent(expiryTimer);
    std::optional<simtime_t> next;
    for (const auto& [id, sample] : samples) {
        if (!next || sample.expiry < *next)
            next = sample.expiry;
    }
    if (next)
        scheduleAt(*next, expiryTimer);
}

RuntimeRangePositionEstimator::Result RuntimeRangePositionEstimator::getResult() const
{
    if (!isUp()) {
        Result down;
        down.status = Status::DOWN;
        return down;
    }
    auto copy = result;
    for (const auto& [id, sample] : samples) {
        if (sample.valid && sample.expiry <= simTime()) {
            copy = {};
            copy.status = Status::EXPIRED;
            break;
        }
    }
    if (deadReckoningFusion && copy.status == Status::VALID && copy.position && fusedFix) {
        const auto currentDr = getDeadReckonedPosition(simTime());
        std::array<double, 3> propagated = {};
        for (size_t j = 0; j < 3; ++j)
            propagated[j] = fusedFix->position[j] + (currentDr[j] - fusedFix->drPosition[j]);
        copy.position = propagated;
    }
    return copy;
}

void RuntimeRangePositionEstimator::handleMessageWhenUp(cMessage *message)
{
    if (message != expiryTimer)
        throw cRuntimeError("Unexpected runtime ranging estimator message");
    const auto previous = result;
    for (auto it = samples.begin(); it != samples.end(); ) {
        if (it->second.expiry <= simTime())
            it = samples.erase(it);
        else
            ++it;
    }
    reevaluate();
    scheduleExpiry();
    notifyResultChange(previous);
}

void RuntimeRangePositionEstimator::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void RuntimeRangePositionEstimator::handleStartOperation(LifecycleOperation *)
{
    const auto previous = result;
    drEpoch = simTime();
    samples.clear();
    fusedFix.reset();
    reevaluate();
    notifyResultChange(previous);
}

void RuntimeRangePositionEstimator::handleStopOperation(LifecycleOperation *)
{
    const auto previous = result;
    cancelEvent(expiryTimer);
    samples.clear();
    fusedFix.reset();
    reevaluate();
    result.status = Status::DOWN;
    notifyResultChange(previous);
}

void RuntimeRangePositionEstimator::handleCrashOperation(LifecycleOperation *)
{
    const auto previous = result;
    cancelEvent(expiryTimer);
    samples.clear();
    fusedFix.reset();
    reevaluate();
    result.status = Status::DOWN;
    notifyResultChange(previous);
}

} // namespace inet
