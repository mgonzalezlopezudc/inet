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
    };

    mutable std::map<int, Contact> contacts;
    cGroupFigure *scene = nullptr;
    cGroupFigure *water = nullptr;
    cTextFigure *clockText = nullptr;
    mutable double azimuth = -1;
    mutable double cosine = 0;
    mutable double sine = 0;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void removeContact(int id) override;
    virtual void refreshDisplay() const override;

    cFigure::Point project(const Coord& position) const;
    void drawWater() const;
    void drawMarker(Contact& contact, Role role, cModule *module) const;
};

} // namespace visualizer
} // namespace inet

#endif
