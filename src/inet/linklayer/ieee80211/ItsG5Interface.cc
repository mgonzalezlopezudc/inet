//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/ItsG5Interface.h"

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211Band.h"

namespace inet::ieee80211 {

Define_Module(ItsG5Interface);

void ItsG5Interface::initialize(int stage)
{
    NetworkInterface::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto profile = par("profile").intValue();
        if (profile != 1 && profile != 2)
            throw cRuntimeError("ITS-G5 profile must be 1 or 2");
        const auto channelNumber = par("channelNumber").intValue();
        const auto& band = physicallayer::Ieee80211CompliantBands::band5_9GHz;
        if (channelNumber < 0 || channelNumber >= band.getNumChannels())
            throw cRuntimeError("channelNumber must be a fixed index in the 5.9 GHz band (0 to %d)", band.getNumChannels() - 1);
    }
}

} // namespace inet::ieee80211
