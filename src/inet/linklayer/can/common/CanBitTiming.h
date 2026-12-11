//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANBITTIMING_H
#define __INET_CANBITTIMING_H

#include <cstdint>
#include <vector>

#include "inet/common/INETDefs.h"
#include "inet/common/Units.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"

namespace inet {
namespace can {

using namespace units::values;

enum class CanStuffingMode {
    EXACT,
    AVERAGE,
    WORST_CASE,
    NONE
};

/**
 * Canonical arbitration key extracted from CanReq or CanFrameHeader for
 * ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5 on-wire CSMA/CR priority comparison.
 */
struct INET_API CanArbitrationKey
{
    CanFrameFormat frameFormat = CAN_CBFF;
    uint32_t canId = 0;
    bool rtr = false;
    bool rrs = false;

    static CanArbitrationKey fromHeader(const CanFrameHeader& header);
    static CanArbitrationKey fromTag(const CanTag& tag);
};

/**
 * Breakdown of a CAN frame's nominal-phase and data-phase bit counts and
 * resulting simulation duration.
 */
struct INET_API CanFrameDuration
{
    int nominalBits = 0;
    int dataBits = 0;
    int stuffBitsNominal = 0; // dynamic stuff bits transmitted at the nominal bit rate
    int stuffBitsData = 0;    // dynamic stuff bits transmitted at the data bit rate (CAN FD with BRS)
    int fixedStuffBits = 0;   // fixed stuff bits (CAN FD stuff count/CRC, CAN XL data phase)
    simtime_t duration = SIMTIME_ZERO;
};

/**
 * On-wire bit sequence of one frame from SOF up to and including the last CRC
 * bit (CAN FD: including the stuff count and the fixed stuff bits; CAN XL:
 * through the data-phase part of DAS). Bits are 0 = dominant, 1 = recessive.
 */
struct INET_API CanFrameBitstream
{
    std::vector<uint8_t> bits;
    int dataPhaseStart = 0;    // index of the first bit sent at the data bit rate; == bits.size() without bit rate switch
    int reservedBitIndex = -1; // FD res or XL resXL hard synchronization edge
    bool fdRateSwitch = false;
    int dynamicStuffBits = 0;  // total dynamic stuff bits inserted
    int dynamicStuffBitsNominal = 0; // dynamic stuff bits located before dataPhaseStart
    int fixedStuffBits = 0;    // total fixed stuff bits inserted
    uint32_t crc = 0;          // CRC-15/17/21 (CC/FD) or FCRC-32 (XL) transmitted in the frame
    uint16_t headerCrc = 0;    // CAN XL PCRC
    uint16_t stuffCount = 0;   // CAN FD or XL stuff count (Gray code + parity)
};

struct INET_API CanFrameValidation
{
    CanErrorType errorType = CAN_ERR_NONE;
    int bitIndex = 0; // first invalid bit or bit at which CRC checking becomes possible
    bool recessiveResXl = false; // receiver configuration selects form error or protocol exception
};

struct INET_API CanSampledReception
{
    CanFrameValidation validation;
    simtime_t errorFlagOffset = SIMTIME_ZERO; // receiver time since its observation of SOF
    simtime_t ackStartOffset = SIMTIME_ZERO; // receiver time since its observation of SOF
};

struct INET_API CanReceiverTiming
{
    bps nominalBitrate;
    bps dataBitrate;
    int timeQuanta;
    int phaseSeg2;
    int sjw;
    double fdDataSamplePoint;
};

class INET_API CanBitTiming
{
  private:
    // CAN FD stuff count field: (dynamic stuff count mod 8) Gray coded, followed by an even parity bit.
    static uint16_t computeFdStuffCount(int dynamicStuffBits);

  public:
    // 11-bit standard CAN identifier mask
    static constexpr uint32_t CAN_SFF_MASK = 0x000007FFU;

    // DLC <-> payload length helpers (ISO 11898-1:2024 Table 5 and Clause 6.6.12.3)
    static uint16_t dlcToLength(CanFrameFormat format, uint16_t dlc);
    static uint16_t lengthToDlc(CanFrameFormat format, uint16_t payloadLength);
    static bool isValidPayloadLength(CanFrameFormat format, uint16_t payloadLength);

    // Exact on-wire MSB-first CSMA/CR arbitration comparison.
    // Returns < 0 if a wins over b (dominant 0 beats recessive 1), > 0 if b wins, 0 if identical.
    static int compareArbitrationPriority(const CanArbitrationKey& a, const CanArbitrationKey& b);

    // Build on-wire arbitration bit sequence (MSB-first, 0 = dominant, 1 = recessive).
    static std::vector<uint8_t> buildArbitrationBits(const CanArbitrationKey& key);

    // Count dynamic stuff bits (1 stuff bit inserted after 5 consecutive identical bits).
    static int countDynamicStuffBits(const std::vector<uint8_t>& bits);

    // Insert dynamic stuff bits. The optional positions output receives, for each inserted
    // stuff bit, the index of the raw bit after which it was inserted.
    static std::vector<uint8_t> applyDynamicStuffing(const std::vector<uint8_t>& raw, std::vector<int> *stuffPositions = nullptr);

    // Build the on-wire bitstream of a frame. Without stuffing, no stuff bits are inserted.
    static CanFrameBitstream buildFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& payload, bool stuffing = true);

    // Payload whose bits maximize dynamic stuffing after the given header's control field.
    static std::vector<uint8_t> makeWorstCaseStuffingPayload(const CanFrameHeader& header, uint16_t payloadLength);

    // Time offset of the start of the given bitstream bit, measured from the start of SOF.
    static simtime_t computeBitOffsetTime(const CanFrameBitstream& bitstream, int bitIndex, bps nominalBitrate, bps dataBitrate,
        bool sampleAlignedBrs = false, double nominalSamplePoint = 0.75, double fdDataSamplePoint = 0.75);
    static CanFrameValidation validateFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& bits);
    static CanSampledReception sampleFrame(const CanFrameHeader& header, const CanFrameBitstream& bitstream,
        bps transmitNominalBitrate, bps transmitDataBitrate, double transmitNominalSamplePoint,
        double transmitFdDataSamplePoint, const CanReceiverTiming& receiver);

    // CRC polynomials from ISO 11898-1:2024 Clause 6.6.4.4.
    static uint16_t computeCrc15(const std::vector<uint8_t>& bits);
    static uint32_t computeCrc17(const std::vector<uint8_t>& bits);
    static uint32_t computeCrc21(const std::vector<uint8_t>& bits);
    static uint16_t computePcrc13(const std::vector<uint8_t>& bits);
    static uint32_t computeFcrc32(const std::vector<uint8_t>& bits);

    // Parse stuffing mode string ("exact", "average", "worst-case", "none").
    static CanStuffingMode parseStuffingMode(const char *modeStr);

    // Compute exact/analytical frame duration including 3-bit Intermission (IFS).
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
