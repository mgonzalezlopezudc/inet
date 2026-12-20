// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/ranging/runtime/RuntimeDepthAdapter.h"

#include <cmath>
#include <limits>

#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

Define_Module(RuntimeDepthAdapter);

void RuntimeDepthAdapter::initialize(int stage)
{
    RuntimeEstimateAdapterBase::initialize(stage);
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
        setModules(estimator, forwarder);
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
    auto estimator = getEstimator();
    auto forwarder = getForwarder();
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

void RuntimeDepthAdapter::withdrawEstimate()
{
    if (auto forwarder = findForwarder())
        forwarder->withdrawLiveDepth();
}

void RuntimeDepthAdapter::handleMessageWhenUp(cMessage *message)
{
    throw cRuntimeError("Unexpected runtime depth adapter message '%s'", message->getName());
}

} // namespace inet
