//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanBitTiming.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace inet {
namespace can {

namespace {

constexpr uint16_t FD_DLC_TO_LEN[16] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64
};

void appendBitsMsb(std::vector<uint8_t>& out, uint32_t value, int numBits)
{
    for (int i = numBits - 1; i >= 0; --i)
        out.push_back(static_cast<uint8_t>((value >> i) & 1U));
}

void appendBytesMsb(std::vector<uint8_t>& out, const std::vector<uint8_t>& bytes)
{
    for (uint8_t byte : bytes)
        appendBitsMsb(out, byte, 8);
}

uint32_t computeBitwiseCrc(const std::vector<uint8_t>& bits, int width, uint32_t poly, uint32_t init)
{
    const uint32_t mask = (width == 32) ? 0xFFFFFFFFU : ((1U << width) - 1U);
    const uint32_t msb = 1U << (width - 1);
    uint32_t crc = init & mask;
    for (uint8_t bit : bits) {
        bool xorPoly = (((crc & msb) != 0) != ((bit & 1U) != 0));
        crc = (crc << 1) & mask;
        if (xorPoly)
            crc ^= (poly & mask);
    }
    return crc;
}

} // namespace

CanArbitrationKey CanArbitrationKey::fromHeader(const CanFrameHeader& header)
{
    CanArbitrationKey key;
    key.frameFormat = header.getFrameFormat();
    key.canId = header.getCanId();
    key.rtr = header.getRtr();
    return key;
}

CanArbitrationKey CanArbitrationKey::fromTag(const CanTagBase& tag)
{
    CanArbitrationKey key;
    key.frameFormat = tag.getFrameFormat();
    key.canId = tag.getCanId();
    key.rtr = tag.getRtr();
    return key;
}

uint16_t CanBitTiming::dlcToLength(CanFrameFormat format, uint16_t dlc)
{
    switch (format) {
        case CAN_CBFF:
        case CAN_CEFF:
            if (dlc > 15)
                throw cRuntimeError("Invalid Classical CAN DLC %u (expected 0..15)", dlc);
            return dlc <= 8 ? dlc : 8;
        case CAN_FBFF:
        case CAN_FEFF:
            if (dlc > 15)
                throw cRuntimeError("Invalid CAN FD DLC %u (expected 0..15)", dlc);
            return FD_DLC_TO_LEN[dlc];
        case CAN_XL:
            if (dlc > 2047)
                throw cRuntimeError("Invalid CAN XL DLC %u (expected 0..2047)", dlc);
            return static_cast<uint16_t>(dlc + 1);
        default:
            throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(format));
    }
}

uint16_t CanBitTiming::lengthToDlc(CanFrameFormat format, uint16_t payloadLength)
{
    switch (format) {
        case CAN_CBFF:
        case CAN_CEFF:
            if (payloadLength > 8)
                throw cRuntimeError("Invalid Classical CAN payload length %u (max 8)", payloadLength);
            return payloadLength;
        case CAN_FBFF:
        case CAN_FEFF:
            for (uint16_t dlc = 0; dlc < 16; ++dlc) {
                if (FD_DLC_TO_LEN[dlc] == payloadLength)
                    return dlc;
            }
            throw cRuntimeError("Invalid CAN FD payload length %u (not in ISO 11898-1 FD DLC table)", payloadLength);
        case CAN_XL:
            if (payloadLength < 1 || payloadLength > 2048)
                throw cRuntimeError("Invalid CAN XL payload length %u (expected 1..2048)", payloadLength);
            return static_cast<uint16_t>(payloadLength - 1);
        default:
            throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(format));
    }
}

bool CanBitTiming::isValidPayloadLength(CanFrameFormat format, uint16_t payloadLength)
{
    switch (format) {
        case CAN_CBFF:
        case CAN_CEFF:
            return payloadLength <= 8;
        case CAN_FBFF:
        case CAN_FEFF:
            for (uint16_t dlc = 0; dlc < 16; ++dlc) {
                if (FD_DLC_TO_LEN[dlc] == payloadLength)
                    return true;
            }
            return false;
        case CAN_XL:
            return payloadLength >= 1 && payloadLength <= 2048;
        default:
            return false;
    }
}

std::vector<uint8_t> CanBitTiming::buildArbitrationBits(const CanArbitrationKey& key)
{
    // Exact ISO 11898-1:2024 Clause 10.4.2.6 on-wire arbitration bit sequence (MSB-first):
    // Dominant = 0, Recessive = 1.
    std::vector<uint8_t> bits;
    bits.reserve(34);

    switch (key.frameFormat) {
        case CAN_CBFF:
            appendBitsMsb(bits, key.canId & CAN_SFF_MASK, 11); // Base ID [10:0]
            bits.push_back(key.rtr ? 1 : 0);                   // RTR (0=Data, 1=Remote)
            bits.push_back(0);                                 // IDE = 0
            bits.push_back(0);                                 // r0 = 0 (FDF position)
            break;
        case CAN_FBFF:
            appendBitsMsb(bits, key.canId & CAN_SFF_MASK, 11); // Base ID [10:0]
            bits.push_back(0);                                 // RRS = 0
            bits.push_back(0);                                 // IDE = 0
            bits.push_back(1);                                 // FDF = 1
            bits.push_back(0);                                 // res = 0 (XLF position)
            break;
        case CAN_XL:
            appendBitsMsb(bits, key.canId & CAN_SFF_MASK, 11); // Priority ID [10:0]
            bits.push_back(0);                                 // RRS = 0
            bits.push_back(0);                                 // IDE = 0
            bits.push_back(1);                                 // FDF = 1
            bits.push_back(1);                                 // XLF = 1
            break;
        case CAN_CEFF:
            appendBitsMsb(bits, (key.canId >> 18) & CAN_SFF_MASK, 11); // Base ID [28:18]
            bits.push_back(1);                                         // SRR = 1
            bits.push_back(1);                                         // IDE = 1
            appendBitsMsb(bits, key.canId & 0x3FFFFU, 18);             // Ext ID [17:0]
            bits.push_back(key.rtr ? 1 : 0);                           // RTR (0=Data, 1=Remote)
            bits.push_back(0);                                         // r1 = 0 (FDF position)
            break;
        case CAN_FEFF:
            appendBitsMsb(bits, (key.canId >> 18) & CAN_SFF_MASK, 11); // Base ID [28:18]
            bits.push_back(1);                                         // SRR = 1
            bits.push_back(1);                                         // IDE = 1
            appendBitsMsb(bits, key.canId & 0x3FFFFU, 18);             // Ext ID [17:0]
            bits.push_back(0);                                         // RRS = 0
            bits.push_back(1);                                         // FDF = 1
            break;
        default:
            throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(key.frameFormat));
    }

    return bits;
}

int CanBitTiming::compareArbitrationPriority(const CanArbitrationKey& a, const CanArbitrationKey& b)
{
    const auto bitsA = buildArbitrationBits(a);
    const auto bitsB = buildArbitrationBits(b);
    const size_t n = std::min(bitsA.size(), bitsB.size());
    for (size_t i = 0; i < n; ++i) {
        if (bitsA[i] != bitsB[i])
            return bitsA[i] < bitsB[i] ? -1 : 1; // 0 (dominant) wins over 1 (recessive)
    }
    if (bitsA.size() != bitsB.size())
        return bitsA.size() < bitsB.size() ? -1 : 1;
    return 0;
}

int CanBitTiming::countDynamicStuffBits(const std::vector<uint8_t>& bits)
{
    if (bits.empty())
        return 0;
    int stuffBits = 0;
    uint8_t lastBit = bits[0] & 1U;
    int runLen = 1;
    for (size_t i = 1; i < bits.size(); ++i) {
        uint8_t cur = bits[i] & 1U;
        if (cur == lastBit) {
            ++runLen;
            if (runLen == 5) {
                ++stuffBits;
                // Inserted stuff bit is the complement of lastBit and starts a new run of length 1.
                lastBit = static_cast<uint8_t>(1U - lastBit);
                runLen = 1;
            }
        }
        else {
            lastBit = cur;
            runLen = 1;
        }
    }
    return stuffBits;
}

uint16_t CanBitTiming::computeCrc15(const std::vector<uint8_t>& bits)
{
    // Bosch CAN 2.0 Part B Section 3.2.5 / ISO 11898-1: x^15+x^14+x^10+x^8+x^7+x^4+x^3+1
    return static_cast<uint16_t>(computeBitwiseCrc(bits, 15, 0x4599U, 0x0000U));
}

uint32_t CanBitTiming::computeCrc17(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2015/2024 CAN FD (<= 16 B): x^17+x^16+x^14+x^13+x^11+x^6+x^4+x^3+x+1, init 0x10000
    return computeBitwiseCrc(bits, 17, 0x1685BU, 0x10000U);
}

uint32_t CanBitTiming::computeCrc21(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2015/2024 CAN FD (> 16 B): x^21+x^20+x^13+x^11+x^7+x^4+x^3+1, init 0x100000
    return computeBitwiseCrc(bits, 21, 0x102899U, 0x100000U);
}

uint16_t CanBitTiming::computePcrc13(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 CAN XL header PCRC: x^13+x^12+x^11+x^8+x^3+x^2+1
    return static_cast<uint16_t>(computeBitwiseCrc(bits, 13, 0x190DU, 0x0000U));
}

uint32_t CanBitTiming::computeFcrc32(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 CAN XL frame FCRC-32
    return computeBitwiseCrc(bits, 32, 0xF4ACFB13U, 0x00000000U);
}

CanStuffingMode CanBitTiming::parseStuffingMode(const char *modeStr)
{
    if (strcmp(modeStr, "exact") == 0)
        return CanStuffingMode::EXACT;
    if (strcmp(modeStr, "average") == 0)
        return CanStuffingMode::AVERAGE;
    if (strcmp(modeStr, "worst-case") == 0)
        return CanStuffingMode::WORST_CASE;
    if (strcmp(modeStr, "none") == 0)
        return CanStuffingMode::NONE;
    throw cRuntimeError("Invalid CAN stuffingMode '%s' (expected exact|average|worst-case|none)", modeStr);
}

CanFrameDuration CanBitTiming::computeFrameDuration(
    const CanFrameHeader& header,
    const std::vector<uint8_t>& payload,
    bps nominalBitrate,
    bps fdDataBitrate,
    bps xlDataBitrate,
    CanStuffingMode stuffingMode)
{
    if (nominalBitrate <= bps(0))
        throw cRuntimeError("CAN nominalBitrate must be > 0");

    CanFrameDuration res;
    const auto fmt = header.getFrameFormat();
    const uint16_t dataLen = header.getRtr() ? 0 : static_cast<uint16_t>(header.getPayloadLength());
    const double rNom = nominalBitrate.get();

    auto estimateStuff = [stuffingMode](const std::vector<uint8_t>& bits, int rawLen) -> int {
        switch (stuffingMode) {
            case CanStuffingMode::NONE:
                return 0;
            case CanStuffingMode::EXACT:
                return countDynamicStuffBits(bits);
            case CanStuffingMode::WORST_CASE:
                // Worst-case dynamic stuffing: floor((rawLen - 1) / 4)
                return rawLen > 1 ? (rawLen - 1) / 4 : 0;
            case CanStuffingMode::AVERAGE:
                // Empirical random-bitstream average ~ rawLen / 20
                return static_cast<int>(std::lround(rawLen / 20.0));
            default:
                return 0;
        }
    };

    if (fmt == CAN_CBFF || fmt == CAN_CEFF) {
        // Bosch CAN 2.0 Part B / ISO 11898-1:
        // CBFF: 47 base bits + 8*L + dynamic stuff bits
        // CEFF: 67 base bits + 8*L + dynamic stuff bits
        const int baseBits = (fmt == CAN_CBFF) ? 47 : 67;
        const int stuffedRegionLen = (fmt == CAN_CBFF ? 34 : 54) + 8 * dataLen; // SOF..CRC
        std::vector<uint8_t> bits;
        if (stuffingMode == CanStuffingMode::EXACT) {
            bits.reserve(stuffedRegionLen);
            bits.push_back(0); // SOF
            auto arb = buildArbitrationBits(CanArbitrationKey::fromHeader(header));
            bits.insert(bits.end(), arb.begin(), arb.end());
            if (fmt == CAN_CEFF)
                bits.push_back(0); // r0
            appendBitsMsb(bits, header.getDlc() & 0xFU, 4);
            if (!header.getRtr())
                appendBytesMsb(bits, payload);
            uint16_t crc = computeCrc15(bits);
            appendBitsMsb(bits, crc, 15);
        }
        res.stuffBitsNominal = estimateStuff(bits, stuffedRegionLen);
        res.nominalBits = baseBits + 8 * dataLen + res.stuffBitsNominal;
        res.dataBits = 0;
        res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
        return res;
    }

    if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
        // ISO 11898-1:2024 CAN FD:
        // Nominal bits (BRS=1): 30 (FBFF: 17 before BRS + 13 after CRC) or 49 (FEFF: 36 + 13) + N_stuff_arb
        // Data bits: ESI(1) + DLC(4) + 8*L + StuffCount(4) + CRC(17 or 21) + fixed stuff bits (6 or 7) + N_stuff_data
        const int nomFixed = (fmt == CAN_FBFF) ? 30 : 49;
        const int arbRawLen = (fmt == CAN_FBFF) ? 17 : 36;
        const int crcBits = (dataLen <= 16) ? 17 : 21;
        const int fixedStuffBits = 1 + (4 + crcBits) / 4; // 6 for CRC-17, 7 for CRC-21
        const int dataStuffedRegionLen = 1 + 4 + 8 * dataLen; // ESI + DLC + Data

        std::vector<uint8_t> arbBits;
        std::vector<uint8_t> dataBits;
        if (stuffingMode == CanStuffingMode::EXACT) {
            arbBits.reserve(arbRawLen);
            arbBits.push_back(0); // SOF
            auto arb = buildArbitrationBits(CanArbitrationKey::fromHeader(header));
            arbBits.insert(arbBits.end(), arb.begin(), arb.end());
            arbBits.push_back(header.getBrs() ? 1 : 0); // BRS

            dataBits.reserve(dataStuffedRegionLen);
            dataBits.push_back(header.getEsi() ? 1 : 0);
            appendBitsMsb(dataBits, header.getDlc() & 0xFU, 4);
            appendBytesMsb(dataBits, payload);
        }

        res.stuffBitsNominal = estimateStuff(arbBits, arbRawLen);
        res.stuffBitsData = estimateStuff(dataBits, dataStuffedRegionLen);
        const int totalNomBits = nomFixed + res.stuffBitsNominal;
        const int totalDataBits = 1 + 4 + 8 * dataLen + 4 + crcBits + fixedStuffBits + res.stuffBitsData;

        if (header.getBrs()) {
            if (fdDataBitrate <= bps(0))
                throw cRuntimeError("CAN FD fdDataBitrate must be > 0 when BRS=1");
            res.nominalBits = totalNomBits;
            res.dataBits = totalDataBits;
            res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom +
                                   static_cast<double>(res.dataBits) / fdDataBitrate.get());
        }
        else {
            res.nominalBits = totalNomBits + totalDataBits;
            res.dataBits = 0;
            res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
        }
        return res;
    }

    if (fmt == CAN_XL) {
        if (xlDataBitrate <= bps(0))
            throw cRuntimeError("CAN XL xlDataBitrate must be > 0");
        // ISO 11898-1:2024 CAN XL:
        // Nominal bits: 18 (SOF..ADH) + N_stuff_arb + 14 (DAS nominal + ACK + EOF + IFS)
        // Data bits: 117 + 8*L raw bits + floor((117 + 8*L) / 10) fixed stuff bits (no dynamic stuffing in XL data phase)
        const int arbRawLen = 18;
        std::vector<uint8_t> arbBits;
        if (stuffingMode == CanStuffingMode::EXACT) {
            arbBits.reserve(arbRawLen);
            arbBits.push_back(0); // SOF
            auto arb = buildArbitrationBits(CanArbitrationKey::fromHeader(header));
            arbBits.insert(arbBits.end(), arb.begin(), arb.end());
            arbBits.push_back(0); // resXL
            arbBits.push_back(1); // ADH
        }
        res.stuffBitsNominal = estimateStuff(arbBits, arbRawLen);
        res.nominalBits = 18 + 14 + res.stuffBitsNominal;

        const int xlRawBits = 117 + 8 * dataLen;
        res.stuffBitsData = xlRawBits / 10; // fixed stuff bit every 10 bits
        res.dataBits = xlRawBits + res.stuffBitsData;
        res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom +
                               static_cast<double>(res.dataBits) / xlDataBitrate.get());
        return res;
    }

    throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
}

} // namespace can
} // namespace inet
