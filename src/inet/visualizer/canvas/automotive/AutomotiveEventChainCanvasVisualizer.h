//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_AUTOMOTIVEEVENTCHAINCANVASVISUALIZER_H
#define __INET_AUTOMOTIVEEVENTCHAINCANVASVISUALIZER_H

#include <vector>

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
class IMobility;
namespace visualizer {

class INET_API AutomotiveEventChainCanvasVisualizer : public VisualizerBase, public cListener
{
  protected:
    enum Row { FRONT, REAR, COMMAND, ECU, GATEWAY, ACTUATOR, MONITOR, SPEED, NUM_ROWS };
    cGroupFigure *layer = nullptr;
    cTextFigure *rows[NUM_ROWS] = {};
    cOvalFigure *markers[NUM_ROWS] = {};
    msgid_t lastSubmission = -1;
    simtime_t submissionTime;
    msgid_t lastAcceptance = -1;
    msgid_t commandTrigger = -1;
    int64_t generationMs = -1;
    intval_t serial = -1;
    intval_t jobId = -1;
    opp_component_ptr<cModule> sources[NUM_ROWS];
    opp_component_ptr<IMobility> mobility;
    std::vector<std::pair<Row, simsignal_t>> subscriptions;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    void subscribeTo(Row row, const char *name);
    bool matchesCommand(cObject *details) const;
    void clearRow(Row row);
    void setRow(Row row, const std::string& value, simtime_t time = simTime());
};

} // namespace visualizer
} // namespace inet

#endif
