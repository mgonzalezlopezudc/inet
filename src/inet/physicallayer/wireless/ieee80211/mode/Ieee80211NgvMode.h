//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IEEE80211NGVMODE_H
#define __INET_IEEE80211NGVMODE_H

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211ModeBase.h"

namespace inet::physicallayer {

class INET_API Ieee80211NgvDataMode : public IIeee80211DataMode
{
  private:
    int dataBitsPerSymbol;
    int midamblePeriodicity;
    const IModulation *modulation;

  public:
    Ieee80211NgvDataMode(int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation);

    int getInitialSymbolCount(b length) const;
    bool needsExtraSymbol(b length) const;
    int getMidamblePeriodicity() const { return midamblePeriodicity; }
    int getDataBitsPerSymbol() const { return dataBitsPerSymbol; }

    virtual std::ostream& printToStream(std::ostream& stream, int level, int flags) const override;
    virtual Hz getBandwidth() const override { return MHz(10); }
    virtual bps getNetBitrate() const override { return bps(dataBitsPerSymbol * 125000); }
    virtual bps getGrossBitrate() const override { return 2.0 * getNetBitrate(); }
    virtual b getPaddingLength(b length) const override;
    virtual b getCompleteLength(b length) const override { return b(16) + length + getPaddingLength(length); }
    virtual const simtime_t getDuration(b length) const override;
    virtual const simtime_t getSymbolInterval() const override { return SimTime(8, SIMTIME_US); }
    virtual const IModulation *getModulation() const override { return modulation; }
    virtual int getNumberOfSpatialStreams() const override { return 1; }
};

class INET_API Ieee80211NgvMode : public Ieee80211ModeBase
{
  private:
    const int mcs;
    const Ieee80211NgvDataMode dataMode;

    Ieee80211NgvMode(const char *name, int mcs, int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation);
    static uint8_t computeSignalCrc(uint32_t signal);

  public:
    static const Ieee80211NgvMode *findMode(int mcs, int midamblePeriodicity);
    static uint32_t packSignal(const Ieee80211NgvPhyHeader& header);

    int getMcs() const { return mcs; }
    void setSignalFields(Ieee80211NgvPhyHeader& header) const;
    bool matchesSignalFields(const Ieee80211NgvPhyHeader& header) const;

    virtual const IIeee80211PreambleMode *getPreambleMode() const override;
    virtual const IIeee80211HeaderMode *getHeaderMode() const override;
    virtual const Ieee80211NgvDataMode *getDataMode() const override { return &dataMode; }
    virtual const simtime_t getDuration(b length) const override;
    virtual const simtime_t getSlotTime() const override { return SimTime(13, SIMTIME_US); }
    virtual const simtime_t getSifsTime() const override { return SimTime(32, SIMTIME_US); }
    virtual const simtime_t getRifsTime() const override { return -1; }
    virtual const simtime_t getCcaTime() const override { return SimTime(8, SIMTIME_US); }
    virtual const simtime_t getPhyRxStartDelay() const override { return SimTime(64, SIMTIME_US); }
    virtual const simtime_t getRxTxTurnaroundTime() const override { return -1; }
    virtual const simtime_t getPreambleLength() const override { return getPreambleMode()->getDuration(); }
    virtual const simtime_t getPlcpHeaderLength() const override { return getHeaderMode()->getDuration(); }
    virtual int getLegacyCwMin() const override { return 15; }
    virtual int getLegacyCwMax() const override { return 1023; }
    virtual int getMpduMaxLength() const override;
};

} // namespace inet::physicallayer

#endif
