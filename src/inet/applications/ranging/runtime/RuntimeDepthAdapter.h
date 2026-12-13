// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_RUNTIMEDEPTHADAPTER_H
#define __INET_RUNTIMEDEPTHADAPTER_H

#include <cstdint>
#include <optional>

#include "inet/applications/base/ApplicationBase.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Supplies locally estimated depth to a live depth-based relay as the position estimate changes.
 */
class INET_API RuntimeDepthAdapter : public ApplicationBase, public cListener
{
  private:
    static const simsignal_t positionEstimateChangedSignal;
    int estimatorId = -1;
    int forwarderId = -1;
    double surfaceZ = 0;

    void synchronize();
    void unsubscribeEstimator();
    void withdrawDepth();

  protected:
    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, long revision, cObject *details) override;

  public:
    virtual ~RuntimeDepthAdapter();
    /**
     * Convert surface elevation minus estimated elevation from metres to millimetres, rounding
     * half up. Negative or unrepresentable depths yield no value.
     */
    static std::optional<uint32_t> convertDepth(double surfaceZ, double estimateZ);
};

} // namespace inet
#endif
