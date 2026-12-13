//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5TX_H
#define __INET_ITSG5TX_H

#include "inet/linklayer/ieee80211/mac/Tx.h"
#include "inet/linklayer/ieee80211/mac/contract/IDataTransmissionRepetition.h"

namespace inet::ieee80211 {

/**
 * ITS-G5 frame transmitter implementing IEEE 802.11bd/31.2 duration signaling and repetitions.
 *
 * Adjusts MAC Duration/ID fields for non-NGV interoperability and performs
 * back-to-back SIFS-spaced transmissions of repeated group-addressed data frames.
 */
class INET_API ItsG5Tx : public Tx, public IDataTransmissionRepetition
{
  private:
    int repetitionsRemaining = 0; ///< Number of SIFS-spaced repetitions left to transmit for the current frame.
    simtime_t repeatSpacing; ///< Inter-repetition wait time (SIFS) before starting the next copy.

  public:
    using Tx::transmitFrame;

    /**
     * Prepares ITS-G5 duration signaling and repetition state, then starts frame transmission.
     *
     * @param packet Frame packet to transmit.
     * @param header MAC header of the frame.
     * @param ifs Interframe space to wait before transmission.
     * @param updateLocalNav Whether to update the local NAV after transmission.
     * @param callback Completion callback notified when the exchange finishes.
     */
    virtual void transmitFrame(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, simtime_t ifs,
            bool updateLocalNav, ITx::ICallback *callback) override;

    /**
     * Returns the number of additional repetitions requested for the given packet.
     *
     * @param packet Packet carrying an optional ItsG5TransmissionReq tag.
     * @return Number of extra repetitions (0..3).
     */
    virtual int getDataRepetitionCount(const Packet *packet) const override;

    /**
     * Schedules the next SIFS-spaced repetition if repetitions remain, or completes the transmission.
     */
    virtual void radioTransmissionFinished() override;
};

} // namespace inet::ieee80211

#endif
