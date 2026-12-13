//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYEVENTRECORDER_H
#define __INET_FLEXRAYEVENTRECORDER_H

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "inet/applications/flexray/FlexRayApplicationEvent.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/lifecycle/NodeStatus.h"
#include "inet/linklayer/flexray/FlexRayBufferEvent.h"
#include "inet/physicallayer/wired/flexray/FlexRayPhy.h"

namespace inet::flexray {

/**
 * Records FlexRay application, buffer, wire, and rejection events to TSV traces and a JSON manifest.
 *
 * Subscribes to configured source modules across the network during initialization
 * and writes non-overwriting measurement files under `outputDir` with prefix `outputPrefix`.
 */
class INET_API FlexRayEventRecorder : public SimpleModule, public cListener
{
  protected:
    /**
     * Timestamped non-operational state observed on a node owning a monitored PHY.
     */
    struct WireInterruption {
        /// Simulation time when the non-UP state was observed.
        simtime_t time;
        /// State name recorded in the manifest (e.g., `"down"`, `"initialNotOperating"`).
        std::string state;
    };

    /// Whether event recording is enabled for this run.
    bool enabled = false;
    /// Destination directory for generated TSV traces and JSON manifest.
    std::filesystem::path outputDirectory;
    /// Filename prefix prepended to all output trace and manifest files.
    std::string outputPrefix;

    /// Output stream for `<outputPrefix>-application-events.tsv`.
    std::ofstream applicationStream;
    /// Output stream for `<outputPrefix>-buffer-events.tsv`.
    std::ofstream bufferStream;
    /// Output stream for `<outputPrefix>-wire-events.tsv`.
    std::ofstream wireStream;
    /// Full module paths of subscribed application event sources.
    std::vector<std::string> applicationSourcePaths;
    /// Full module paths of subscribed transmit-buffer event sources.
    std::vector<std::string> bufferSourcePaths;
    /// Full module paths of subscribed FlexRayPhy wire event sources.
    std::vector<std::string> wireSourcePaths;
    /// Full module paths of subscribed frame-rejection signal sources.
    std::vector<std::string> rejectionSourcePaths;
    /// Pairs of monitored PHY module paths and their containing node's `NodeStatus` component.
    std::vector<std::pair<std::string, opp_component_ptr<NodeStatus>>> wireStatusRefs;
    /// Maps each `NodeStatus` component to the monitored PHY paths inside its node.
    std::map<cComponent *, std::vector<std::string>> statusToPhyPaths;
    /// Operational interruption records indexed by PHY module path.
    std::map<std::string, std::vector<WireInterruption>> wireOperationalInterruptions;
    /// Frame rejection counts indexed by source module path and rejection reason.
    std::map<std::string, std::map<std::string, long>> frameRejections;
    /// Active signal subscriptions tracked for safe cleanup in the destructor.
    std::vector<std::pair<opp_component_ptr<cModule>, simsignal_t>> subscriptions;

    /// Signal identifier for `applicationEvent`.
    simsignal_t applicationEventSignal = -1;
    /// Signal identifier for `bufferEvent`.
    simsignal_t bufferEventSignal = -1;
    /// Signal identifier for `wireReceptionStarted`.
    simsignal_t wireReceptionStartedSignal = -1;
    /// Signal identifier for `wireReceptionUpdated`.
    simsignal_t wireReceptionUpdatedSignal = -1;
    /// Signal identifier for `NodeStatus::nodeStatusChangedSignal`.
    simsignal_t nodeStatusChangedSignal = -1;
    /// Signal identifier for `frameRejected`.
    simsignal_t frameRejectedSignal = -1;

    /**
     * Returns the number of initialization stages required by this module.
     * @return Total INET initialization stage count (`NUM_INIT_STAGES`).
     */
    int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Configures output streams, subscribes to sources, and records initial node status.
     * @param stage Current initialization stage.
     */
    void initialize(int stage) override;

    /// Records final node interruptions, closes TSV streams, and writes the JSON manifest.
    void finish() override;

    /**
     * Receives object-valued signals for application, buffer, wire, and node-status events.
     * @param source Component that emitted the signal.
     * @param signal Emitted signal identifier.
     * @param object Event or status object attached to the signal.
     * @param details Optional signal details object.
     */
    void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;

    /**
     * Receives string-valued `frameRejected` signals and tallies rejection reasons.
     * @param source Component that emitted the signal.
     * @param signal Emitted signal identifier.
     * @param value Rejection reason string.
     * @param details Optional signal details object.
     */
    void receiveSignal(cComponent *source, simsignal_t signal, const char *value, cObject *details) override;

    /**
     * Subscribes to @p signal on every module listed in parameter @p paramName.
     * @param paramName Name of the space-separated module path parameter.
     * @param signal Signal identifier to subscribe to.
     * @param outPaths Output vector receiving the full paths of subscribed modules.
     */
    void subscribeSources(const char *paramName, simsignal_t signal, std::vector<std::string>& outPaths);

    /// Subscribes to wire reception signals on configured `FlexRayPhy` modules and their node status modules.
    void subscribeWireSources();

    /**
     * Throws a runtime error if @p path already exists to avoid overwriting prior traces.
     * @param path Target output file path to verify.
     */
    void checkNoOverwrite(const std::filesystem::path& path) const;

    /**
     * Appends one record to the application events TSV trace.
     * @param source Emitting application component.
     * @param event Application event payload to serialize.
     */
    void writeApplicationEvent(cComponent *source, const FlexRayApplicationEvent& event);

    /**
     * Appends one record to the buffer events TSV trace.
     * @param source Emitting controller component.
     * @param event Buffer event payload to serialize.
     */
    void writeBufferEvent(cComponent *source, const FlexRayBufferEvent& event);

    /**
     * Appends one record to the wire events TSV trace.
     * @param source Emitting PHY component.
     * @param eventName Event label (`"receptionStarted"` or `"receptionUpdated"`).
     * @param wireSignal Wire signal associated with the reception event.
     * @param duration Total or remaining wire signal duration.
     */
    void writeWireEvent(cComponent *source, const char *eventName, const FlexRayWireSignal& wireSignal, simtime_t duration);

    /// Writes run metadata, source lists, interruptions, and rejection totals to `<outputPrefix>-manifest.json`.
    void writeManifest() const;

  public:
    /// Unsubscribes from all tracked modules and closes any open output streams.
    ~FlexRayEventRecorder() override;
};

} // namespace inet::flexray

#endif
