// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_OPTICALPATHLOSS_H
#define __INET_OPTICALPATHLOSS_H

#include <optional>

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_underwater
 *
 * Power gain for a uniform optical beam and a small planar receiver aperture.
 * The local +X axes are the outward beam axis and the receiver's outward normal.
 */
class INET_API OpticalPathLoss : public PathLossBase
{
  public:
    enum class LinkStatus {
        IN_DOMAIN,
        INVALID_GEOMETRY,
        NEAR_FIELD,
        OUTSIDE_BEAM,
        OUTSIDE_FIELD_OF_VIEW
    };

    /** Applies beam, field of view, aperture and extinction limits to an optical path. */
    class INET_API Geometry
    {
      public:
        /**
         * Pairs optical gain with the geometry status explaining whether the path contributes
         * power.
         */
        struct Result {
            double gain;
            LinkStatus status;
        };

        Geometry(double beamHalfAngle, double fieldOfViewHalfAngle, double apertureArea,
                 double extinctionCoefficient, double minimumDistance,
                 double beamSteeringLimit = 0, double apertureSteeringLimit = 0);

        double getBeamSolidAngle() const;
        Result computeGain(const Coord& transmitterPosition, const Coord& receiverPosition,
                           const Coord& beamAxis, const Coord& receiverNormal) const;

      private:
        double beamChordSquared;
        double fieldOfViewChordSquared;
        double apertureRadius;
        double extinctionCoefficient;
        double minimumDistance;
        double beamSteeringLimit;
        double apertureSteeringLimit;
    };

    virtual Ptr<const IReceptionPathLoss> computeReceptionPathLoss(const IRadio *receiverRadio,
            const ITransmission *transmission, const IArrival *arrival) const override;
    virtual double computeDistancePathLoss(mps propagationSpeed, Hz frequency, m distance) const override { return NaN; }
    virtual m computeRange(mps propagationSpeed, Hz frequency, double loss) const override { return m(NaN); }

    Geometry::Result computeLinkGain(const ITransmission *transmission, const IArrival *arrival) const;
    const Geometry& getGeometry() const { return geometry.value(); }
    m getWavelength() const { return wavelength; }

  protected:
    virtual void initialize(int stage) override;

  private:
    class ReceptionPathLoss;
    std::optional<Geometry> geometry;
    m wavelength = m(NaN);
};

} // namespace inet::physicallayer

#endif
