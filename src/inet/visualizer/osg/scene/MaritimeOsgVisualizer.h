// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARITIMEOSGVISUALIZER_H
#define __INET_MARITIMEOSGVISUALIZER_H

#include <deque>
#include <string>
#include <vector>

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
        simtime_t end;
        double speed;
        ::osg::Vec3 center;
        ::osg::MatrixTransform *shell = nullptr;
        ::osg::MatrixTransform *trailShell = nullptr;
        ::osg::Uniform *leadRadius = nullptr;
        ::osg::Uniform *trailRadius = nullptr;
    };

    struct ReceptionHalo {
        simtime_t start;
        simtime_t end;
        bool active = true;
        bool errored = false;
        ::osg::Vec3 center;
        ::osg::MatrixTransform *ring = nullptr;
        ::osg::Uniform *tint = nullptr;
        ::osg::Uniform *alpha = nullptr;
    };

    struct OpticalBeam {
        simtime_t start;
        simtime_t end;
        ::osg::Vec3 center;
        ::osg::Quat orientation;
        ::osg::MatrixTransform *cone = nullptr;
        ::osg::Uniform *alpha = nullptr;
    };

    struct DtnCustodyBeacon {
        simtime_t updated;
        bool holding = false;
        ::osg::Vec3 center;
        ::osg::MatrixTransform *ring = nullptr;
        ::osg::Uniform *tint = nullptr;
        ::osg::Uniform *alpha = nullptr;
    };

    struct DtnTransfer {
        simtime_t start;
        int fromHostId = -1;
        int toHostId = -1;
        ::osg::Vec3 fromFallback;
        ::osg::Vec3 toFallback;
        ::osg::Group *arc = nullptr;
        ::osg::Uniform *alpha = nullptr;
    };

    struct RangingFix {
        simtime_t updated;
        int hostId = -1;
        ::osg::Vec3 estPos;
        ::osg::Vec3 truePos;
        ::osg::MatrixTransform *marker = nullptr;
        ::osg::Geometry *errorLine = nullptr;
        ::osg::Uniform *alpha = nullptr;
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
    mutable std::map<int, ReceptionHalo> receptions;
    mutable std::vector<OpticalBeam> opticalBeams;
    mutable std::map<int, DtnCustodyBeacon> dtnCustodians;
    mutable std::vector<DtnTransfer> dtnTransfers;
    mutable std::map<int, RangingFix> rangingFixes;
    mutable int lastDtnSenderHostId = -1;
    mutable ::osg::Vec3 lastDtnSenderPos;
    mutable simtime_t lastDtnSubmitTime;
    mutable std::deque<std::string> tickerLines;
    mutable std::vector<osgText::Text *> tickerTexts;
    mutable bool tickerChanged = false;
    int followId = -1;
    int mediumId = -1;
    int opticalMediumId = -1;
    double opticalBeamHalfAngleRad = 0;
    double opticalBeamLength = 25;
    simtime_t opticalBeamPersistence;
    bool displayDtnTransfers = false;
    simtime_t dtnTransferPersistence;
    bool displayRanging = false;
    simtime_t rangingPersistence;
    simsignal_t dtnHandoffSig = -1;
    simsignal_t dtnAdmittedSig = -1;
    simsignal_t bundleSubmittedSig = -1;
    simsignal_t bundleReceivedSig = -1;
    simsignal_t positionEstimateChangedSig = -1;
    double modelScale = 1;
    bool displayReceptions = true;
    bool displayTicker = true;
    simtime_t receptionPersistence;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;
    virtual void refreshDisplay() const override;
    virtual void removeContact(int id) override;

    ::osg::Vec3 position(const Coord& sample) const;
    ::osg::Vec3 contactPosition(int hostId, const ::osg::Vec3& fallback) const;
    ::osg::Vec3 hostLocalPosition(const cModule *host) const;
    virtual void buildModel(::osg::Group *model, Role role) const;
    virtual void updateLabel(osgText::Text *label, cModule *module, Role role, const ::osg::Vec3& p) const;
    void createContact(Contact& contact, cModule *module, Role role) const;
    void pushTicker(const std::string& line) const;
    void updateWaves() const;
    void updateReceptions() const;
    void updateOpticalBeams() const;
    void updateDtnOverlays() const;
    void updateRangingOverlays() const;
    void updateView() const;
};

} // namespace visualizer
} // namespace inet

#endif
