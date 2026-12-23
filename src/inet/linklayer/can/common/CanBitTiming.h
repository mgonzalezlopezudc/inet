//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANBITTIMING_H
#define __INET_CANBITTIMING_H

#include <cstdint>
#include <functional>
#include <vector>

#include "inet/common/INETDefs.h"
#include "inet/common/Units.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"

namespace inet {
namespace can {

using namespace units::values;

/**
 * Bit-stuffing model used when calculating CAN frame duration.
 */
enum class CanStuffingMode {
    EXACT,      ///< Compute exact dynamic and fixed stuff bits from the actual frame bitstream.
    AVERAGE,    ///< Estimate dynamic stuffing using the empirical average (~1 stuff bit per 20 bits).
    WORST_CASE, ///< Assume worst-case dynamic stuffing (floor((rawLen - 1) / 4)).
    NONE        ///< Omit dynamic stuff bits from duration estimates.
};

/**
 * Canonical arbitration key extracted from CanTag or CanFrameHeader for
 * ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5 on-wire CSMA/CR priority comparison.
 */
struct INET_API CanArbitrationKey
{
    CanFrameFormat frameFormat = CAN_CBFF; ///< CAN frame format (Classical, FD, or XL).
    uint32_t canId = 0;                    ///< CAN identifier (11-bit base/priority ID or 29-bit extended ID).
    bool rtr = false;                      ///< Remote Transmission Request bit (Classical CAN only).
    bool rrs = false;                      ///< Remote Request Substitution bit (CAN XL arbitration field).

    /**
     * Constructs an arbitration key from a CAN frame header.
     *
     * @param header Frame header providing format, identifier, and arbitration flags.
     * @return Extracted CanArbitrationKey.
     */
    static CanArbitrationKey fromHeader(const CanFrameHeader& header);

    /**
     * Constructs an arbitration key from a CAN control tag (CanReq or CanInd).
     *
     * @param tag CAN tag providing format, identifier, and arbitration flags.
     * @return Extracted CanArbitrationKey.
     */
    static CanArbitrationKey fromTag(const CanTag& tag);
};

/**
 * Breakdown of a CAN frame's nominal-phase and data-phase bit counts and
 * resulting simulation duration.
 */
struct INET_API CanFrameDuration
{
    int nominalBits = 0;                 ///< Total bits transmitted at the nominal bit rate (including trailer/IFS).
    int dataBits = 0;                    ///< Total bits transmitted at the fast data bit rate (0 if no BRS/XL switch).
    int stuffBitsNominal = 0;            ///< Dynamic stuff bits transmitted at the nominal bit rate.
    int stuffBitsData = 0;               ///< Dynamic stuff bits (FD) or fixed stuff bits (XL) transmitted at the data bit rate.
    int fixedStuffBits = 0;              ///< Fixed stuff bits (CAN FD stuff count/CRC, CAN XL data phase).
    simtime_t duration = SIMTIME_ZERO;   ///< Total on-wire frame duration including 3-bit Intermission (IFS).
};

/**
 * On-wire bit sequence of one frame from SOF up to and including the last CRC
 * bit (CAN FD: including the stuff count and the fixed stuff bits; CAN XL:
 * through the data-phase part of DAS).
 *
 * Bits are encoded as 0 = dominant and 1 = recessive.
 */
struct INET_API CanFrameBitstream
{
    std::vector<uint8_t> bits;        ///< On-wire bit sequence (0 = dominant, 1 = recessive).
    int dataPhaseStart = 0;           ///< Index of the first bit sent at the data bit rate (`bits.size()` if no switch).
    int reservedBitIndex = -1;        ///< Bit index of FD `res` or XL `resXL` hard-synchronization edge (-1 if none).
    bool fdRateSwitch = false;        ///< True if CAN FD Bit Rate Switch (BRS) is active.
    int dynamicStuffBits = 0;         ///< Total dynamic stuff bits inserted.
    int dynamicStuffBitsNominal = 0;  ///< Dynamic stuff bits located before `dataPhaseStart`.
    int fixedStuffBits = 0;           ///< Total fixed stuff bits inserted.
    uint32_t crc = 0;                 ///< CRC-15/17/21 (CC/FD) or FCRC-32 (XL) transmitted in the frame.
    uint16_t headerCrc = 0;           ///< CAN XL 13-bit preface CRC (PCRC).
    uint16_t stuffCount = 0;          ///< CAN FD or CAN XL stuff count field (Gray code + parity).
};

/**
 * Result of validating a received CAN on-wire bitstream against protocol rules.
 */
struct INET_API CanFrameValidation
{
    CanErrorType errorType = CAN_ERR_NONE; ///< Detected error type (`CAN_ERR_NONE` if valid).
    int bitIndex = 0;                      ///< Bit index of the first invalid bit or CRC check point.
    bool recessiveResXl = false;           ///< True if CAN XL `resXL` was recessive (form error or protocol exception).
};

/**
 * Receiver sampling outcome including validation result and error/ACK timing
 * offsets relative to the receiver's observation of SOF.
 */
struct INET_API CanSampledReception
{
    CanFrameValidation validation;             ///< Frame validation status and error location.
    simtime_t errorFlagOffset = SIMTIME_ZERO;  ///< Receiver time from SOF to error flag start (if invalid).
    simtime_t ackStartOffset = SIMTIME_ZERO;   ///< Receiver time from SOF to ACK slot start (if valid).
};

/**
 * Bit-timing configuration of a CAN receiver used during waveform sampling.
 */
struct INET_API CanReceiverTiming
{
    bps nominalBitrate;       ///< Configured nominal (arbitration) bit rate.
    bps dataBitrate;          ///< Configured data-phase bit rate (FD or XL).
    int timeQuanta;           ///< Number of time quanta per bit time.
    int phaseSeg2;            ///< Phase Buffer Segment 2 length in time quanta.
    int sjw;                  ///< Synchronization Jump Width in time quanta.
    double fdDataSamplePoint; ///< Fractional CAN FD data-phase sample point in (0, 1).
};

/**
 * Static utility collection implementing ISO 11898-1:2024 CAN bit timing,
 * arbitration ordering, bit stuffing, CRC calculation, bitstream synthesis,
 * and receiver sampling for Classical CAN, CAN FD, and CAN XL.
 */
class INET_API CanBitTiming
{
  private:
    /**
     * Computes the 4-bit CAN FD stuff count field: (dynamic stuff count mod 8)
     * Gray-coded, followed by an even parity bit.
     *
     * @param dynamicStuffBits Number of dynamic stuff bits in the frame.
     * @return 4-bit encoded stuff count value.
     */
    static uint16_t computeFdStuffCount(int dynamicStuffBits);

  public:
    /// 11-bit standard CAN identifier bitmask.
    static constexpr uint32_t CAN_SFF_MASK = 0x000007FFU;

    /**
     * Converts a DLC field value to payload byte length per ISO 11898-1:2024
     * Table 5 and Clause 6.6.12.3.
     *
     * @param format CAN frame format.
     * @param dlc Data Length Code value.
     * @return Payload length in bytes.
     */
    static uint16_t dlcToLength(CanFrameFormat format, uint16_t dlc);

    /**
     * Converts a payload byte length to the corresponding DLC field value.
     *
     * @param format CAN frame format.
     * @param payloadLength Payload length in bytes.
     * @return Encoded DLC value.
     */
    static uint16_t lengthToDlc(CanFrameFormat format, uint16_t payloadLength);

    /**
     * Checks whether a payload byte length is valid for the given CAN format.
     *
     * @param format CAN frame format.
     * @param payloadLength Payload length in bytes.
     * @return True if @p payloadLength is permitted for @p format.
     */
    static bool isValidPayloadLength(CanFrameFormat format, uint16_t payloadLength);

    /**
     * Performs exact on-wire MSB-first CSMA/CR arbitration comparison.
     *
     * @param a First arbitration key.
     * @param b Second arbitration key.
     * @return Negative if @p a wins over @p b (dominant 0 beats recessive 1),
     *         positive if @p b wins, or 0 if identical.
     */
    static int compareArbitrationPriority(const CanArbitrationKey& a, const CanArbitrationKey& b);

    /**
     * Builds the on-wire arbitration bit sequence (MSB-first, 0 = dominant, 1 = recessive).
     *
     * @param key Arbitration key specifying format, ID, and flags.
     * @return Unstuffed arbitration field bits.
     */
    static std::vector<uint8_t> buildArbitrationBits(const CanArbitrationKey& key);

    /**
     * Counts dynamic stuff bits that would be inserted into a raw bit sequence
     * (one complementary bit inserted after 5 consecutive identical bits).
     *
     * @param bits Raw unstuffed bit sequence.
     * @return Number of dynamic stuff bits required.
     */
    static int countDynamicStuffBits(const std::vector<uint8_t>& bits);

    /**
     * Inserts dynamic stuff bits into a raw bit sequence.
     *
     * @param raw Raw unstuffed bit sequence.
     * @param stuffPositions Optional output vector receiving, for each inserted
     *        stuff bit, the index in @p raw after which it was inserted.
     * @return Dynamically stuffed bit sequence.
     */
    static std::vector<uint8_t> applyDynamicStuffing(const std::vector<uint8_t>& raw, std::vector<int> *stuffPositions = nullptr);

    /**
     * Builds the complete on-wire bitstream of a CAN frame from SOF through CRC.
     *
     * @param header Frame header fields.
     * @param payload Frame payload bytes.
     * @param stuffing True to insert dynamic/fixed stuff bits; false to omit stuffing.
     * @return Constructed CanFrameBitstream with metadata and CRCs.
     */
    static CanFrameBitstream buildFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& payload, bool stuffing = true);

    /**
     * Generates a payload whose bits maximize dynamic bit stuffing after the
     * given header's control field.
     *
     * @param header Frame header preceding the payload.
     * @param payloadLength Desired payload length in bytes.
     * @return Payload byte vector inducing worst-case dynamic stuffing.
     */
    static std::vector<uint8_t> makeWorstCaseStuffingPayload(const CanFrameHeader& header, uint16_t payloadLength);

    /**
     * Computes the time offset of the start of a bitstream bit measured from SOF.
     *
     * @param bitstream Frame bitstream describing nominal/data phase boundaries.
     * @param bitIndex Zero-based bit index (may extend into trailer bits past `bits.size()`).
     * @param nominalBitrate Nominal (arbitration) bit rate.
     * @param dataBitrate Data-phase bit rate.
     * @param sampleAlignedBrs True if BRS/CRC-delimiter switching aligns at sample points.
     * @param nominalSamplePoint Nominal sample point fraction in (0, 1).
     * @param fdDataSamplePoint CAN FD data-phase sample point fraction in (0, 1).
     * @return Elapsed simulation time from SOF to the start of @p bitIndex.
     */
    static simtime_t computeBitOffsetTime(const CanFrameBitstream& bitstream, int bitIndex, bps nominalBitrate, bps dataBitrate,
        bool sampleAlignedBrs = false, double nominalSamplePoint = 0.75, double fdDataSamplePoint = 0.75);

    /**
     * Validates an on-wire bitstream against the expected frame format, stuffing,
     * and CRC rules.
     *
     * @param header Expected frame header metadata.
     * @param bits Observed on-wire bit sequence (SOF through CRC/FCP).
     * @return Validation result identifying any detected stuff, form, PCRC, or CRC error.
     */
    static CanFrameValidation validateFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& bits);

    /**
     * Simulates receiver quantum-grid sampling and edge resynchronization on a
     * transmitted frame waveform.
     *
     * @param header Transmitted frame header.
     * @param bitstream Transmitted on-wire bitstream.
     * @param transmitNominalBitrate Transmitter nominal bit rate.
     * @param transmitDataBitrate Transmitter data-phase bit rate.
     * @param transmitNominalSamplePoint Transmitter nominal sample point fraction.
     * @param transmitFdDataSamplePoint Transmitter CAN FD data sample point fraction.
     * @param receiver Receiver bit-timing parameters.
     * @param observer Optional analytical sample observer: sample index, level, correction in quanta, and sample offset from SOF.
     * @return Sampled reception outcome including validation and ACK/error offsets.
     */
    static CanSampledReception sampleFrame(const CanFrameHeader& header, const CanFrameBitstream& bitstream,
        bps transmitNominalBitrate, bps transmitDataBitrate, double transmitNominalSamplePoint,
        double transmitFdDataSamplePoint, const CanReceiverTiming& receiver,
        const std::function<void(int, int, int, simtime_t)>& observer = {});

    /**
     * Computes the 15-bit Classical CAN CRC over an unstuffed bit sequence
     * (ISO 11898-1:2024 Clause 6.6.4.4).
     *
     * @param bits Input bit sequence (SOF through data field).
     * @return 15-bit CRC value.
     */
    static uint16_t computeCrc15(const std::vector<uint8_t>& bits);

    /**
     * Computes the 17-bit CAN FD CRC (frames with <= 16 payload bytes) per
     * ISO 11898-1:2024 Clause 6.6.4.4.
     *
     * @param bits Dynamically stuffed input bit sequence plus stuff count.
     * @return 17-bit CRC value.
     */
    static uint32_t computeCrc17(const std::vector<uint8_t>& bits);

    /**
     * Computes the 21-bit CAN FD CRC (frames with > 16 payload bytes) per
     * ISO 11898-1:2024 Clause 6.6.4.4.
     *
     * @param bits Dynamically stuffed input bit sequence plus stuff count.
     * @return 21-bit CRC value.
     */
    static uint32_t computeCrc21(const std::vector<uint8_t>& bits);

    /**
     * Computes the 13-bit CAN XL preface CRC (PCRC) per ISO 11898-1:2024
     * Clauses 6.6.4.4 and 6.6.12.3.
     *
     * @param bits Input preface bit sequence.
     * @return 13-bit PCRC value.
     */
    static uint16_t computePcrc13(const std::vector<uint8_t>& bits);

    /**
     * Computes the 32-bit CAN XL frame CRC (FCRC) per ISO 11898-1:2024
     * Clauses 6.6.4.4 and 6.6.12.5.
     *
     * @param bits Input CAN XL frame bit sequence.
     * @return 32-bit FCRC value.
     */
    static uint32_t computeFcrc32(const std::vector<uint8_t>& bits);

    /**
     * Parses a stuffing mode configuration string.
     *
     * @param modeStr Mode string (`"exact"`, `"average"`, `"worst-case"`, or `"none"`).
     * @return Parsed CanStuffingMode enumerator.
     */
    static CanStuffingMode parseStuffingMode(const char *modeStr);

    /**
     * Computes exact or analytical CAN frame duration including the 3-bit
     * Intermission (IFS).
     *
     * @param header Frame header fields.
     * @param payload Frame payload bytes.
     * @param nominalBitrate Nominal (arbitration) bit rate.
     * @param fdDataBitrate CAN FD data-phase bit rate.
     * @param xlDataBitrate CAN XL data-phase bit rate.
     * @param stuffingMode Stuffing estimation mode (defaults to `EXACT`).
     * @param sampleAlignedBrs True to apply sample-aligned BRS timing adjustment.
     * @return CanFrameDuration breakdown and total simulation duration.
     */
    static CanFrameDuration computeFrameDuration(
        const CanFrameHeader& header,
        const std::vector<uint8_t>& payload,
        bps nominalBitrate,
        bps fdDataBitrate,
        bps xlDataBitrate,
        CanStuffingMode stuffingMode = CanStuffingMode::EXACT,
        bool sampleAlignedBrs = false);
};

} // namespace can
} // namespace inet

#endif
