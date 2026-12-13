// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARITIMEOSGVISUALIZER_H
#define __INET_MARITIMEOSGVISUALIZER_H

#include <osg/Geometry>
#include <osg/Depth>
#include <osg/MatrixTransform>
#include <osg/Uniform>
#include <osgText/Text>

#include "inet/visualizer/base/MaritimeVisualizerBase.h"

namespace inet {
namespace visualizer {

class INET_API MaritimeOsgVisualizer : public MaritimeVisualizerBase
{
  protected:
    struct Contact {
        ::osg::Group *group = nullptr;
        ::osg::MatrixTransform *pose = nullptr;
        ::osg::Geometry *trail = nullptr;
        osgText::Text *label = nullptr;
    };

    struct Wave {
        simtime_t start;
        double speed;
        ::osg::Vec3 center;
        ::osg::MatrixTransform *shell = nullptr;
    };

    ::osg::ref_ptr<::osg::MatrixTransform> world;
    ::osg::Uniform *timeUniform = nullptr;
    ::osg::Uniform *wakeUniform = nullptr;
    ::osg::Depth *surfaceDepth = nullptr;
    ::osg::Vec3d overviewEye;
    ::osg::Vec3d followEye;
    double approachTime = 0;
    mutable std::map<int, Contact> contacts;
    mutable std::vector<Wave> waves;
    int followId = -1;
    int mediumId = -1;
    double modelScale = 1;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    virtual void refreshDisplay() const override;
    virtual void removeContact(int id) override;

    ::osg::Vec3 position(const Coord& sample) const;
    virtual void buildModel(::osg::Group *model, Role role) const;
    virtual void updateLabel(osgText::Text *label, cModule *module, Role role, const ::osg::Vec3& p) const;
    void createContact(Contact& contact, cModule *module, Role role) const;
    void updateWaves() const;
    void updateView() const;
};

} // namespace visualizer
} // namespace inet

#endif
