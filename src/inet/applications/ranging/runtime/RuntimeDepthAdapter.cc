// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/ranging/runtime/RuntimeDepthAdapter.h"

#include <cmath>
#include <limits>

#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

Define_Module(RuntimeDepthAdapter);

const simsignal_t RuntimeDepthAdapter::positionEstimateChangedSignal = registerSignal("positionEstimateChanged");

RuntimeDepthAdapter::~RuntimeDepthAdapter()
{
    unsubscribeAll();
}

void RuntimeDepthAdapter::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        surfaceZ = par("surfaceZ").doubleValueInUnit("m");
        if (!std::isfinite(surfaceZ) || par("estimatorModule").stdstringValue().empty() ||
            par("forwarderModule").stdstringValue().empty())
            throw cRuntimeError("Invalid runtime depth adapter configuration");
    }
    else if (stage == INITSTAGE_TRANSPORT_LAYER) {
        auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getModuleByPath(par("estimatorModule").stringValue()));
        auto forwarder = check_and_cast<UnderwaterForwarder *>(getModuleByPath(par("forwarderModule").stringValue()));
        const auto reversePath = forwarder->par("depthAdapterModule").stdstringValue();
        if (getContainingNode(estimator) != getContainingNode(this) || getContainingNode(forwarder) != getContainingNode(this) ||
            !forwarder->par("useLiveDepth").boolValue() || reversePath.empty() ||
            forwarder->getModuleByPath(reversePath.c_str()) != this ||
            estimator->getFrameId() != forwarder->par("dbrEstimateFrame").stdstringValue())
            throw cRuntimeError("Invalid runtime depth adapter association or frame");
        estimatorId = estimator->getId();
        forwarderId = forwarder->getId();
    }
}

std::optional<uint32_t> RuntimeDepthAdapter::convertDepth(double surface, double estimate)
{
    if (!std::isfinite(surface) || !std::isfinite(estimate))
        return std::nullopt;
    const double depth = surface - estimate;
    const double millimetres = depth * 1000;
    if (!std::isfinite(depth) || depth < 0 || !std::isfinite(millimetres) ||
        millimetres > std::numeric_limits<uint32_t>::max())
        return std::nullopt;
    const double whole = std::floor(millimetres);
    const auto rounded = static_cast<uint32_t>(whole) + (millimetres - whole >= 0.5 ? 1u : 0u);
    return rounded;
}

void RuntimeDepthAdapter::synchronize()
{
    auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorId));
    auto forwarder = check_and_cast<UnderwaterForwarder *>(getSimulation()->getModule(forwarderId));
    const auto result = estimator->getResult();
    if (result.status == RuntimeRangePositionEstimator::Status::VALID && result.position && result.expiry) {
        const auto depth = convertDepth(surfaceZ, (*result.position)[2]);
        if (depth) {
            forwarder->updateLiveDepth(*depth, *result.expiry);
            return;
        }
    }
    forwarder->withdrawLiveDepth();
}

void RuntimeDepthAdapter::unsubscribeEstimator()
{
    auto estimator = getSimulation()->getModule(estimatorId);
    if (estimator && estimator->isSubscribed(positionEstimateChangedSignal, this))
        estimator->unsubscribe(positionEstimateChangedSignal, this);
}

void RuntimeDepthAdapter::withdrawDepth()
{
    auto forwarder = getSimulation()->getModule(forwarderId);
    if (forwarder)
        check_and_cast<UnderwaterForwarder *>(forwarder)->withdrawLiveDepth();
}

void RuntimeDepthAdapter::preDelete(cComponent *root)
{
    unsubscribeEstimator();
    ApplicationBase::preDelete(root);
}

void RuntimeDepthAdapter::handleMessageWhenUp(cMessage *message)
{
    throw cRuntimeError("Unexpected runtime depth adapter message '%s'", message->getName());
}

void RuntimeDepthAdapter::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void RuntimeDepthAdapter::handleStartOperation(LifecycleOperation *)
{
    auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorId));
    estimator->subscribe(positionEstimateChangedSignal, this);
    synchronize();
}

void RuntimeDepthAdapter::handleStopOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawDepth();
}

void RuntimeDepthAdapter::handleCrashOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawDepth();
}

void RuntimeDepthAdapter::receiveSignal(cComponent *source, simsignal_t signal, long revision, cObject *details)
{
    if (signal != positionEstimateChangedSignal || source != getSimulation()->getModule(estimatorId) || !isUp())
        return;
    Enter_Method_Silent();
    synchronize();
}

} // namespace inet
