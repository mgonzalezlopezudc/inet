//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5RateSelection.h"

#include "inet/linklayer/ieee80211/itsg5/ItsG5TransmissionReq_m.h"
#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211ModeSet.h"
#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211NgvMode.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5RateSelection);

void ItsG5RateSelection::initialize(int stage)
{
    QosRateSelection::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        legacyDataMode = Ieee80211ModeSet::getModeSet("p")->getMode(bps(par("legacyDataBitrate")));
}

const IIeee80211Mode *ItsG5RateSelection::computeRtsFrameMode(Packet *packet, const Ptr<const Ieee80211RtsFrame>& rtsFrame,
        const Packet *protectedPacket, TxopProcedure *txopProcedure)
{
    const auto request = protectedPacket->findTag<ItsG5TransmissionReq>();
    if (request && request->getFormat() == ITS_G5_NON_NGV_10) {
        // IEEE Std 802.11-2024, 31.2.1: use the legacy format to reach a non-NGV peer.
        if (controlFrameMode && !dynamic_cast<const Ieee80211NgvMode *>(controlFrameMode))
            return controlFrameMode;
        return legacyDataMode;
    }
    return QosRateSelection::computeRtsFrameMode(packet, rtsFrame, protectedPacket, txopProcedure);
}

const IIeee80211Mode *ItsG5RateSelection::computeMode(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, TxopProcedure *txop)
{
    const auto request = packet->findTag<ItsG5TransmissionReq>();
    if (!request || !dynamicPtrCast<const Ieee80211DataHeader>(header))
        return QosRateSelection::computeMode(packet, header, txop);
    if (request->getFormat() == ITS_G5_NON_NGV_10)
        return legacyDataMode;
    const auto selected = QosRateSelection::computeMode(packet, header, txop);
    const auto ngv = check_and_cast<const Ieee80211NgvMode *>(selected);
    return Ieee80211NgvMode::findMode(ngv->getMcs(), request->getMidamblePeriodicity());
}

} // namespace inet::ieee80211
