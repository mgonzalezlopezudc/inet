// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/ranging/runtime/RuntimePositionAdapter.h"

#include <cmath>

#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

namespace {
constexpr int64_t MAX_VBF_COORDINATE_MM = 100000000;
} // namespace

Define_Module(RuntimePositionAdapter);

const simsignal_t RuntimePositionAdapter::positionEstimateChangedSignal = registerSignal("positionEstimateChanged");

RuntimePositionAdapter::~RuntimePositionAdapter()
{
    unsubscribeAll();
}

void RuntimePositionAdapter::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        if (par("estimatorModule").stdstringValue().empty() ||
            par("forwarderModule").stdstringValue().empty())
            throw cRuntimeError("Invalid runtime position adapter configuration");
    }
    else if (stage == INITSTAGE_TRANSPORT_LAYER) {
        auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getModuleByPath(par("estimatorModule").stringValue()));
        auto forwarder = check_and_cast<UnderwaterForwarder *>(getModuleByPath(par("forwarderModule").stringValue()));
        const auto reversePath = forwarder->par("positionAdapterModule").stdstringValue();
        if (getContainingNode(estimator) != getContainingNode(this) || getContainingNode(forwarder) != getContainingNode(this) ||
            !forwarder->par("useLivePosition").boolValue() || reversePath.empty() ||
            forwarder->getModuleByPath(reversePath.c_str()) != this ||
            estimator->getFrameId() != forwarder->par("vbfEstimateFrame").stdstringValue())
            throw cRuntimeError("Invalid runtime position adapter association or frame");
        estimatorId = estimator->getId();
        forwarderId = forwarder->getId();
    }
}

std::optional<std::array<int64_t, 3>> RuntimePositionAdapter::convertPosition(const std::array<double, 3>& estimateMeters)
{
    std::array<int64_t, 3> result = {};
    for (size_t i = 0; i < 3; i++) {
        const double meters = estimateMeters[i];
        if (!std::isfinite(meters) || std::abs(meters) > MAX_VBF_COORDINATE_MM / 1000.0)
            return std::nullopt;
        const int64_t mm = std::llround(meters * 1000.0);
        if (std::abs(mm) > MAX_VBF_COORDINATE_MM)
            return std::nullopt;
        result[i] = mm;
    }
    return result;
}

void RuntimePositionAdapter::synchronize()
{
    auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorId));
    auto forwarder = check_and_cast<UnderwaterForwarder *>(getSimulation()->getModule(forwarderId));
    const auto result = estimator->getResult();
    if (result.status == RuntimeRangePositionEstimator::Status::VALID && result.position && result.expiry) {
        const auto positionMm = convertPosition(*result.position);
        if (positionMm) {
            forwarder->updateLivePosition(*positionMm, *result.expiry);
            return;
        }
    }
    forwarder->withdrawLivePosition();
}

void RuntimePositionAdapter::unsubscribeEstimator()
{
    auto estimator = getSimulation()->getModule(estimatorId);
    if (estimator && estimator->isSubscribed(positionEstimateChangedSignal, this))
        estimator->unsubscribe(positionEstimateChangedSignal, this);
}

void RuntimePositionAdapter::withdrawPosition()
{
    auto forwarder = getSimulation()->getModule(forwarderId);
    if (forwarder)
        check_and_cast<UnderwaterForwarder *>(forwarder)->withdrawLivePosition();
}

void RuntimePositionAdapter::preDelete(cComponent *root)
{
    unsubscribeEstimator();
    ApplicationBase::preDelete(root);
}

void RuntimePositionAdapter::handleMessageWhenUp(cMessage *message)
{
    throw cRuntimeError("Unexpected runtime position adapter message '%s'", message->getName());
}

void RuntimePositionAdapter::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void RuntimePositionAdapter::handleStartOperation(LifecycleOperation *)
{
    auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorId));
    estimator->subscribe(positionEstimateChangedSignal, this);
    synchronize();
}

void RuntimePositionAdapter::handleStopOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawPosition();
}

void RuntimePositionAdapter::handleCrashOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawPosition();
}

void RuntimePositionAdapter::receiveSignal(cComponent *source, simsignal_t signal, long revision, cObject *details)
{
    if (signal != positionEstimateChangedSignal || source != getSimulation()->getModule(estimatorId) || !isUp())
        return;
    Enter_Method_Silent();
    synchronize();
}

} // namespace inet
