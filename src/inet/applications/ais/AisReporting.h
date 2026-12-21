// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISREPORTING_H
#define __INET_AISREPORTING_H

#include "inet/common/SimpleModule.h"
#include "inet/common/geometry/common/GeographicCoordinateSystem.h"
#include "inet/linklayer/ais/AisMessage_m.h"
#include "inet/linklayer/ais/IAisMotionProvider.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Builds AIS reports from station identity and motion for AisMac. Its observations also feed local
 * vessel tracking.
 */
class INET_API AisReporting : public SimpleModule, public IAisMotionProvider
{
  public:
    using Motion = AisStationMotion;

  private:
    IMobility *mobility = nullptr;
    IGeographicCoordinateSystem *coordinates = nullptr;
    simsignal_t reportReceivedSignal;
    simsignal_t staticDataChangedSignal;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void handleParameterChange(const char *parameterName) override;

  public:
    intval_t getMmsi() const;
    intval_t getNavigationStatus() const;
    intval_t getShipType() const;

    /**
     * Sample station motion using the configured coordinate system. Unavailable components
     * retain their sentinel values.
     */
    virtual Motion getMotion() const override;
    Ptr<AisMessage> makeReport(int messageId, int part, uint32_t communicationState, bool itdma, bool carrierSense,
        bool assigned, bool lowPower, bool classA = false) const;
};

} // namespace inet::ais

#endif
