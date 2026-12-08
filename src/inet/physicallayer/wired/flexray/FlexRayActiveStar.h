//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYACTIVESTAR_H
#define __INET_FLEXRAYACTIVESTAR_H

#include <map>
#include <memory>

#include "inet/common/SimpleModule.h"
#include "inet/common/scenario/IScriptable.h"
#include "inet/physicallayer/wired/flexray/FlexRayWakeupDetector.h"
#include "inet/physicallayer/wired/flexray/FlexRayWireSignal.h"

namespace inet::flexray {

class INET_API FlexRayActiveStar : public SimpleModule, public IScriptable
{
  protected:
    struct Ingress {
        std::unique_ptr<FlexRayWireSignal> signal;
        int branch;
        simtime_t end;
        simtime_t forwardAt;
        bool selected = false;
        bool forwarded = false;
        std::vector<long> outgoingIds;
    };

    struct BranchWakeup {
        FlexRayWakeupDetector detector;
        cMessage *timer = nullptr;
    };

    std::map<long, Ingress> ingress;
    std::vector<bool> enabled;
    std::vector<BranchWakeup> wakeupBranches;
    simtime_t forwardingDelay;
    simtime_t setupWindow;
    simtime_t reactionTime;
    simtime_t selectedAt;
    bool asleep = false;
    cMessage *forwardTimer = nullptr;
    cMessage *reactionTimer = nullptr;
    simsignal_t wakeupDetectedSignal;
    simsignal_t starStateSignal;
    simsignal_t branchForwardedSignal;
    simsignal_t branchShortenedSignal;
    simsignal_t branchStateChangedSignal;

    void initialize(int stage) override;
    void handleMessage(cMessage *message) override;
    void processCommand(const cXMLElement& node) override;
    void acceptSignal(FlexRayWireSignal *signal);
    void selectIngress(Ingress& input);
    void propagateUpdate(Ingress& input, const FlexRayWireSignal& update);
    void forwardSignal(Ingress& input);
    void updateStar();
    void startWakeupReaction(int branch);
    void enableForwarding();

  public:
    ~FlexRayActiveStar();
};

} // namespace inet::flexray

#endif
