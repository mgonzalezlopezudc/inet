//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5RATESELECTION_H
#define __INET_ITSG5RATESELECTION_H

#include "inet/linklayer/ieee80211/mac/rateselection/QosRateSelection.h"

namespace inet::ieee80211 {

/**
 * Selects IEEE 802.11p legacy or IEEE 802.11bd NGV PHY modes for ITS-G5 frames.
 *
 * Inspects the ItsG5TransmissionReq tag on outgoing packets to choose between
 * the configured legacy 10 MHz OFDM data mode and an NGV mode parameterized by
 * MCS and midamble periodicity.
 */
class INET_API ItsG5RateSelection : public QosRateSelection
{
  private:
    const physicallayer::IIeee80211Mode *legacyDataMode = nullptr; ///< Configured legacy 10 MHz IEEE 802.11p data mode.

  protected:
    /**
     * Resolves the configured legacy 10 MHz IEEE 802.11p data mode.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

  public:
    /**
     * Selects the PHY mode for an RTS frame protecting a data packet.
     *
     * @param packet RTS frame packet.
     * @param rtsFrame RTS MAC header.
     * @param protectedPacket Data packet protected by the RTS/CTS exchange.
     * @param txopProcedure Active TXOP procedure.
     * @return Selected PHY mode for the RTS frame.
     */
    virtual const physicallayer::IIeee80211Mode *computeRtsFrameMode(Packet *packet, const Ptr<const Ieee80211RtsFrame>& rtsFrame,
            const Packet *protectedPacket, TxopProcedure *txopProcedure) override;

    /**
     * Selects the PHY mode for a frame based on its ITS-G5 transmission request tag.
     *
     * @param packet Frame packet to transmit.
     * @param header MAC header of the frame.
     * @param txop Active TXOP procedure.
     * @return Selected legacy or NGV PHY mode.
     */
    virtual const physicallayer::IIeee80211Mode *computeMode(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, TxopProcedure *txop) override;
};

} // namespace inet::ieee80211

#endif
