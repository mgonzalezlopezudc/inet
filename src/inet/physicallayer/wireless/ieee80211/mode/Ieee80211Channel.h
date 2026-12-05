//
// Copyright (C) 2014 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//


#ifndef __INET_IEEE80211CHANNEL_H
#define __INET_IEEE80211CHANNEL_H

#include <optional>

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211Band.h"

namespace inet {

namespace physicallayer {

class INET_API Ieee80211Channel : public IPrintableObject
{
  protected:
    const IIeee80211Band *band;
    int channelNumber;

  private:
    std::optional<Hz> centerFrequencySnapshot;

  public:
    Ieee80211Channel(const IIeee80211Band *band, int channelNumber);

    static Ieee80211Channel snapshotOf(const Ieee80211Channel& channel);

    virtual std::ostream& printToStream(std::ostream& stream, int level, int evFlags = 0) const override;

    virtual const IIeee80211Band *getBand() const { return band; }
    virtual int getChannelNumber() const { return channelNumber; }
    virtual Hz getCenterFrequency() const { return centerFrequencySnapshot ? *centerFrequencySnapshot : band->getCenterFrequency(channelNumber); }
};

} // namespace physicallayer

} // namespace inet

#endif

