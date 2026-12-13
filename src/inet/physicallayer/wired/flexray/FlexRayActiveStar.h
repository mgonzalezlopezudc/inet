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

/**
 * FlexRay active star coupler modeling multi-branch forwarding and wakeup reaction.
 *
 * Admits incoming wire signals within a setup window, forwards selected signals
 * after @ref forwardingDelay to all other enabled branches, propagates dynamic
 * transmission shortening updates, and wakes up from sleep when a branch
 * detects a valid wakeup pattern.
 */
class INET_API FlexRayActiveStar : public SimpleModule, public IScriptable
{
  protected:
    /**
     * State of an active incoming wire transmission tracked by the star.
     */
    struct Ingress {
        /// Owned copy of the arriving wire signal.
        std::unique_ptr<FlexRayWireSignal> signal;
        /// Zero-based branch gate index on which the signal arrived.
        int branch;
        /// Expected end simulation time of the incoming wire signal.
        simtime_t end;
        /// Simulation time at which the selected signal should be forwarded.
        simtime_t forwardAt;
        /// True if this ingress was admitted within the contention setup window.
        bool selected = false;
        /// True once copies of @ref signal have been forwarded to other branches.
        bool forwarded = false;
        /// Outgoing transmission IDs assigned per destination branch (`-1` if not forwarded).
        std::vector<long> outgoingIds;
    };

    /**
     * Per-branch wakeup pattern detection state used while the star is asleep.
     */
    struct BranchWakeup {
        /// Wakeup pattern detector observing activity on this branch.
        FlexRayWakeupDetector detector;
        /// Self-message scheduled at the detector's qualification deadline.
        cMessage *timer = nullptr;
    };

    /// Active ingress transmissions keyed by incoming transmission ID.
    std::map<long, Ingress> ingress;
    /// Per-branch enable flags controlled by parameters and `<set-branch-state>` commands.
    std::vector<bool> enabled;
    /// Per-branch wakeup detectors active when @ref asleep is true.
    std::vector<BranchWakeup> wakeupBranches;
    /// Internal forwarding delay from ingress arrival to branch output.
    simtime_t forwardingDelay;
    /// Setup window duration admitting concurrent ingress contenders.
    simtime_t setupWindow;
    /// Delay after wakeup detection before forwarding becomes enabled.
    simtime_t reactionTime;
    /// Arrival time of the first selected ingress in the current busy interval.
    simtime_t selectedAt;
    /// True while the star coupler is in low-power sleep mode.
    bool asleep = false;
    /// Self-message driving signal forwarding and ingress cleanup.
    cMessage *forwardTimer = nullptr;
    /// Self-message completing the wakeup reaction delay.
    cMessage *reactionTimer = nullptr;
    /// Signal emitted with the branch index when wakeup is detected on a branch.
    simsignal_t wakeupDetectedSignal;
    /// Signal emitted when the star transitions between sleep and active states.
    simsignal_t starStateSignal;
    /// Signal emitted with each forwarded `FlexRayWireSignal`.
    simsignal_t branchForwardedSignal;
    /// Signal emitted with the branch index when a transmission update shortens an outgoing signal.
    simsignal_t branchShortenedSignal;
    /// Signal emitted when a scripted command changes a branch's enabled state.
    simsignal_t branchStateChangedSignal;

    /**
     * Initializes timing parameters, branch gate modes, wakeup detectors, and signals.
     * @param stage Current module initialization stage.
     */
    void initialize(int stage) override;

    /**
     * Handles forwarding/reaction/wakeup self-timers and arriving wire signals.
     * @param message Incoming wire signal or self-timer event.
     */
    void handleMessage(cMessage *message) override;

    /**
     * Executes scripted `<set-branch-state>` scenario commands on the star coupler.
     * @param node XML command element from `ScenarioManager`.
     */
    void processCommand(const cXMLElement& node) override;

    /**
     * Processes a newly arriving or updated wire signal on a branch gate.
     * @param signal Arriving @ref FlexRayWireSignal owned and consumed by the star.
     */
    void acceptSignal(FlexRayWireSignal *signal);

    /**
     * Admits @p input for forwarding if the star is idle or within @ref setupWindow.
     * @param input Ingress record to evaluate for selection.
     */
    void selectIngress(Ingress& input);

    /**
     * Forwards a transmission shortening update from @p input to all forwarded branches.
     * @param input Ingress record associated with the updated transmission.
     * @param update Arriving update packet containing the new remaining duration.
     */
    void propagateUpdate(Ingress& input, const FlexRayWireSignal& update);

    /**
     * Transmits copies of @p input to all connected and enabled branches other than its source.
     * @param input Selected ingress record ready for forwarding.
     */
    void forwardSignal(Ingress& input);

    /// Advances forwarding, updates sleep wakeup detectors, and prunes finished ingress entries.
    void updateStar();

    /**
     * Starts the wakeup reaction timer upon wakeup qualification on @p branch.
     * @param branch Zero-based branch index that detected the wakeup pattern.
     */
    void startWakeupReaction(int branch);

    /// Exits sleep mode, resets wakeup detectors, and enables signal forwarding.
    void enableForwarding();

  public:
    /// Cancels and deletes all forwarding, reaction, and per-branch wakeup timers.
    ~FlexRayActiveStar();
};

} // namespace inet::flexray

#endif
