// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AUTOMOTIVEBUSCANVASVISUALIZER_H
#define __INET_AUTOMOTIVEBUSCANVASVISUALIZER_H

#include <vector>

#include "inet/visualizer/base/VisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API AutomotiveBusCanvasVisualizer : public VisualizerBase, public cListener
{
  protected:
    cGroupFigure *layer = nullptr;
    cTextFigure *eventText[3] = {};
    cOvalFigure *markers[3] = {};
    int activeRow = -1;
    cOvalFigure *transmitter = nullptr;
    opp_component_ptr<cModule> activeNode;
    std::string cycle;
    std::string dynamicSlot[2];
    int64_t attempts = 0;
    int64_t losses = 0;
    int64_t wins = 0;
    cPatternMatcher moduleFilter;
    std::vector<simsignal_t> signals;
    std::string busType;

    virtual void initialize(int stage) override;
    virtual void refreshDisplay() const override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, bool value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    void showEvent(cComponent *source, simsignal_t signal, const std::string& value);
};

} // namespace visualizer
} // namespace inet
#endif
