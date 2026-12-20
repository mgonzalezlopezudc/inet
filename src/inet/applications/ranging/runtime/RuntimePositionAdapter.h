// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_RUNTIMEPOSITIONADAPTER_H
#define __INET_RUNTIMEPOSITIONADAPTER_H

#include <array>
#include <cstdint>
#include <optional>

#include "inet/applications/ranging/runtime/RuntimeEstimateAdapterBase.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Supplies locally estimated 3D coordinates to a live VBF or HH-VBF relay as the position
 * estimate changes.
 */
class INET_API RuntimePositionAdapter : public RuntimeEstimateAdapterBase
{
  protected:
    virtual void synchronize() override;
    virtual void withdrawEstimate() override;
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;

  public:
    /**
     * Convert estimated 3D coordinates from metres to millimetres using nearest rounding
     * (ties away from zero), matching VBF coordinate quantization. Out-of-range or non-finite
     * coordinates yield no value.
     */
    static std::optional<std::array<int64_t, 3>> convertPosition(const std::array<double, 3>& estimateMeters);
};

} // namespace inet
#endif
