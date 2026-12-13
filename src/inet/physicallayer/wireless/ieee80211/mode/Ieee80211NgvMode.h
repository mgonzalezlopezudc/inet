//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IEEE80211NGVMODE_H
#define __INET_IEEE80211NGVMODE_H

#include "inet/physicallayer/wireless/ieee80211/mode/Ieee80211ModeBase.h"

namespace inet::physicallayer {

/**
 * Data mode descriptor for IEEE 802.11bd Next Generation V2X (NGV) 10 MHz OFDM transmissions.
 *
 * Models symbol counts, LDPC extra-symbol decisions, midamble insertion, bitrates,
 * and payload durations for a given MCS data-bits-per-symbol and midamble periodicity.
 */
class INET_API Ieee80211NgvDataMode : public IIeee80211DataMode
{
  private:
    int dataBitsPerSymbol;   ///< Number of uncoded data bits carried per OFDM symbol.
    int midamblePeriodicity; ///< Periodicity in OFDM symbols between inserted NGV midambles (4, 8, or 16).
    const IModulation *modulation; ///< Subcarrier modulation scheme.

  public:
    /**
     * Constructs an NGV data mode.
     *
     * @param dataBitsPerSymbol Number of uncoded data bits carried per OFDM symbol.
     * @param midamblePeriodicity Periodicity in symbols between inserted NGV midambles (4, 8, or 16).
     * @param modulation Subcarrier modulation scheme.
     */
    Ieee80211NgvDataMode(int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation);

    /**
     * Computes the initial OFDM data symbol count before LDPC extra-symbol adjustment.
     *
     * @param length PSDU payload length in bits.
     * @return Initial symbol count.
     */
    int getInitialSymbolCount(b length) const;

    /**
     * Determines whether an extra LDPC OFDM symbol is required for the given payload length.
     *
     * @param length PSDU payload length in bits.
     * @return True if an extra symbol is needed.
     */
    bool needsExtraSymbol(b length) const;

    /**
     * Returns the configured midamble periodicity in OFDM data symbols.
     *
     * @return Midamble periodicity in symbols (4, 8, or 16).
     */
    int getMidamblePeriodicity() const { return midamblePeriodicity; }

    /**
     * Returns the number of data bits carried per OFDM symbol.
     *
     * @return Uncoded data bits per OFDM symbol.
     */
    int getDataBitsPerSymbol() const { return dataBitsPerSymbol; }

    /**
     * Prints a human-readable description of this data mode to the stream.
     *
     * @param stream Output stream.
     * @param level Detail level.
     * @param flags Formatting flags.
     * @return Reference to @p stream.
     */
    virtual std::ostream& printToStream(std::ostream& stream, int level, int flags) const override;

    /**
     * Returns the 10 MHz NGV channel bandwidth.
     *
     * @return Channel bandwidth (10 MHz).
     */
    virtual Hz getBandwidth() const override { return MHz(10); }

    /**
     * Returns the net payload bitrate in bits per second.
     *
     * @return Net bitrate in bps.
     */
    virtual bps getNetBitrate() const override { return bps(dataBitsPerSymbol * 125000); }

    /**
     * Returns the gross coded bitrate in bits per second (rate 1/2 coding).
     *
     * @return Gross bitrate in bps.
     */
    virtual bps getGrossBitrate() const override { return 2.0 * getNetBitrate(); }

    /**
     * Computes the pad length appended after the SERVICE and PSDU bits.
     *
     * @param length PSDU payload length in bits.
     * @return Padding length in bits.
     */
    virtual b getPaddingLength(b length) const override;

    /**
     * Computes the total bit length including the 16-bit SERVICE field, PSDU, and padding.
     *
     * @param length PSDU payload length in bits.
     * @return Complete data field length in bits.
     */
    virtual b getCompleteLength(b length) const override { return b(16) + length + getPaddingLength(length); }

    /**
     * Computes the duration of the NGV data field including symbols and midambles.
     *
     * @param length PSDU payload length in bits.
     * @return Duration of the data symbols and midambles.
     */
    virtual const simtime_t getDuration(b length) const override;

    /**
     * Returns the 8 us NGV OFDM symbol interval.
     *
     * @return Symbol interval duration (8 us).
     */
    virtual const simtime_t getSymbolInterval() const override { return SimTime(8, SIMTIME_US); }

    /**
     * Returns the modulation scheme used for data subcarriers.
     *
     * @return Subcarrier modulation descriptor.
     */
    virtual const IModulation *getModulation() const override { return modulation; }

    /**
     * Returns the number of spatial streams (1 for supported single-stream NGV modes).
     *
     * @return Number of spatial streams (1).
     */
    virtual int getNumberOfSpatialStreams() const override { return 1; }
};

/**
 * Complete IEEE 802.11bd NGV PHY mode combining preamble, header, and data modes.
 */
class INET_API Ieee80211NgvMode : public Ieee80211ModeBase
{
  private:
    const int mcs; ///< NGV Modulation and Coding Scheme (MCS) index.
    const Ieee80211NgvDataMode dataMode; ///< Associated NGV data mode descriptor.

    /**
     * Constructs an IEEE 802.11bd NGV PHY mode instance.
     *
     * @param name Human-readable mode name.
     * @param mcs NGV MCS index (0, 1, or 3).
     * @param dataBitsPerSymbol Number of uncoded data bits per OFDM symbol.
     * @param midamblePeriodicity Midamble spacing in OFDM symbols (4, 8, or 16).
     * @param modulation Subcarrier modulation scheme.
     */
    Ieee80211NgvMode(const char *name, int mcs, int dataBitsPerSymbol, int midamblePeriodicity, const IModulation *modulation);

    /**
     * Computes the 4-bit truncated CRC-8 over the lower 14 bits of the packed NGV-SIG word.
     *
     * @param signal Packed NGV-SIG word containing bits 0..13.
     * @return 4-bit complemented CRC value.
     */
    static uint8_t computeSignalCrc(uint32_t signal);

  public:
    /**
     * Looks up a compliant NGV mode instance by MCS index and midamble periodicity.
     *
     * @param mcs NGV modulation and coding scheme index (0, 1, or 3).
     * @param midamblePeriodicity Midamble spacing in symbols (4, 8, or 16).
     * @return Matching NGV mode, or nullptr if unsupported.
     */
    static const Ieee80211NgvMode *findMode(int mcs, int midamblePeriodicity);

    /**
     * Packs the NGV-SIG header fields into a 24-bit SIGNAL word.
     *
     * @param header NGV PHY header containing SIGNAL fields.
     * @return Packed SIGNAL bitfield.
     */
    static uint32_t packSignal(const Ieee80211NgvPhyHeader& header);

    /**
     * Returns the MCS index of this NGV mode.
     *
     * @return NGV MCS index.
     */
    int getMcs() const { return mcs; }

    /**
     * Populates the NGV-SIG fields and CRC on a PHY header for this mode.
     *
     * @param header NGV PHY header to populate.
     */
    void setSignalFields(Ieee80211NgvPhyHeader& header) const;

    /**
     * Checks whether a received NGV PHY header matches this mode's SIGNAL fields and CRC.
     *
     * @param header Received NGV PHY header.
     * @return True if all SIGNAL fields and CRC match this mode.
     */
    bool matchesSignalFields(const Ieee80211NgvPhyHeader& header) const;

    /**
     * Returns the shared 10 MHz OFDM legacy preamble mode.
     *
     * @return Pointer to the 10 MHz OFDM preamble mode.
     */
    virtual const IIeee80211PreambleMode *getPreambleMode() const override;

    /**
     * Returns the NGV PLCP header mode.
     *
     * @return Pointer to the NGV PLCP header mode.
     */
    virtual const IIeee80211HeaderMode *getHeaderMode() const override;

    /**
     * Returns the NGV data mode.
     *
     * @return Pointer to this mode's data mode descriptor.
     */
    virtual const Ieee80211NgvDataMode *getDataMode() const override { return &dataMode; }

    /**
     * Computes the total PPDU duration for the given PSDU bit length.
     *
     * @param length PSDU payload length in bits.
     * @return Total PPDU duration including preamble, headers, training fields, and data.
     */
    virtual const simtime_t getDuration(b length) const override;

    /**
     * Returns the 13 us slot time.
     *
     * @return Slot duration (13 us).
     */
    virtual const simtime_t getSlotTime() const override { return SimTime(13, SIMTIME_US); }

    /**
     * Returns the 32 us SIFS time.
     *
     * @return Short interframe space duration (32 us).
     */
    virtual const simtime_t getSifsTime() const override { return SimTime(32, SIMTIME_US); }

    /**
     * Returns -1 since RIFS is not used.
     *
     * @return -1 indicating RIFS is unsupported.
     */
    virtual const simtime_t getRifsTime() const override { return -1; }

    /**
     * Returns the 8 us CCA time.
     *
     * @return Clear channel assessment duration (8 us).
     */
    virtual const simtime_t getCcaTime() const override { return SimTime(8, SIMTIME_US); }

    /**
     * Returns the 64 us PHY RX-start delay.
     *
     * @return PHY RX-start delay (64 us).
     */
    virtual const simtime_t getPhyRxStartDelay() const override { return SimTime(64, SIMTIME_US); }

    /**
     * Returns -1 (unspecified RX-TX turnaround time).
     *
     * @return -1 indicating RX-TX turnaround time is unspecified.
     */
    virtual const simtime_t getRxTxTurnaroundTime() const override { return -1; }

    /**
     * Returns the preamble duration.
     *
     * @return Preamble duration.
     */
    virtual const simtime_t getPreambleLength() const override { return getPreambleMode()->getDuration(); }

    /**
     * Returns the PLCP header duration.
     *
     * @return PLCP header duration.
     */
    virtual const simtime_t getPlcpHeaderLength() const override { return getHeaderMode()->getDuration(); }

    /**
     * Returns the legacy minimum contention window (15).
     *
     * @return Minimum contention window size (15).
     */
    virtual int getLegacyCwMin() const override { return 15; }

    /**
     * Returns the legacy maximum contention window (1023).
     *
     * @return Maximum contention window size (1023).
     */
    virtual int getLegacyCwMax() const override { return 1023; }

    /**
     * Computes the maximum MPDU byte length permitted within the NGV PPDU duration limit.
     *
     * @return Maximum MPDU length in bytes.
     */
    virtual int getMpduMaxLength() const override;
};

} // namespace inet::physicallayer

#endif
