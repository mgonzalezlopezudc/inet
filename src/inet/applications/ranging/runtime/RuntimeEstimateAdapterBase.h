// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_RUNTIMEESTIMATEADAPTERBASE_H
#define __INET_RUNTIMEESTIMATEADAPTERBASE_H

#include "inet/applications/base/ApplicationBase.h"

namespace inet {

class RuntimeRangePositionEstimator;
class UnderwaterForwarder;

class INET_API RuntimeEstimateAdapterBase : public ApplicationBase, public cListener
{
  private:
    static const simsignal_t positionEstimateChangedSignal;
    int estimatorId = -1;
    int forwarderId = -1;

    void unsubscribeEstimator();

  protected:
    void setModules(RuntimeRangePositionEstimator *estimator, UnderwaterForwarder *forwarder);
    RuntimeRangePositionEstimator *getEstimator() const;
    UnderwaterForwarder *getForwarder() const;
    UnderwaterForwarder *findForwarder() const;

    virtual void synchronize() = 0;
    virtual void withdrawEstimate() = 0;

    virtual void preDelete(cComponent *root) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, long revision, cObject *details) override;

  public:
    virtual ~RuntimeEstimateAdapterBase();
};

} // namespace inet
#endif
