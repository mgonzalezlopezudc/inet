//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/flexray/FlexRayActiveStar.h"

#include <algorithm>
#include <charconv>
#include <cstring>

namespace inet::flexray {

Define_Module(FlexRayActiveStar);

FlexRayActiveStar::~FlexRayActiveStar()
{
    cancelAndDelete(forwardTimer);
    for (auto& branch : wakeupBranches)
        cancelAndDelete(branch.timer);
    cancelAndDelete(reactionTimer);
}

void FlexRayActiveStar::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage != INITSTAGE_LOCAL)
        return;
    forwardingDelay = par("forwardingDelay");
    setupWindow = par("setupWindow");
    reactionTime = par("wakeupReactionTime");
    if (forwardingDelay < SIMTIME_ZERO || setupWindow < SIMTIME_ZERO || setupWindow > SimTime(500, SIMTIME_NS) ||
        reactionTime < SIMTIME_ZERO || reactionTime > SimTime(70, SIMTIME_US))
        throw cRuntimeError("Invalid FlexRay star forwarding, setup or wakeup timing");

    enabled.resize(gateSize("branch"), true);
    for (auto branch : cStringTokenizer(par("disabledBranches").stringValue()).asIntVector()) {
        if (branch < 0 || branch >= static_cast<int>(enabled.size()))
            throw cRuntimeError("Invalid disabled FlexRay star branch %d", branch);
        enabled[branch] = false;
    }
    for (int branch = 0; branch < static_cast<int>(enabled.size()); branch++) {
        gate("branch$i", branch)->setDeliverImmediately(true);
        auto out = gate("branch$o", branch);
        if (out->isConnected())
            check_and_cast<cDatarateChannel *>(out->getTransmissionChannel())->setMode(cDatarateChannel::MULTI);
    }
    setTxUpdateSupport(true);
    asleep = par("initiallyAsleep");
    if (asleep) {
        wakeupBranches.resize(enabled.size());
        for (auto& branch : wakeupBranches) {
            branch.detector.configure(SimTime(4, SIMTIME_US), SimTime(4, SIMTIME_US), SimTime(48, SIMTIME_US));
            branch.timer = new cMessage("wakeupTimer");
            branch.timer->setSchedulingPriority(-9);
        }
    }
    forwardTimer = new cMessage("forwardTimer");
    forwardTimer->setSchedulingPriority(-10);
    reactionTimer = new cMessage("reactionTimer");
    reactionTimer->setSchedulingPriority(-9);
    wakeupDetectedSignal = registerSignal("starWakeupDetected");
    starStateSignal = registerSignal("starState");
    branchForwardedSignal = registerSignal("branchForwarded");
    branchShortenedSignal = registerSignal("branchShortened");
    branchStateChangedSignal = registerSignal("branchStateChanged");

    WATCH(asleep);
    WATCH(selectedAt);
    WATCH_EXPR("numIngressSignals", ingress.size());
}

void FlexRayActiveStar::handleMessage(cMessage *message)
{
    if (message == reactionTimer)
        enableForwarding();
    else if (message == forwardTimer)
        updateStar();
    else if (!message->isSelfMessage())
        acceptSignal(check_and_cast<FlexRayWireSignal *>(message));
    else {
        for (size_t branch = 0; branch < wakeupBranches.size(); branch++)
            if (message == wakeupBranches[branch].timer)
                startWakeupReaction(branch);
    }
}

void FlexRayActiveStar::processCommand(const cXMLElement& node)
{
    Enter_Method("processCommand");
    if (strcmp(node.getTagName(), "set-branch-state") != 0)
        throw cRuntimeError("Unsupported FlexRay star command '<%s>' in %s", node.getTagName(), node.getSourceLocation());
    if (node.getFirstChild() != nullptr)
        throw cRuntimeError("Unexpected child element in FlexRay star command <%s> in %s", node.getTagName(), node.getSourceLocation());
    for (const auto& [attr, val] : node.getAttributes()) {
        if (attr != "module" && attr != "branch" && attr != "enabled")
            throw cRuntimeError("Unknown attribute '%s' in FlexRay star command <%s> in %s",
                    attr.c_str(), node.getTagName(), node.getSourceLocation());
    }
    const char *moduleAttr = node.getAttribute("module");
    const char *branchAttr = node.getAttribute("branch");
    const char *enabledAttr = node.getAttribute("enabled");
    if (moduleAttr == nullptr || branchAttr == nullptr || enabledAttr == nullptr)
        throw cRuntimeError("Missing mandatory attribute in FlexRay star command <%s> in %s",
                node.getTagName(), node.getSourceLocation());
    int branch = -1;
    auto branchEnd = branchAttr + strlen(branchAttr);
    auto parsed = std::from_chars(branchAttr, branchEnd, branch, 10);
    if (parsed.ec != std::errc() || parsed.ptr != branchEnd || branch < 0 || branch >= static_cast<int>(enabled.size()))
        throw cRuntimeError("Invalid FlexRay star command: invalid branch index '%s' in %s",
                branchAttr, node.getSourceLocation());
    bool newState = false;
    if (strcmp(enabledAttr, "true") == 0)
        newState = true;
    else if (strcmp(enabledAttr, "false") == 0)
        newState = false;
    else
        throw cRuntimeError("Invalid FlexRay star command: invalid enabled boolean '%s' in %s",
                enabledAttr, node.getSourceLocation());
    if (enabled[branch] == newState)
        return;
    if (asleep)
        throw cRuntimeError("Cannot change branch %d state while star is asleep in %s", branch, node.getSourceLocation());
    if (!ingress.empty())
        throw cRuntimeError("Cannot change branch %d state while star is busy in %s", branch, node.getSourceLocation());
    enabled[branch] = newState;
    emit(branchStateChangedSignal, static_cast<long>(2 * branch + (newState ? 1 : 0)));
}

void FlexRayActiveStar::acceptSignal(FlexRayWireSignal *signal)
{
    std::unique_ptr<FlexRayWireSignal> owner(signal);
    int branch = signal->getArrivalGate()->getIndex();
    if (!enabled[branch])
        return;
    long id = signal->getTransmissionId();
    if (signal->isUpdate()) {
        auto it = ingress.find(id);
        if (it == ingress.end())
            return;
        auto& input = it->second;
        if (input.forwarded)
            propagateUpdate(input, *signal);
        input.end = simTime() + signal->getRemainingDuration();
    }
    else {
        Ingress input{std::move(owner), branch, simTime() + signal->getDuration()};
        if (!asleep)
            selectIngress(input);
        ingress.emplace(id, std::move(input));
    }
    rescheduleAt(simTime(), forwardTimer);
}

void FlexRayActiveStar::selectIngress(Ingress& input)
{
    // EPL10 §§9.3.2 and 9.3.5: latch a selection while any admitted
    // contender still drives. An ingress exactly at the setup limit qualifies.
    auto now = simTime();
    bool occupied = std::any_of(ingress.begin(), ingress.end(), [now](const auto& entry) {
        return entry.second.selected && entry.second.end > now;
    });
    if (!occupied)
        selectedAt = simTime();
    if (!occupied || simTime() <= selectedAt + setupWindow) {
        input.selected = true;
        input.forwardAt = simTime() + forwardingDelay;
    }
    else
        EV_DETAIL << "Ignoring transmission ID " << input.signal->getTransmissionId()
                  << " on branch " << input.branch << ": outside the ingress setup window" << endl;
}

void FlexRayActiveStar::forwardSignal(Ingress& input)
{
    auto duration = input.end + forwardingDelay - simTime();
    if (duration <= SIMTIME_ZERO)
        return;
    input.outgoingIds.assign(enabled.size(), -1);
    for (int branch = 0; branch < static_cast<int>(enabled.size()); branch++) {
        auto out = gate("branch$o", branch);
        if (branch == input.branch || !enabled[branch] || !out->isConnected())
            continue;
        auto outgoing = input.signal->dup();
        if (outgoing->isFrame())
            outgoing->encodingOffset += simTime() - forwardingDelay - input.signal->getArrivalTime();
        long id = outgoing->getId();
        input.outgoingIds[branch] = id;
        outgoing->setDuration(duration);
        EV_DETAIL << "Forwarding transmission ID " << input.signal->getTransmissionId() << " from branch "
                  << input.branch << " to branch " << branch << " as transmission ID " << id << endl;
        emit(branchForwardedSignal, outgoing);
        send(outgoing, SendOptions().transmissionId(id).duration(duration), out);
    }
    input.forwarded = true;
}

void FlexRayActiveStar::propagateUpdate(Ingress& input, const FlexRayWireSignal& update)
{
    if (simTime() > input.end)
        return;
    for (int branch = 0; branch < static_cast<int>(input.outgoingIds.size()); branch++) {
        auto id = input.outgoingIds[branch];
        if (id == -1)
            continue;
        auto outgoing = update.dup();
        emit(branchShortenedSignal, static_cast<long>(branch));
        send(outgoing, SendOptions().after(forwardingDelay).updateTx(id, update.getRemainingDuration()), "branch$o", branch);
    }
}

void FlexRayActiveStar::updateStar()
{
    auto now = simTime();
    auto next = SimTime::getMaxTime();
    using WakeupActivity = FlexRayWakeupDetector::Activity;
    std::vector<WakeupActivity> activity(asleep ? wakeupBranches.size() : 0, WakeupActivity::IDLE);
    for (auto it = ingress.begin(); it != ingress.end(); ) {
        auto& input = it->second;
        if (input.selected && !input.forwarded && input.forwardAt <= now)
            forwardSignal(input);
        if (input.selected && !input.forwarded && input.forwardAt > now)
            next = std::min(next, input.forwardAt);
        if (asleep && input.end > now) {
            auto& branchActivity = activity[input.branch];
            if (input.signal->isFrame())
                branchActivity = WakeupActivity::FRAME;
            else if (branchActivity == WakeupActivity::IDLE)
                branchActivity = WakeupActivity::LOW;
        }
        auto finish = input.end + (input.selected ? forwardingDelay : SIMTIME_ZERO);
        if (finish <= now)
            it = ingress.erase(it);
        else {
            next = std::min(next, finish);
            ++it;
        }
    }
    if (asleep) {
        for (size_t index = 0; index < wakeupBranches.size(); index++) {
            auto& branch = wakeupBranches[index];
            auto qualification = branch.detector.transition(activity[index], now);
            if (!qualification)
                continue;
            if (branch.timer->isScheduled() && branch.timer->getArrivalTime() == now)
                startWakeupReaction(index);
            cancelEvent(branch.timer);
            if (*qualification != SimTime::getMaxTime())
                scheduleAt(*qualification, branch.timer);
        }
    }
    if (next != SimTime::getMaxTime())
        scheduleAt(next, forwardTimer);
}

void FlexRayActiveStar::startWakeupReaction(int branch)
{
    if (!reactionTimer->isScheduled()) {
        EV_INFO << "Detected wakeup on branch " << branch << ", enabling forwarding after " << reactionTime << endl;
        emit(wakeupDetectedSignal, static_cast<long>(branch));
        scheduleAfter(reactionTime, reactionTimer);
    }
}

void FlexRayActiveStar::enableForwarding()
{
    asleep = false;
    EV_INFO << "Enabled forwarding after wakeup" << endl;
    emit(starStateSignal, 1L);
    for (auto& branch : wakeupBranches)
        cancelEvent(branch.timer);
    for (auto& [id, input] : ingress)
        if (input.end > simTime())
            selectIngress(input);
    rescheduleAt(simTime(), forwardTimer);
}

} // namespace inet::flexray
