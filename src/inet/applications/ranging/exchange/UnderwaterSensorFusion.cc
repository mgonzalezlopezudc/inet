// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <sstream>

#include "inet/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/applications/ranging/exchange/FusedPositionEstimate.h"
#include "inet/applications/ranging/exchange/SyntheticRangingEndpoint.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {

Register_Class(FusedPositionEstimate);

struct NavigationSample : cObject {
    double dt = 0;
    Coord displacement;
    double depth = 0;
};

Register_Class(NavigationSample);

namespace {

using Vector = std::array<double, 7>;
using Matrix = std::array<Vector, 7>;

struct FusionState {
    Vector estimate{};
    Matrix covariance{};
};

double square(double value) { return value * value; }

double positive(cModule *module, const char *name, bool allowZero = false)
{
    double value = module->par(name).doubleValue();
    if (!std::isfinite(value) || value < 0 || (!allowZero && value == 0))
        throw cRuntimeError("Invalid %s in %s", name, module->getFullPath().c_str());
    return value;
}

} // namespace

class UnderwaterNavigationSensor : public ApplicationBase, public cListener
{
  private:
    IMobility *mobility = nullptr;
    SyntheticRangingEndpoint *endpoint = nullptr;
    cMessage *timer = nullptr;
    simtime_t previousTime;
    Coord previousPosition;
    bool first = true;
    double interval, motionNoise, depthNoise, rangeNoise;
    void metric(const char *name, double value) { emit(registerSignal(name), value); }
    double noise(double stddev, int rng) { return stddev == 0 ? 0 : normal(0, stddev, rng); }

  protected:
    virtual void initialize(int stage) override {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            interval = positive(this, "interval");
            motionNoise = positive(this, "velocityNoiseStd", true);
            depthNoise = positive(this, "depthNoiseStd", true);
            rangeNoise = positive(this, "rangeNoiseStd", true);
            timer = new cMessage("navigationSample");
        }
        else if (stage == INITSTAGE_TRANSPORT_LAYER) {
            mobility = check_and_cast<IMobility *>(getModuleByPath(par("mobilityModule")));
            endpoint = check_and_cast<SyntheticRangingEndpoint *>(getModuleByPath(par("endpointModule")));
            endpoint->subscribe("observationGroup", this);
        }
    }
    virtual void handleStartOperation(LifecycleOperation *operation) override {
        first = true;
        scheduleAt(simTime(), timer);
    }
    virtual void handleStopOperation(LifecycleOperation *operation) override { cancelEvent(timer); }
    virtual void handleCrashOperation(LifecycleOperation *operation) override { cancelEvent(timer); }
    virtual void handleMessageWhenUp(cMessage *message) override {
        if (message != timer)
            throw cRuntimeError("Unexpected message");
        Coord position = mobility->getCurrentPosition();
        NavigationSample sample;
        if (!first) {
            sample.dt = (simTime() - previousTime).dbl();
            Coord error(par("velocityBiasX").doubleValue() + noise(motionNoise, 0),
                par("velocityBiasY").doubleValue() + noise(motionNoise, 0),
                par("velocityBiasZ").doubleValue() + noise(motionNoise, 0));
            sample.displacement = position - previousPosition + error * sample.dt;
        }
        sample.depth = par("surfaceZ").doubleValue() - position.z + par("depthBias").doubleValue() + noise(depthNoise, 0);
        first = false;
        previousTime = simTime();
        previousPosition = position;
        metric("truthX", position.x);
        metric("truthY", position.y);
        metric("truthZ", position.z);
        metric("deltaX", sample.displacement.x);
        metric("deltaY", sample.displacement.y);
        metric("deltaZ", sample.displacement.z);
        metric("depth", sample.depth);
        emit(registerSignal("navigationSample"), &sample);
        scheduleAfter(interval, timer);
    }
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override {
        if (!isUp())
            return;
        auto group = check_and_cast<SyntheticRangeObservationGroup *>(object);
        auto observations = group->getObservations();
        auto ids = endpoint->getAnchorIds();
        for (auto& range : observations) {
            metric("rangeRaw", range.valueM);
            if (range.valid) {
                range.valueM += par("rangeBias").doubleValue() + noise(rangeNoise, 1);
                if (range.referenceId == par("outlierAnchor").stdstringValue() && simTime() >= par("outlierStart").doubleValue() && simTime() < par("outlierEnd").doubleValue())
                    range.valueM += par("outlierOffset").doubleValue();
                range.valid = std::isfinite(range.valueM) && range.valueM >= 0;
            }
            metric("rangeMeasured", range.valueM);
            metric("rangeValid", range.valid);
            metric("rangeStamp", group->getObservationTime().dbl());
            metric("rangeAnchor", std::distance(ids.begin(), std::find(ids.begin(), ids.end(), range.referenceId)));
        }
        SyntheticRangeObservationGroup measured(group->getFrameId(), group->getObservationTime(), std::move(observations));
        emit(registerSignal("observationGroup"), &measured);
    }
    virtual void preDelete(cComponent *root) override { unsubscribeAll(); ApplicationBase::preDelete(root); }

  public:
    virtual ~UnderwaterNavigationSensor() { unsubscribeAll(); cancelAndDelete(timer); }
    const SyntheticRangingEndpoint *getEndpoint() const { return endpoint; }
};

Define_Module(UnderwaterNavigationSensor);

class UnderwaterPositionFusion : public ApplicationBase, public cListener
{
  private:
    struct Range {
        simtime_t stamp;
        Coord anchor;
        double measurement;
        bool fresh = true;
    };
    struct Frame {
        simtime_t time;
        NavigationSample sample;
        std::vector<Range> ranges;
        FusionState after;
    };
    UnderwaterNavigationSensor *sensor = nullptr;
    std::map<std::string, Coord> anchors;
    std::deque<Frame> history;
    std::vector<Range> pending;
    FusionState prior;
    double velocityNoise, depthNoise, rangeNoise, biasWalk, rangeBiasWalk, unmodeledMotion, maxSpeed, gate, maxAge;
    bool useMotion, useDepth, useRanges, estimateRangeBias;
    int maxHistory;

    void metric(const char *name, double value) { emit(registerSignal(name), value); }

    std::map<std::string, double> rangeInformationGains(const FusionState& state) const {
        std::map<std::string, double> gains;
        if (!useRanges)
            return gains;
        for (const auto& entry : anchors) {
            Coord relative(state.estimate[0] - entry.second.x, state.estimate[1] - entry.second.y, state.estimate[2] - entry.second.z);
            double distance = relative.length();
            double reduction = 0;
            if (distance > 1e-9) {
                Vector h{relative.x / distance, relative.y / distance, relative.z / distance, 0, 0, 0, estimateRangeBias ? 1.0 : 0.0};
                Vector cross{};
                double variance = square(rangeNoise);
                for (int i = 0; i < 7; ++i) {
                    for (int j = 0; j < 7; ++j)
                        cross[i] += state.covariance[i][j] * h[j];
                    variance += h[i] * cross[i];
                }
                // The scalar range update reduces the position covariance
                // trace by the squared position part of P*H' divided by S.
                if (variance > 0)
                    reduction = (square(cross[0]) + square(cross[1]) + square(cross[2])) / variance;
            }
            gains.emplace(entry.first, reduction);
        }
        return gains;
    }

    // The state comprises position, three velocity biases and a common range bias.
    void predict(FusionState& state, const NavigationSample& sample) const {
        double dt = sample.dt;
        const double displacement[] = {sample.displacement.x, sample.displacement.y, sample.displacement.z};
        Matrix transition{};
        for (int i = 0; i < 7; ++i)
            transition[i][i] = 1;
        for (int i = 0; i < 3; ++i) {
            if (useMotion) {
                state.estimate[i] += displacement[i] - state.estimate[i + 3] * dt;
                transition[i][i + 3] = -dt;
            }
        }
        Matrix covariance{};
        for (int i = 0; i < 7; ++i)
            for (int j = 0; j < 7; ++j)
                for (int k = 0; k < 7; ++k)
                    for (int l = 0; l < 7; ++l)
                        covariance[i][j] += transition[i][k] * state.covariance[k][l] * transition[j][l];
        for (int i = 0; i < 3; ++i) {
            covariance[i][i] += useMotion ? square(velocityNoise * dt) : square(unmodeledMotion) * dt;
            if (useMotion)
                covariance[i + 3][i + 3] += square(biasWalk) * dt;
        }
        if (estimateRangeBias)
            covariance[6][6] += square(rangeBiasWalk) * dt;
        state.covariance = covariance;
    }

    // Scalar measurement update, using the Joseph form to preserve covariance symmetry and positivity.
    bool update(FusionState& state, const Vector& jacobian, double residual, double variance, double& nis) const {
        Vector gain{};
        double innovationVariance = variance;
        for (int i = 0; i < 7; ++i) {
            for (int j = 0; j < 7; ++j)
                gain[i] += state.covariance[i][j] * jacobian[j];
            innovationVariance += jacobian[i] * gain[i];
        }
        nis = square(residual) / innovationVariance;
        if (!std::isfinite(nis) || (gate > 0 && nis > gate))
            return false;
        Matrix correction{};
        for (int i = 0; i < 7; ++i) {
            gain[i] /= innovationVariance;
            state.estimate[i] += gain[i] * residual;
            for (int j = 0; j < 7; ++j)
                correction[i][j] = (i == j ? 1 : 0) - gain[i] * jacobian[j];
        }
        Matrix covariance{};
        for (int i = 0; i < 7; ++i)
            for (int j = 0; j < 7; ++j) {
                for (int k = 0; k < 7; ++k)
                    for (int l = 0; l < 7; ++l)
                        covariance[i][j] += correction[i][k] * state.covariance[k][l] * correction[j][l];
                covariance[i][j] += variance * gain[i] * gain[j];
            }
        state.covariance = covariance;
        return true;
    }

    void replay(size_t first) {
        FusionState state = first == 0 ? prior : history[first - 1].after;
        for (size_t i = first; i < history.size(); ++i) {
            auto& frame = history[i];
            predict(state, frame.sample);
            double nis;
            if (useDepth)
                update(state, Vector{0, 0, 1}, par("surfaceZ").doubleValue() - frame.sample.depth - state.estimate[2], square(depthNoise), nis);
            for (auto& range : frame.ranges) {
                Coord relative(state.estimate[0] - range.anchor.x, state.estimate[1] - range.anchor.y, state.estimate[2] - range.anchor.z);
                double distance = relative.length();
                double residual = range.measurement - distance - state.estimate[6];
                nis = NAN;
                bool accepted = false;
                if (distance > 1e-9) {
                    Vector jacobian{relative.x / distance, relative.y / distance, relative.z / distance, 0, 0, 0, estimateRangeBias ? 1.0 : 0.0};
                    double timingError = maxSpeed * std::abs((range.stamp - frame.time).dbl());
                    accepted = update(state, jacobian, residual, square(rangeNoise) + square(timingError), nis);
                }
                if (range.fresh) {
                    metric("rangeAccepted", accepted);
                    metric("rangeInnovation", residual);
                    metric("rangeNis", nis);
                    metric("rangeAge", (simTime() - range.stamp).dbl());
                    range.fresh = false;
                }
            }
            frame.after = state;
        }
    }

    void processSample(const NavigationSample& sample) {
        // A newly started estimator has no displacement history before its first sample.
        NavigationSample current = sample;
        if (history.empty()) {
            current.dt = 0;
            current.displacement = Coord::ZERO;
        }
        history.push_back({simTime(), current, {}, {}});
        size_t first = history.size() - 1;
        for (const auto& range : pending) {
            if (range.stamp < history.front().time || simTime() - range.stamp > maxAge) {
                metric("rangeDiscarded", 1);
                continue;
            }
            size_t nearest = 0;
            for (size_t i = 1; i < history.size(); ++i)
                if (std::abs((history[i].time - range.stamp).dbl()) < std::abs((history[nearest].time - range.stamp).dbl()))
                    nearest = i;
            history[nearest].ranges.push_back(range);
            first = std::min(first, nearest);
        }
        pending.clear();
        replay(first);
        const auto& state = history.back().after;
        const char *names[] = {"estimateX", "estimateY", "estimateZ", "biasX", "biasY", "biasZ", "rangeBiasEstimate"};
        for (int i = 0; i < 7; ++i) {
            if (!std::isfinite(state.estimate[i]) || !std::isfinite(state.covariance[i][i]) || state.covariance[i][i] < 0)
                throw cRuntimeError("Invalid fusion state or covariance");
            metric(names[i], state.estimate[i]);
        }
        metric("sigmaX", std::sqrt(state.covariance[0][0]));
        metric("sigmaY", std::sqrt(state.covariance[1][1]));
        metric("sigmaZ", std::sqrt(state.covariance[2][2]));
        metric("covXY", state.covariance[0][1]);
        metric("covXZ", state.covariance[0][2]);
        metric("covYZ", state.covariance[1][2]);
        metric("rangeBiasVariance", state.covariance[6][6]);
        metric("covXRangeBias", state.covariance[0][6]);
        metric("covYRangeBias", state.covariance[1][6]);
        metric("covZRangeBias", state.covariance[2][6]);
        double uncertainty = std::sqrt(state.covariance[0][0] + state.covariance[1][1] + state.covariance[2][2]);
        metric("positionUncertainty", uncertainty);
        FusedPositionEstimate estimate(par("frameId").stdstringValue(), simTime(),
            Coord(state.estimate[0], state.estimate[1], state.estimate[2]), uncertainty, rangeInformationGains(state));
        emit(registerSignal("positionEstimate"), &estimate);
        while (history.size() > 1 && (history.size() > size_t(maxHistory) || simTime() - history[1].time > maxAge)) {
            prior = history.front().after;
            history.pop_front();
        }
    }

  protected:
    virtual void initialize(int stage) override {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            velocityNoise = positive(this, "velocityNoiseStd", true);
            depthNoise = positive(this, "depthNoiseStd");
            rangeNoise = positive(this, "rangeNoiseStd");
            biasWalk = positive(this, "velocityBiasWalkStd", true);
            rangeBiasWalk = positive(this, "rangeBiasWalkStd", true);
            unmodeledMotion = positive(this, "unmodeledMotionStd", true);
            maxSpeed = positive(this, "maxPlatformSpeed", true);
            gate = positive(this, "innovationGate", true);
            maxAge = positive(this, "maxRangeAge");
            maxHistory = par("maxHistorySamples");
            if (maxHistory < 2)
                throw cRuntimeError("maxHistorySamples must be at least two");
            useMotion = par("useMotion");
            useDepth = par("useDepth");
            useRanges = par("useRanges");
            estimateRangeBias = par("estimateRangeBias");
            std::istringstream input(par("anchorPositions").stdstringValue());
            std::string line;
            while (std::getline(input, line)) {
                std::replace(line.begin(), line.end(), ',', ' ');
                std::istringstream row(line);
                std::string id, extra;
                Coord position;
                if (!(row >> id >> position.x >> position.y >> position.z) || row >> extra || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) || !anchors.emplace(id, position).second)
                    throw cRuntimeError("Invalid or duplicate anchor position: %s", line.c_str());
            }
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER) {
            sensor = check_and_cast<UnderwaterNavigationSensor *>(getModuleByPath(par("sensorModule")));
            auto ids = sensor->getEndpoint()->getAnchorIds();
            std::vector<std::string> configured;
            for (const auto& entry : anchors)
                configured.push_back(entry.first);
            if (ids != configured || sensor->getEndpoint()->getFrameId() != par("frameId").stdstringValue())
                throw cRuntimeError("Sensor and estimator anchor identities or frames differ");
            sensor->subscribe("navigationSample", this);
            sensor->subscribe("observationGroup", this);
        }
    }
    virtual void handleStartOperation(LifecycleOperation *operation) override {
        history.clear();
        pending.clear();
        prior = {};
        prior.estimate = {par("initialX").doubleValue(), par("initialY").doubleValue(), par("initialZ").doubleValue()};
        for (int i = 0; i < 3; ++i) {
            prior.covariance[i][i] = square(positive(this, "initialPositionStd"));
            prior.covariance[i + 3][i + 3] = useMotion ? square(positive(this, "initialVelocityBiasStd", true)) : 0;
        }
        prior.covariance[6][6] = estimateRangeBias ? square(positive(this, "initialRangeBiasStd", true)) : 0;
    }
    virtual void handleStopOperation(LifecycleOperation *operation) override { history.clear(); pending.clear(); }
    virtual void handleCrashOperation(LifecycleOperation *operation) override { history.clear(); pending.clear(); }
    virtual void handleMessageWhenUp(cMessage *message) override { throw cRuntimeError("Unexpected message"); }
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override {
        if (!isUp())
            return;
        if (signal == registerSignal("navigationSample"))
            processSample(*check_and_cast<NavigationSample *>(object));
        else if (useRanges) {
            auto group = check_and_cast<SyntheticRangeObservationGroup *>(object);
            for (const auto& observation : group->getObservations()) {
                auto anchor = anchors.find(observation.referenceId);
                if (!observation.valid || anchor == anchors.end() || group->getFrameId() != par("frameId").stdstringValue() || group->getObservationTime() > simTime())
                    metric("rangeDiscarded", 1);
                else
                    pending.push_back({group->getObservationTime(), anchor->second, observation.valueM});
            }
        }
    }
    virtual void preDelete(cComponent *root) override { unsubscribeAll(); ApplicationBase::preDelete(root); }

  public:
    virtual ~UnderwaterPositionFusion() { unsubscribeAll(); }
};

Define_Module(UnderwaterPositionFusion);

} // namespace inet
