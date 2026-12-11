//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5Mac.h"

#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211NgvMode.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Tag_m.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5Mac);

void ItsG5Mac::initialize(int stage)
{
    Ieee80211Mac::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        gate("lowerLayerOut")->getNextGate()->getOwnerModule()->subscribe(Ieee80211Radio::radioChannelChangedSignal, this);
        WATCH_EXPR("numTrackedRepetitions", repetitions.size());
    }
}

void ItsG5Mac::receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details)
{
    if (signalID == Ieee80211Radio::radioChannelChangedSignal) {
        Enter_Method_Silent();
        repetitions.clear();
    }
    else
        Ieee80211Mac::receiveSignal(source, signalID, value, details);
}

void ItsG5Mac::handleStopOperation(LifecycleOperation *operation)
{
    repetitions.clear();
    Ieee80211Mac::handleStopOperation(operation);
}

void ItsG5Mac::handleCrashOperation(LifecycleOperation *operation)
{
    repetitions.clear();
    Ieee80211Mac::handleCrashOperation(operation);
}

bool ItsG5Mac::isRepetition(const Packet *packet)
{
    for (auto it = repetitions.begin(); it != repetitions.end();) {
        if (it->second.lastEnd < simTime())
            it = repetitions.erase(it);
        else
            ++it;
    }
    const auto header = dynamicPtrCast<const Ieee80211DataHeader>(packet->peekAtFront<Ieee80211DataOrMgmtHeader>());
    if (!header || !header->getReceiverAddress().isMulticast() || header->getDurationField() != SimTime(2, SIMTIME_US))
        return false;
    const auto indication = packet->findTag<Ieee80211ModeInd>();
    const auto time = packet->findTag<SignalTimeInd>();
    if (!indication || !time || time->getEndTime() <= time->getStartTime() ||
        dynamic_cast<const Ieee80211NgvMode *>(indication->getMode()))
        return false;
    const auto start = time->getStartTime();
    const auto duration = time->getEndTime() - start;
    const auto cadence = duration + indication->getMode()->getSifsTime();
    const auto key = RepetitionKey(header->getTransmitterAddress(), header->getReceiverAddress(), header->getSequenceNumber().get(),
            header->getFragmentNumber(), header->getType() == ST_DATA_WITH_QOS ? header->getTid() : -1);
    // IEEE Std 802.11-2024, 32.2.5.2. Test the candidate against the cadence
    // of the first decoded copy, even when a middle copy was lost.
    auto it = repetitions.find(key);
    if (it != repetitions.end() && cadence == it->second.cadence) {
        for (int index = 1; index <= 3; ++index)
            if (start == it->second.firstStart + index * cadence)
                return true;
    }
    repetitions.insert_or_assign(key, Reception{start, cadence, time->getEndTime() + 3 * cadence});
    return false;
}

void ItsG5Mac::sendUpFrame(Packet *packet)
{
    Enter_Method_Silent();
    if (isRepetition(packet)) {
        EV_DETAIL << "Suppressed ITS-G5 repetition treeId=" << packet->getTreeId() << "\n";
        take(packet);
        delete packet;
    }
    else
        Ieee80211Mac::sendUpFrame(packet);
}

} // namespace inet::ieee80211
