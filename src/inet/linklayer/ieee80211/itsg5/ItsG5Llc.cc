//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5Llc.h"

#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/linklayer/ieee802/Ieee802EpdHeader_m.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5TransmissionReq_m.h"
#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211NgvMode.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Tag_m.h"

namespace inet::ieee80211 {

Define_Module(ItsG5Llc);

void ItsG5Llc::encapsulate(Packet *packet)
{
    const auto protocol = packet->getTag<PacketProtocolTag>()->getProtocol();
    const auto etherType = ProtocolGroup::getEthertypeProtocolGroup()->getProtocolNumber(protocol);
    auto request = packet->findTagForUpdate<ItsG5TransmissionReq>();
    if (!request) {
        request = packet->addTag<ItsG5TransmissionReq>();
        if (etherType == par("legacyEtherType").intValue())
            request->setFormat(ITS_G5_NON_NGV_10);
    }
    if (request->getRepetitions() < 0 || request->getRepetitions() > 3)
        throw cRuntimeError("ITS-G5 repetition count must be between 0 and 3");
    if (request->getMidamblePeriodicity() != 4 && request->getMidamblePeriodicity() != 8 && request->getMidamblePeriodicity() != 16)
        throw cRuntimeError("ITS-G5 midamble periodicity must be 4, 8, or 16");
    // IEEE Std 802.11-2024, 31.2.4. Repetition applies only to group NON_NGV_10.
    auto addresses = packet->findTag<MacAddressReq>();
    if (request->getFormat() != ITS_G5_NON_NGV_10 || !addresses || !addresses->getDestAddress().isMulticast())
        request->setRepetitions(0);
    if (request->getFormat() == ITS_G5_NON_NGV_10)
        Ieee80211LlcLpd::encapsulate(packet);
    else {
        auto header = makeShared<Ieee802EpdHeader>();
        header->setEtherType(etherType);
        packet->insertAtFront(header);
        packet->getTagForUpdate<PacketProtocolTag>()->setProtocol(&Protocol::ieee802epd);
    }
}

void ItsG5Llc::decapsulate(Packet *packet)
{
    if (getProtocolForPacket(*packet) == &Protocol::ieee8022llc)
        Ieee80211LlcLpd::decapsulate(packet);
    else {
        const auto header = packet->popAtFront<Ieee802EpdHeader>();
        const auto payload = ProtocolGroup::getEthertypeProtocolGroup()->findProtocol(header->getEtherType());
        if (payload) {
            packet->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(payload);
            packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(payload);
        }
        else {
            packet->removeTagIfPresent<DispatchProtocolReq>();
            packet->removeTagIfPresent<PacketProtocolTag>();
        }
    }
}

const Protocol *ItsG5Llc::getProtocolForPacket(const Packet& packet) const
{
    const auto indication = packet.findTag<physicallayer::Ieee80211ModeInd>();
    return indication && dynamic_cast<const physicallayer::Ieee80211NgvMode *>(indication->getMode()) ?
        &Protocol::ieee802epd : &Protocol::ieee8022llc;
}

} // namespace inet::ieee80211
