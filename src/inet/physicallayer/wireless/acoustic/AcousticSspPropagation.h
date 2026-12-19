// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICSSPPROPAGATION_H
#define __INET_ACOUSTICSSPPROPAGATION_H

#include "inet/physicallayer/wireless/common/base/packetlevel/PropagationBase.h"

namespace inet {
namespace physicallayer {

/**
 * Depth-dependent underwater acoustic propagation model supporting constant,
 * linear thermocline, and canonical Munk sound-speed profiles (SSP).
 */
class INET_API AcousticSspPropagation : public PropagationBase
{
  public:
    enum class Profile {
        CONSTANT,
        LINEAR,
        MUNK
    };

  protected:
    Profile profile = Profile::CONSTANT;
    double surfaceZ = 0.0;
    double soundSpeedGradient = -0.05;
    double minSoundSpeed = 1400.0;
    bool refract = false;
    double bottomDepth = 0;
    enum class Reflection { NONE, SURFACE, BOTTOM };
    Reflection reflection = Reflection::NONE;
    double reflectionPower = 1;
    double computeRefractedTime(const Coord& start, const Coord& end, double distance) const;
    double munkAxisDepth = 1300.0;
    double munkAxisSpeed = 1492.0;
    double munkScaleDepth = 1300.0;
    double munkEpsilon = 0.00737;

  protected:
    virtual void initialize(int stage) override;

  public:
    AcousticSspPropagation() = default;

    double computeSoundSpeedAtDepth(double depthMeters) const;
    bool hasReflection() const { return reflection != Reflection::NONE; }
    double getReflectionPower() const { return reflectionPower; }
    Coord computeImagePosition(const Coord& position) const;
    double computeTravelTimeSeconds(const Coord& startPosition, const Coord& endPosition) const;

    virtual std::ostream& printToStream(std::ostream& stream, int level, int evFlags = 0) const override;
    virtual const IArrival *computeArrival(const ITransmission *transmission, IMobility *mobility) const override;
};

} // namespace physicallayer
} // namespace inet

#endif
