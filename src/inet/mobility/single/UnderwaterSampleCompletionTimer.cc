// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/INETDefs.h"
#include "inet/mobility/single/UnderwaterSampleCompletion_m.h"

namespace inet {

// Supplies a deterministic local sample completion for the live mission showcase.
/**
 * @ingroup maritime_underwater
 *
 * Uses mission progress to schedule sample completion for the underwater survey.
 */
class UnderwaterSampleCompletionTimer : public cSimpleModule, public cListener
{
  private:
    cModule *mission = nullptr;
    UnderwaterSampleCompletion *completion = nullptr;
    simtime_t delay;

  protected:
    void initialize() override
    {
        delay = par("completionDelay");
        if (delay < SIMTIME_ZERO)
            throw cRuntimeError("Sampling completion delay must be nonnegative");
        mission = getParentModule()->getSubmodule("survey");
        mission->subscribe("sampleRequested", this);
    }

    void receiveSignal(cComponent *, simsignal_t, intval_t requestId, cObject *) override
    {
        Enter_Method_Silent();
        if (completion)
            throw cRuntimeError("Sampling completion is already scheduled");
        completion = new UnderwaterSampleCompletion("sample complete");
        completion->setRequestId(requestId);
        scheduleAfter(delay, completion);
    }

    void handleMessage(cMessage *message) override
    {
        ASSERT(message == completion);
        completion = nullptr;
        sendDirect(message, mission->gate("sampleCompletedIn"));
    }

  public:
    ~UnderwaterSampleCompletionTimer() override
    {
        unsubscribeAll();
        cancelAndDelete(completion);
    }
};

Define_Module(UnderwaterSampleCompletionTimer);

} // namespace inet
