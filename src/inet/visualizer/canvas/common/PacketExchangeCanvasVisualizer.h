//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_PACKETEXCHANGECANVASVISUALIZER_H
#define __INET_PACKETEXCHANGECANVASVISUALIZER_H

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/visualizer/base/PacketExchangeVisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API PacketExchangeCanvasVisualizer : public PacketExchangeVisualizerBase
{
  protected:
    struct Delivery {
        int originId;
        int receiverId;
        simtime_t time;
        cPolylineFigure *arrow;
        cPanelFigure *label;
    };

    CanvasProjection *canvasProjection = nullptr;
    cGroupFigure *layer = nullptr;
    cOvalFigure *pulse = nullptr;
    cTextFigure *counts = nullptr;
    cTextFigure *latest = nullptr;
    std::deque<Delivery> deliveries;
    cFigure::Color color;
    std::string serviceName;
    double bend = 0;
    double lineWidth = 0;
    bool displayDelays = false;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void refreshDisplay() const override;
    virtual void recordDelivery(const Submission& submission, cModule *origin, cModule *receiver) override;
    void createPanel();
    cFigure::Point getCanvasPosition(const cModule *node) const;
    void refreshDelivery(const Delivery& delivery) const;
};

} // namespace visualizer
} // namespace inet

#endif
