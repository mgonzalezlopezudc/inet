//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211NgvMode.h"

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211OfdmMode.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211OfdmSignalField.h"

namespace inet::physicallayer {

namespace {

class Ieee80211NgvHeaderMode : public IIeee80211HeaderMode
{
  public:
    virtual std::ostream& printToStream(std::ostream& stream, int level, int flags) const override { return stream << "Ieee80211NgvHeaderMode"; }
    virtual bps getNetBitrate() const override { return Mbps(3); }
    virtual bps getGrossBitrate() const override { return Mbps(6); }
    virtual b getLength() const override { return B(14); }
    virtual const simtime_t getDuration() const override { return SimTime(32, SIMTIME_US); }
    virtual const simtime_t getSymbolInterval() const override { return SimTime(8, SIMTIME_US); }
    virtual const IModulation *getModulation() const override { return Ieee80211OfdmCompliantModes::ofdmHeaderMode3MbpsRate13.getModulation(); }
    virtual Ptr<Ieee80211PhyHeader> createHeader() const override { return makeShared<Ieee80211NgvPhyHeader>(); }
};

// R1-R4 are 1101 for 3 Mb/s (IEEE 802.11-2024 Table 17-6).
constexpr int legacySignalRate = 0b1011;
constexpr int maxPpduDurationUs = 10968;

} // namespace

Ieee80211NgvDataMode::Ieee80211NgvDataMode(int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation) :
    dataBitsPerSymbol(dataBitsPerSymbol), midamblePeriodicity(midamblePeriodicity), modulation(modulation)
{
}

std::ostream& Ieee80211NgvDataMode::printToStream(std::ostream& stream, int level, int flags) const
{
    return stream << "Ieee80211NgvDataMode, bitrate = " << getNetBitrate() << ", midamble periodicity = " << midamblePeriodicity;
}

int Ieee80211NgvDataMode::getInitialSymbolCount(b length) const
{
    // IEEE Std 802.11-2024, 32.3.9.1 and Equation (21-62), one stream and no STBC.
    return (length.get<b>() + 16 + dataBitsPerSymbol - 1) / dataBitsPerSymbol;
}

bool Ieee80211NgvDataMode::needsExtraSymbol(b length) const
{
    // IEEE Std 802.11-2024, 21.3.10.5.4 and 19.3.11.7.5. All supported MCSs use rate 1/2.
    const int payloadBits = getInitialSymbolCount(length) * dataBitsPerSymbol;
    const int availableBits = 2 * payloadBits;
    int codewords = 1;
    int codewordBits;
    if (availableBits <= 648)
        codewordBits = availableBits >= payloadBits + 456 ? 1296 : 648;
    else if (availableBits <= 1296)
        codewordBits = availableBits >= payloadBits + 732 ? 1944 : 1296;
    else if (availableBits <= 1944)
        codewordBits = 1944;
    else if (availableBits <= 2592) {
        codewords = 2;
        codewordBits = availableBits >= payloadBits + 1458 ? 1944 : 1296;
    }
    else {
        codewords = (payloadBits + 971) / 972;
        codewordBits = 1944;
    }
    const int parityBits = codewords * codewordBits / 2;
    const int shortenedBits = std::max(0, parityBits - payloadBits);
    const int puncturedBits = std::max(0, 2 * parityBits - availableBits - shortenedBits);
    return (10 * puncturedBits > parityBits && 5 * shortenedBits < 6 * puncturedBits) ||
           10 * puncturedBits > 3 * parityBits;
}

b Ieee80211NgvDataMode::getPaddingLength(b length) const
{
    return b(getInitialSymbolCount(length) * dataBitsPerSymbol) - b(16) - length;
}

const simtime_t Ieee80211NgvDataMode::getDuration(b length) const
{
    const int symbols = getInitialSymbolCount(length) + needsExtraSymbol(length);
    // IEEE Std 802.11-2024, Equation (32-36), no midamble follows the final data symbol.
    const int midambles = (symbols - 1) / midamblePeriodicity;
    return getSymbolInterval() * (symbols + midambles);
}

Ieee80211NgvMode::Ieee80211NgvMode(const char *name, int mcs, int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation) :
    Ieee80211ModeBase(name), mcs(mcs), dataMode(dataBitsPerSymbol, midamblePeriodicity, modulation)
{
}

const Ieee80211NgvMode *Ieee80211NgvMode::findMode(int mcs, int midamblePeriodicity)
{
    // IEEE Std 802.11-2024, Table 32-21 and ETSI EN 303 797 V2.1.1, 4.3.1 and Table 6.
    using Modulations = Ieee80211OfdmCompliantModulations;
    static const Ieee80211NgvMode modes[] = {
        {"ngvMcs0Midamble8", 0, 26, 8, &Modulations::subcarriers52BpskModulation},
        {"ngvMcs0Midamble4", 0, 26, 4, &Modulations::subcarriers52BpskModulation},
        {"ngvMcs0Midamble16", 0, 26, 16, &Modulations::subcarriers52BpskModulation},
        {"ngvMcs1Midamble8", 1, 52, 8, &Modulations::subcarriers52QpskModulation},
        {"ngvMcs1Midamble4", 1, 52, 4, &Modulations::subcarriers52QpskModulation},
        {"ngvMcs1Midamble16", 1, 52, 16, &Modulations::subcarriers52QpskModulation},
        {"ngvMcs3Midamble8", 3, 104, 8, &Modulations::subcarriers52Qam16Modulation},
        {"ngvMcs3Midamble4", 3, 104, 4, &Modulations::subcarriers52Qam16Modulation},
        {"ngvMcs3Midamble16", 3, 104, 16, &Modulations::subcarriers52Qam16Modulation},
    };
    for (const auto& mode : modes)
        if (mode.getMcs() == mcs && mode.getDataMode()->getMidamblePeriodicity() == midamblePeriodicity)
            return &mode;
    return nullptr;
}

const IIeee80211PreambleMode *Ieee80211NgvMode::getPreambleMode() const
{
    return &Ieee80211OfdmCompliantModes::ofdmPreambleModeCS10MHz;
}

const IIeee80211HeaderMode *Ieee80211NgvMode::getHeaderMode() const
{
    static const Ieee80211NgvHeaderMode header;
    return &header;
}

const simtime_t Ieee80211NgvMode::getDuration(b length) const
{
    // IEEE Std 802.11-2024, Table 32-6 and Equation (32-42). The 8 us NGV-STF
    // and 8 us NGV-LTF-2x follow the SIGNAL fields, before the first data symbol.
    return getPreambleLength() + getPlcpHeaderLength() + SimTime(16, SIMTIME_US) + dataMode.getDuration(length);
}

int Ieee80211NgvMode::getMpduMaxLength() const
{
    // The limit is set by the L-SIG duration capacity for this MCS and midamble spacing.
    int low = 0;
    int high = maxPpduDurationUs / 8 * dataMode.getDataBitsPerSymbol() / 8;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (getDuration(B(middle)) <= SimTime(maxPpduDurationUs, SIMTIME_US))
            low = middle;
        else
            high = middle - 1;
    }
    return low;
}

uint32_t Ieee80211NgvMode::packSignal(const Ieee80211NgvPhyHeader& header)
{
    return header.getPhyVersion() | (uint32_t(header.getBandwidth()) << 2) | (uint32_t(header.getMcs()) << 3) |
           (uint32_t(header.getTwoSpatialStreams()) << 7) | (uint32_t(header.getMidamblePeriodicity()) << 8) |
           (uint32_t(header.getShortLtf()) << 10) | (uint32_t(header.getExtraSymbol()) << 11) |
           (uint32_t(header.getLtfRepetition()) << 12) | (uint32_t(header.getReserved()) << 13) |
           (uint32_t(header.getCrc()) << 14) | (uint32_t(header.getTail()) << 18);
}

uint8_t Ieee80211NgvMode::computeSignalCrc(uint32_t signal)
{
    // IEEE Std 802.11-2024, Table 32-10 and 27.3.11.7.3. The four low bits of
    // the complemented CRC-8 are sent least significant bit first.
    uint8_t crc = 0xFF;
    for (int bit = 0; bit <= 13; ++bit) {
        bool feedback = ((crc >> 7) ^ (signal >> bit)) & 1;
        crc <<= 1;
        if (feedback)
            crc ^= 0x07;
    }
    return (~crc) & 0xF;
}

void Ieee80211NgvMode::setSignalFields(Ieee80211NgvPhyHeader& header) const
{
    auto duration = getDuration(header.getLengthField());
    if (duration > SimTime(maxPpduDurationUs, SIMTIME_US))
        throw cRuntimeError("NGV PPDU duration exceeds 10.968 ms");
    // IEEE Std 802.11-2024, 32.3.8.5, Equation (32-8), and Table 17-6.
    header.setLegacyRate(legacySignalRate);
    header.setLegacyLength((duration.inUnit(SIMTIME_US) - 40) / 8 * 3 - 3);
    header.setLegacyParity(computeIeee80211OfdmSignalParity(header.getLegacyRate(), false, header.getLegacyLength()));
    header.setMcs(mcs);
    header.setMidamblePeriodicity(dataMode.getMidamblePeriodicity() == 4 ? 0 : dataMode.getMidamblePeriodicity() == 8 ? 1 : 2);
    header.setExtraSymbol(dataMode.needsExtraSymbol(header.getLengthField()));
    header.setCrc(computeSignalCrc(packSignal(header)));
}

bool Ieee80211NgvMode::matchesSignalFields(const Ieee80211NgvPhyHeader& header) const
{
    if (header.getLengthField() <= B(0) || getDuration(header.getLengthField()) > SimTime(maxPpduDurationUs, SIMTIME_US))
        return false;
    Ieee80211NgvPhyHeader expected;
    expected.setLengthField(header.getLengthField());
    setSignalFields(expected);
    return packSignal(header) == packSignal(expected) && !header.getLegacyReserved() && !header.getLegacyTail() &&
           header.getLegacyRate() == expected.getLegacyRate() && header.getLegacyLength() == expected.getLegacyLength() &&
           header.getLegacyParity() == expected.getLegacyParity();
}

} // namespace inet::physicallayer
