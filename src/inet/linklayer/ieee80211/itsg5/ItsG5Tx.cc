//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5Tx.h"

#include "inet/linklayer/ieee80211/itsg5/ItsG5TransmissionReq_m.h"
#include "inet/linklayer/ieee80211/mac/Ieee80211Frame_m.h"
#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211NgvMode.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Tag_m.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5Tx);

int ItsG5Tx::getDataRepetitionCount(const Packet *packet) const
{
    // The LLC has normalized this request for the format and the destination.
    const auto request = packet->findTag<ItsG5TransmissionReq>();
    return request ? request->getRepetitions() : 0;
}

void ItsG5Tx::transmitFrame(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, simtime_t ifs,
        bool updateLocalNav, ITx::ICallback *callback)
{
    Enter_Method_Silent();
    repetitionsRemaining = 0;
    const auto modeRequest = packet->findTag<Ieee80211ModeReq>();
    const auto mode = modeRequest ? modeRequest->getMode() : nullptr;
    const auto dataHeader = dynamicPtrCast<const Ieee80211DataOrMgmtHeader>(header);
    const bool group = dataHeader && header->getReceiverAddress().isMulticast();
    if (mode && !dynamic_cast<const Ieee80211NgvMode *>(mode)) {
        // IEEE Std 802.11-2024, 31.2.1. An individually addressed data frame
        // in this zero-limit TXOP already reserves the SIFS and ordinary ACK.
        const auto duration = header->getDurationField();
        if (group || (header->getType() == ST_ACK && duration == SIMTIME_ZERO) ||
            (dataHeader && duration > SIMTIME_ZERO && (header->getType() == ST_DATA_WITH_QOS || dynamicPtrCast<const Ieee80211MgmtHeader>(header))))
        {
            auto updated = packet->removeAtFront<Ieee80211MacHeader>();
            updated->setDurationField(group || header->getType() == ST_ACK ? SimTime(2, SIMTIME_US) : duration + SimTime(4, SIMTIME_US));
            packet->insertAtFront(updated);
        }
        if (group) {
            repetitionsRemaining = getDataRepetitionCount(packet);
            repeatSpacing = mode->getSifsTime();
        }
    }
    Tx::transmitFrame(packet, packet->peekAtFront<Ieee80211MacHeader>(), ifs, updateLocalNav, callback);
}

void ItsG5Tx::radioTransmissionFinished()
{
    Enter_Method_Silent();
    if (transmitting && repetitionsRemaining > 0) {
        // IEEE Std 802.11-2024, 31.2.4 and 32.2.5.2. Keep the one prepared
        // MPDU and signal exchange completion after the final PPDU.
        --repetitionsRemaining;
        transmitting = false;
        auto repetition = frame->addTagIfAbsent<ItsG5RepetitionTag>();
        repetition->setCopyIndex(repetition->getCopyIndex() + 1);
        EV_DETAIL << "Scheduled ITS-G5 repetition treeId=" << frame->getTreeId() << " copyIndex=" << repetition->getCopyIndex()
                  << " after " << repeatSpacing << " s\n";
        scheduleAfter(repeatSpacing, endIfsTimer);
    }
    else
        Tx::radioTransmissionFinished();
}

} // namespace inet::ieee80211
