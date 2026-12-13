// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESTRANSMISSIONCOORDINATOR_H
#define __INET_VDESTRANSMISSIONCOORDINATOR_H

#include <deque>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/ais/IAisTransmissionCoordinator.h"
#include "inet/physicallayer/wireless/vdes/IVdesOwnTransmissionState.h"

namespace inet::ais {
class AisMac;
}

namespace inet::vdes::ter {
class VdeTerMac;
}

namespace inet::vdes::sat {
class VdeSatMac;
}

namespace inet::vdes::asm_ {
class AsmMac;
}

namespace inet::vdes {

/**
 * @ingroup maritime_vdes
 *
 * Arbitrates transmissions by AIS, ASM and VDE services on shared equipment. It also exposes
 * overlapping local transmissions to the reception model.
 */
class INET_API VdesTransmissionCoordinator : public SimpleModule, public ais::IAisTransmissionCoordinator,
    public physicallayer::IVdesOwnTransmissionState
{
  public:
    /** Records transmitter occupancy. Intervals that only touch at an endpoint do not overlap. */
    struct TransmissionInterval
    {
        Service service;
        simtime_t start;
        simtime_t end;

        bool overlaps(simtime_t otherStart, simtime_t otherEnd) const
        {
            return start < otherEnd && otherStart < end;
        }
    };

    /** Pairs a requested transmission with the active interval that prevented admission. */
    struct Conflict : cObject
    {
        TransmissionInterval requested;
        TransmissionInterval active;

        Conflict(TransmissionInterval requested, TransmissionInterval active) :
            requested(requested), active(active) {}
    };

  private:
    const ais::AisMac *aisMac = nullptr;
    const asm_::AsmMac *asmMac = nullptr;
    const ter::VdeTerMac *terMac = nullptr;
    const sat::VdeSatMac *satMac = nullptr;
    std::deque<TransmissionInterval> history;
    simtime_t historyRetention;
    bool idealCrossServiceIsolation = false;
    simsignal_t latePriorityConflict = SIMSIGNAL_NULL;

  protected:
    virtual void initialize(int stage) override;

  public:
    /**
     * Test the interval against current equipment constraints without reserving it. Use admit()
     * at transmission time.
     */
    bool canAccess(Service service, simtime_t start, simtime_t end) const;
    bool canUseSharedSatelliteUplink(simtime_t start, simtime_t end) const;
    bool hasNearbyAisBase(uint32_t mmsi) const;
    /**
     * Return zero when the interval is excluded, otherwise rank it using observed occupancy of
     * the other channels.
     */
    int getAsmCandidateTier(simtime_t start, simtime_t end, bool otherAsmFree) const;
    /** Return zero for an excluded interval. Positive tiers reflect reuse of AIS and ASM slots. */
    int getTerCandidateTier(simtime_t start, simtime_t end) const;
    /**
     * Claim a positive RF interval starting at the current simulation time. A successful claim
     * enters the transmission history immediately.
     */
    bool admit(Service service, simtime_t start, simtime_t end);
    virtual bool admitAis(simtime_t start, simtime_t end) override;
    /**
     * Check overlap with recorded transmissions. Ideal cross-service isolation still allows
     * interference from the receiving service itself.
     */
    virtual bool impairsReception(Service service, simtime_t start, simtime_t end) const override;
};

} // namespace inet::vdes

#endif
