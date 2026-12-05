//
// Copyright (C) 2006 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;
import inet.physicallayer.wireless.ieee80211.mode.IIeee80211Mode;
import inet.physicallayer.wireless.ieee80211.mode.Ieee80211Channel;

cplusplus {{
#include <optional>
}}

namespace inet::physicallayer;

//
// This is an abstract base class that should not be directly added as a tag.
//
class Ieee80211ModeTagBase extends TagBase
{
    const IIeee80211Mode *mode; // IEEE 802.11 transmission mode
}

//
// This request determines the IEEE 802.11 mode that should be used to transmit the packet.
// It may be present on a packet from the application to the phyisical layer.
// On the packet of a transmission, it specifies the mode that the radio used.
//
class Ieee80211ModeReq extends Ieee80211ModeTagBase
{
}

//
// This indication specifies the IEEE 802.11 mode that was used to receive the packet.
// It may be present on a packet from the phyiscal layer to the application.
//
class Ieee80211ModeInd extends Ieee80211ModeTagBase
{
    simtime_t signalExtensionDuration = -1; // Actual received extension in seconds; a negative value means unavailable.
}

//
// This is an abstract base class that should not be directly added as a tag.
//
class Ieee80211ChannelTagBase extends TagBase
{
    const Ieee80211Channel *channel @custom; // IEEE 802.11 band and channel
}

cplusplus(Ieee80211ChannelTagBase) {{
  protected:
    std::optional<Ieee80211Channel> channel;

  public:
    virtual const Ieee80211Channel *getChannel() const { return channel ? &*channel : nullptr; }
    virtual void setChannel(const Ieee80211Channel *value) {
        // Keep the channel valid after the originating radio changes channels or is deleted.
        if (value != nullptr)
            channel = Ieee80211Channel::snapshotOf(*value);
        else
            channel.reset();
    }
}}

cplusplus(Ieee80211ChannelTagBase::copy) {{
    channel = other.channel;
}}

cplusplus(Ieee80211ChannelTagBase::parsimPack) {{
    doParsimPacking(b, getChannel());
}}

cplusplus(Ieee80211ChannelTagBase::parsimUnpack) {{
    const Ieee80211Channel *value = nullptr;
    doParsimUnpacking(b, value);
    setChannel(value);
}}

//
// This request determines the IEEE 802.11 channel that should be used to transmit the packet.
// It may be present on a packet from the application to the phyisical layer.
// On the packet of a transmission, it specifies the channel that the radio used.
//
class Ieee80211ChannelReq extends Ieee80211ChannelTagBase
{
}

//
// This indication specifies the IEEE 802.11 channel that was used to receive the packet.
// It may be present on a packet from the phyiscal layer to the application.
//
class Ieee80211ChannelInd extends Ieee80211ChannelTagBase
{
}
