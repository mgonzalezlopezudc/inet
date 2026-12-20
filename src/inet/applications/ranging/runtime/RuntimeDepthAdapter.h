// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_RUNTIMEDEPTHADAPTER_H
#define __INET_RUNTIMEDEPTHADAPTER_H

#include <cstdint>
#include <optional>

#include "inet/applications/ranging/runtime/RuntimeEstimateAdapterBase.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Supplies locally estimated depth to a live depth-based relay as the position estimate changes.
 */
class INET_API RuntimeDepthAdapter : public RuntimeEstimateAdapterBase
{
  private:
    double surfaceZ = 0;

  protected:
    virtual void synchronize() override;
    virtual void withdrawEstimate() override;
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;

  public:
    /**
     * Convert surface elevation minus estimated elevation from metres to millimetres, rounding
     * half up. Negative or unrepresentable depths yield no value.
     */
    static std::optional<uint32_t> convertDepth(double surfaceZ, double estimateZ);
};

} // namespace inet
#endif
