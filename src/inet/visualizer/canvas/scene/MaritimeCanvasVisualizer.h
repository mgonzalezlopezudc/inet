// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARITIMECANVASVISUALIZER_H
#define __INET_MARITIMECANVASVISUALIZER_H

#include "inet/visualizer/base/MaritimeVisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API MaritimeCanvasVisualizer : public MaritimeVisualizerBase
{
  protected:
    struct Contact {
        cGroupFigure *marker = nullptr;
        cGroupFigure *symbol = nullptr;
        cGroupFigure *beam = nullptr;
        cTextFigure *label = nullptr;
        cPolylineFigure *trail = nullptr;
        cLineFigure *plumb = nullptr;
        cOvalFigure *pulse = nullptr;
        simtime_t sentAt = -1;
    };

    struct Submission {
        msgid_t id;
        int senderId;
        simtime_t time;
        std::string name;
        int64_t bits;
    };

    struct Exchange {
        int senderId;
        int receiverId;
        simtime_t time;
        cPolylineFigure *arc;
        cPolylineFigure *arrow;
    };

    mutable std::map<int, Contact> contacts;
    cGroupFigure *scene = nullptr;
    cGroupFigure *water = nullptr;
    cTextFigure *clockText = nullptr;
    bool surfaceView = false;
    mutable double azimuth = -1;
    mutable double cosine = 0;
    mutable double sine = 0;

    simsignal_t startSignal = SIMSIGNAL_NULL;
    simsignal_t endSignal = SIMSIGNAL_NULL;
    ModuleFilter moduleFilter;
    simtime_t fadeOutTime;
    size_t maxSubmissions = 0;
    size_t maxExchanges = 0;
    std::deque<Submission> submissions;
    mutable std::deque<Exchange> exchanges;
    int64_t numSent = 0;
    int64_t numReceived = 0;
    cTextFigure *counts = nullptr;
    cTextFigure *latest = nullptr;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    virtual void removeContact(int id) override;
    virtual void refreshDisplay() const override;

    cFigure::Point project(const Coord& position) const;
    void drawWater() const;
    void drawMarker(Contact& contact, Role role, cModule *module) const;
    void recordReception(const Submission& submission, int receiverId);
    void refreshExchanges() const;
};

} // namespace visualizer
} // namespace inet

#endif
