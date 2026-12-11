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

CanArbitrationKey CanArbitrationKey::fromTag(const CanTag& tag)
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
            throw cRuntimeError("Invalid CAN FD payload length %u (not in ISO 11898-1:2024 Table 5)", payloadLength);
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
    // Exact ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5 on-wire arbitration bit sequence (MSB-first):
    // Dominant = 0, Recessive = 1.
    std::vector<uint8_t> bits;
    bits.reserve(35);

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
            bits.push_back(0);                                         // res = 0 (XLF position)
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
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.10.5 specify CRC-15 for Classical CAN.
    return static_cast<uint16_t>(computeBitwiseCrc(bits, 15, 0x4599U, 0x0000U));
}

uint32_t CanBitTiming::computeCrc17(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.11.5 (<= 16 B): x^17+x^16+x^14+x^13+x^11+x^6+x^4+x^3+x+1, init 0x10000
    return computeBitwiseCrc(bits, 17, 0x1685BU, 0x10000U);
}

uint32_t CanBitTiming::computeCrc21(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.11.5 (> 16 B): x^21+x^20+x^13+x^11+x^7+x^4+x^3+1, init 0x100000
    return computeBitwiseCrc(bits, 21, 0x102899U, 0x100000U);
}

uint16_t CanBitTiming::computePcrc13(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.12.3 specify the CAN XL preface CRC.
    // This model uses a zero seed. Clause 6.6.4.4 specifies 0x0001.
    return static_cast<uint16_t>(computeBitwiseCrc(bits, 13, 0x19E7U, 0x0000U));
}

uint32_t CanBitTiming::computeFcrc32(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.12.5 specify the CAN XL frame CRC.
    // This model uses a zero seed. Clause 6.6.4.4 specifies 0x00000001.
    return computeBitwiseCrc(bits, 32, 0xF4ACFB13U, 0x00000000U);
}

std::vector<uint8_t> CanBitTiming::applyDynamicStuffing(const std::vector<uint8_t>& raw, std::vector<int> *stuffPositions)
{
    std::vector<uint8_t> out;
    out.reserve(raw.size() + raw.size() / 4 + 1);
    if (stuffPositions != nullptr)
        stuffPositions->clear();
    uint8_t lastBit = 2;
    int runLen = 0;
    for (size_t i = 0; i < raw.size(); ++i) {
        uint8_t cur = raw[i] & 1U;
        out.push_back(cur);
        if (cur == lastBit)
            ++runLen;
        else {
            lastBit = cur;
            runLen = 1;
        }
        if (runLen == 5) {
            uint8_t stuff = static_cast<uint8_t>(1U - lastBit);
            out.push_back(stuff);
            if (stuffPositions != nullptr)
                stuffPositions->push_back(static_cast<int>(i));
            lastBit = stuff;
            runLen = 1;
        }
    }
    return out;
}

uint16_t CanBitTiming::computeFdStuffCount(int dynamicStuffBits)
{
    static constexpr uint8_t GRAY[8] = { 0, 1, 3, 2, 6, 7, 5, 4 };
    uint8_t gray = GRAY[dynamicStuffBits & 7];
    uint8_t ones = (gray & 1U) + ((gray >> 1) & 1U) + ((gray >> 2) & 1U);
    uint8_t parity = ones & 1U; // even parity over the 4-bit field
    return static_cast<uint16_t>((gray << 1) | parity);
}

namespace {

// Bits from SOF up to (excluding) the data field, without stuff bits.
std::vector<uint8_t> buildRawControlPrefix(const CanFrameHeader& header)
{
    std::vector<uint8_t> bits;
    const auto fmt = header.getFrameFormat();
    bits.push_back(0); // SOF
    auto arb = CanBitTiming::buildArbitrationBits(CanArbitrationKey::fromHeader(header));
    bits.insert(bits.end(), arb.begin(), arb.end());
    if (fmt == CAN_CBFF || fmt == CAN_CEFF) {
        if (fmt == CAN_CEFF)
            bits.push_back(0); // r0
        appendBitsMsb(bits, header.getDlc() & 0xFU, 4);
    }
    else if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
        bits.push_back(header.getBrs() ? 1 : 0);
        bits.push_back(header.getEsi() ? 1 : 0);
        appendBitsMsb(bits, header.getDlc() & 0xFU, 4);
    }
    else if (fmt == CAN_XL) {
        bits.push_back(0); // resXL
        bits.push_back(1); // ADH
    }
    return bits;
}

void appendFixedStuffed(std::vector<uint8_t>& out, const std::vector<uint8_t>& raw, int period, bool leadingStuffBit, int& fixedStuffBits)
{
    if (leadingStuffBit) {
        out.push_back(static_cast<uint8_t>(1U - out.back()));
        ++fixedStuffBits;
    }
    for (size_t i = 0; i < raw.size(); ++i) {
        out.push_back(raw[i] & 1U);
        if ((i + 1) % period == 0) {
            out.push_back(static_cast<uint8_t>(1U - (raw[i] & 1U)));
            ++fixedStuffBits;
        }
    }
}

} // namespace

CanFrameBitstream CanBitTiming::buildFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& payload, bool stuffing)
{
    CanFrameBitstream res;
    const auto fmt = header.getFrameFormat();
    std::vector<uint8_t> raw = buildRawControlPrefix(header);
    const bool hasData = !header.getRtr();
    const uint16_t dataLen = hasData ? static_cast<uint16_t>(header.getPayloadLength()) : 0;
    std::vector<uint8_t> normalizedPayload;
    if (hasData && dataLen > 0) {
        normalizedPayload = payload;
        normalizedPayload.resize(dataLen, 0);
    }

    if (fmt == CAN_CBFF || fmt == CAN_CEFF) {
        // ISO 11898-1:2024 Clauses 6.6.10.5 and 6.6.13.2: CRC-15 covers SOF through data.
        // Dynamic stuffing covers that region and the CRC sequence.
        if (hasData)
            appendBytesMsb(raw, normalizedPayload);
        res.crc = computeCrc15(raw);
        appendBitsMsb(raw, res.crc, 15);
        std::vector<int> positions;
        res.bits = stuffing ? applyDynamicStuffing(raw, &positions) : raw;
        res.dynamicStuffBits = res.dynamicStuffBitsNominal = static_cast<int>(positions.size());
        res.dataPhaseStart = static_cast<int>(res.bits.size());
        return res;
    }

    if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
        // ISO 11898-1:2024 Clauses 6.6.11.5 and 6.6.13: dynamic stuffing continues across BRS up to the end
        // of the data field. CRC-17/21 covers the dynamically stuffed SOF..data bits and the
        // stuff count; fixed stuff bits precede the stuff count and follow every 4 bits.
        const int brsRawIndex = (fmt == CAN_FBFF) ? 16 : 35;
        appendBytesMsb(raw, normalizedPayload);
        std::vector<int> positions;
        res.bits = stuffing ? applyDynamicStuffing(raw, &positions) : raw;
        res.dynamicStuffBits = static_cast<int>(positions.size());
        for (int pos : positions)
            if (pos < brsRawIndex)
                ++res.dynamicStuffBitsNominal;
        const int brsIndex = brsRawIndex + res.dynamicStuffBitsNominal;
        res.stuffCount = computeFdStuffCount(res.dynamicStuffBits);
        std::vector<uint8_t> crcInput = res.bits;
        appendBitsMsb(crcInput, res.stuffCount, 4);
        const bool crc21 = header.getPayloadLength() > 16;
        res.crc = crc21 ? computeCrc21(crcInput) : computeCrc17(crcInput);
        std::vector<uint8_t> tail;
        appendBitsMsb(tail, res.stuffCount, 4);
        appendBitsMsb(tail, res.crc, crc21 ? 21 : 17);
        appendFixedStuffed(res.bits, tail, 4, true, res.fixedStuffBits);
        res.dataPhaseStart = header.getBrs() ? brsIndex + 1 : static_cast<int>(res.bits.size());
        if (!header.getBrs())
            res.dynamicStuffBitsNominal = res.dynamicStuffBits;
        return res;
    }

    if (fmt == CAN_XL) {
        // Arbitration phase (SOF..ADH) with dynamic stuffing, then the data phase with a fixed
        // stuff bit after every 10 bits. The data phase holds 117 + 8 * L raw bits:
        // DH1 DH2 DL1, SDT(8), SEC, DLC(11), SBC(3), PCRC(13), VCID(8), AF(32), data,
        // FCRC(32), FCP(4), DAH, AH1.
        std::vector<int> positions;
        res.bits = stuffing ? applyDynamicStuffing(raw, &positions) : raw;
        res.dynamicStuffBits = res.dynamicStuffBitsNominal = static_cast<int>(positions.size());
        res.dataPhaseStart = static_cast<int>(res.bits.size());
        std::vector<uint8_t> data = { 1, 1, 0 }; // DH1, DH2, DL1
        appendBitsMsb(data, header.getSdt(), 8);
        data.push_back(header.getSec() ? 1 : 0);
        appendBitsMsb(data, header.getDlc() & 0x7FFU, 11);
        uint8_t sbcGray = static_cast<uint8_t>((res.dynamicStuffBits & 3) ^ ((res.dynamicStuffBits & 3) >> 1));
        appendBitsMsb(data, sbcGray, 2);
        data.push_back(static_cast<uint8_t>(((sbcGray & 1U) + ((sbcGray >> 1) & 1U)) & 1U));
        std::vector<uint8_t> pcrcInput = raw;
        pcrcInput.insert(pcrcInput.end(), data.begin(), data.end());
        uint16_t pcrc = computePcrc13(pcrcInput);
        appendBitsMsb(data, pcrc, 13);
        appendBitsMsb(data, header.getVcid(), 8);
        appendBitsMsb(data, header.getAf(), 32);
        appendBytesMsb(data, normalizedPayload);
        std::vector<uint8_t> fcrcInput = res.bits;
        fcrcInput.insert(fcrcInput.end(), data.begin(), data.end());
        res.crc = computeFcrc32(fcrcInput);
        appendBitsMsb(data, res.crc, 32);
        appendBitsMsb(data, 0xC, 4); // FCP = 1100
        data.push_back(1);            // DAH
        data.push_back(1);            // AH1
        appendFixedStuffed(res.bits, data, 10, false, res.fixedStuffBits);
        return res;
    }

    throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
}

std::vector<uint8_t> CanBitTiming::makeWorstCaseStuffingPayload(const CanFrameHeader& header, uint16_t payloadLength)
{
    std::vector<uint8_t> payload(payloadLength, 0);
    if (header.getFrameFormat() == CAN_XL)
        return payload; // the CAN XL data phase uses fixed stuffing only
    auto prefix = buildRawControlPrefix(header);
    uint8_t lastBit = 2;
    int runLen = 0;
    auto feed = [&](uint8_t bit) {
        if (bit == lastBit)
            ++runLen;
        else {
            lastBit = bit;
            runLen = 1;
        }
        if (runLen == 5) {
            lastBit = static_cast<uint8_t>(1U - lastBit);
            runLen = 1;
        }
    };
    for (uint8_t bit : prefix)
        feed(bit);
    // Extending the current run makes every stuff bit start a run that is closed by 4 data bits.
    for (uint16_t i = 0; i < payloadLength; ++i) {
        uint8_t byte = 0;
        for (int b = 0; b < 8; ++b) {
            uint8_t bit = lastBit & 1U;
            byte = static_cast<uint8_t>((byte << 1) | bit);
            feed(bit);
        }
        payload[i] = byte;
    }
    return payload;
}

simtime_t CanBitTiming::computeBitOffsetTime(const CanFrameBitstream& bitstream, int bitIndex, bps nominalBitrate, bps dataBitrate)
{
    if (nominalBitrate <= bps(0))
        throw cRuntimeError("CAN nominalBitrate must be > 0");
    if (bitIndex < 0)
        throw cRuntimeError("CAN bitIndex must be >= 0 (got %d)", bitIndex);
    const int size = static_cast<int>(bitstream.bits.size());
    const int dps = std::min(bitstream.dataPhaseStart, size);
    if (dps < size && dataBitrate <= bps(0))
        throw cRuntimeError("CAN dataBitrate must be > 0");
    const double tNom = 1.0 / nominalBitrate.get();
    const double tData = dps < size ? 1.0 / dataBitrate.get() : tNom;
    double t = 0;
    if (bitIndex <= dps)
        t = bitIndex * tNom;
    else if (bitIndex <= size)
        t = dps * tNom + (bitIndex - dps) * tData;
    else
        t = dps * tNom + (size - dps) * tData + (bitIndex - size) * tNom;
    return SimTime(t);
}

CanStuffingMode CanBitTiming::parseStuffingMode(const char *modeStr)
{
    if (modeStr == nullptr)
        throw cRuntimeError("Invalid CAN stuffingMode '(null)' (expected exact|average|worst-case|none)");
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
    CanStuffingMode stuffingMode,
    bool sampleAlignedBrs)
{
    if (nominalBitrate <= bps(0))
        throw cRuntimeError("CAN nominalBitrate must be > 0");

    CanFrameDuration res;
    const auto fmt = header.getFrameFormat();
    const uint16_t dataLen = header.getRtr() ? 0 : static_cast<uint16_t>(header.getPayloadLength());
    const double rNom = nominalBitrate.get();

    auto estimateStuff = [stuffingMode](int rawLen) -> int {
        switch (stuffingMode) {
            case CanStuffingMode::NONE:
                return 0;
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

    std::vector<uint8_t> normalizedPayload;
    if (!header.getRtr() && dataLen > 0) {
        normalizedPayload = payload;
        normalizedPayload.resize(dataLen, 0);
    }

    if (stuffingMode == CanStuffingMode::EXACT) {
        auto bs = buildFrameBitstream(header, normalizedPayload, true);
        res.fixedStuffBits = bs.fixedStuffBits;
        if (fmt == CAN_CBFF || fmt == CAN_CEFF) {
            // 13 trailer nominal bits: CRC Del (1) + ACK Slot (1) + ACK Del (1) + EOF (7) + IFS (3)
            res.stuffBitsNominal = bs.dynamicStuffBitsNominal;
            res.nominalBits = static_cast<int>(bs.bits.size()) + 13;
            res.dataBits = 0;
            res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
            return res;
        }
        if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
            // 13 trailer nominal bits: CRC Del (1) + ACK Slot (1) + ACK Del (1) + EOF (7) + IFS (3)
            res.stuffBitsNominal = bs.dynamicStuffBitsNominal;
            res.stuffBitsData = bs.dynamicStuffBits - bs.dynamicStuffBitsNominal;
            if (header.getBrs()) {
                if (fdDataBitrate <= bps(0))
                    throw cRuntimeError("CAN FD fdDataBitrate must be > 0 when BRS=1");
                res.nominalBits = bs.dataPhaseStart + 13;
                res.dataBits = static_cast<int>(bs.bits.size()) - bs.dataPhaseStart;
                double dur = static_cast<double>(res.nominalBits) / rNom +
                             static_cast<double>(res.dataBits) / fdDataBitrate.get();
                if (sampleAlignedBrs) {
                    // BRS bit switches at sample point (~80% of bit); remaining 20% runs at data bitrate
                    dur -= 0.2 * (1.0 / rNom - 1.0 / fdDataBitrate.get());
                }
                res.duration = SimTime(dur);
            }
            else {
                res.nominalBits = static_cast<int>(bs.bits.size()) + 13;
                res.dataBits = 0;
                res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
            }
            return res;
        }
        if (fmt == CAN_XL) {
            if (xlDataBitrate <= bps(0))
                throw cRuntimeError("CAN XL xlDataBitrate must be > 0");
            // 14 trailer nominal bits: DAS nominal (AH2 + AL1) + ACK (2) + EOF (7) + IFS (3)
            res.stuffBitsNominal = bs.dynamicStuffBitsNominal;
            res.stuffBitsData = bs.fixedStuffBits;
            res.nominalBits = bs.dataPhaseStart + 14;
            res.dataBits = static_cast<int>(bs.bits.size()) - bs.dataPhaseStart;
            double dur = static_cast<double>(res.nominalBits) / rNom +
                         static_cast<double>(res.dataBits) / xlDataBitrate.get();
            if (sampleAlignedBrs) {
                dur -= 0.2 * (1.0 / rNom - 1.0 / xlDataBitrate.get());
            }
            res.duration = SimTime(dur);
            return res;
        }
        throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
    }

    if (fmt == CAN_CBFF || fmt == CAN_CEFF) {
        // Model bit counts based on ISO 11898-1:2024 Clauses 6.6.7, 6.6.10, and 6.6.13:
        // CBFF: 47 base bits + 8*L + dynamic stuff bits
        // CEFF: 67 base bits + 8*L + dynamic stuff bits
        const int baseBits = (fmt == CAN_CBFF) ? 47 : 67;
        const int stuffedRegionLen = (fmt == CAN_CBFF ? 34 : 54) + 8 * dataLen; // SOF..CRC
        res.stuffBitsNominal = estimateStuff(stuffedRegionLen);
        res.nominalBits = baseBits + 8 * dataLen + res.stuffBitsNominal;
        res.dataBits = 0;
        res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
        return res;
    }

    if (fmt == CAN_FBFF || fmt == CAN_FEFF) {
        // Model CAN FD timing based on ISO 11898-1:2024 Clauses 6.6.7, 6.6.11, 6.6.13, and 7.3.2:
        // Nominal bits (BRS=1): 30 (FBFF: 17 before BRS + 13 after CRC) or 49 (FEFF: 36 + 13) + N_stuff_arb
        // Data bits: ESI(1) + DLC(4) + 8*L + StuffCount(4) + CRC(17 or 21) + fixed stuff bits (6 or 7) + N_stuff_data
        const int nomFixed = (fmt == CAN_FBFF) ? 30 : 49;
        const int arbRawLen = (fmt == CAN_FBFF) ? 17 : 36;
        const int crcBits = (dataLen <= 16) ? 17 : 21;
        const int fixedStuffBits = 1 + (4 + crcBits) / 4; // 6 for CRC-17, 7 for CRC-21
        const int dataStuffedRegionLen = 1 + 4 + 8 * dataLen; // ESI + DLC + Data

        res.fixedStuffBits = fixedStuffBits;
        res.stuffBitsNominal = estimateStuff(arbRawLen);
        res.stuffBitsData = estimateStuff(dataStuffedRegionLen);
        const int totalNomBits = nomFixed + res.stuffBitsNominal;
        const int totalDataBits = 1 + 4 + 8 * dataLen + 4 + crcBits + fixedStuffBits + res.stuffBitsData;

        if (header.getBrs()) {
            if (fdDataBitrate <= bps(0))
                throw cRuntimeError("CAN FD fdDataBitrate must be > 0 when BRS=1");
            res.nominalBits = totalNomBits;
            res.dataBits = totalDataBits;
            double dur = static_cast<double>(res.nominalBits) / rNom +
                         static_cast<double>(res.dataBits) / fdDataBitrate.get();
            if (sampleAlignedBrs)
                dur -= 0.2 * (1.0 / rNom - 1.0 / fdDataBitrate.get());
            res.duration = SimTime(dur);
        }
        else {
            res.stuffBitsNominal += res.stuffBitsData;
            res.stuffBitsData = 0;
            res.nominalBits = totalNomBits + totalDataBits;
            res.dataBits = 0;
            res.duration = SimTime(static_cast<double>(res.nominalBits) / rNom);
        }
        return res;
    }

    if (fmt == CAN_XL) {
        if (xlDataBitrate <= bps(0))
            throw cRuntimeError("CAN XL xlDataBitrate must be > 0");
        // Model CAN XL timing based on ISO 11898-1:2024 Clauses 6.6.7, 6.6.12, 6.6.13, and 7.3.2:
        // Nominal bits: 18 (SOF..ADH) + N_stuff_arb + 14 (DAS nominal + ACK + EOF + IFS)
        // Data bits: 117 + 8*L raw bits + floor((117 + 8*L) / 10) fixed stuff bits (no dynamic stuffing in XL data phase)
        const int arbRawLen = 18;
        res.stuffBitsNominal = estimateStuff(arbRawLen);
        res.nominalBits = 18 + 14 + res.stuffBitsNominal;

        const int xlRawBits = 117 + 8 * dataLen;
        res.fixedStuffBits = xlRawBits / 10; // fixed stuff bit every 10 bits
        res.stuffBitsData = res.fixedStuffBits;
        res.dataBits = xlRawBits + res.fixedStuffBits;
        double dur = static_cast<double>(res.nominalBits) / rNom +
                     static_cast<double>(res.dataBits) / xlDataBitrate.get();
        if (sampleAlignedBrs)
            dur -= 0.2 * (1.0 / rNom - 1.0 / xlDataBitrate.get());
        res.duration = SimTime(dur);
        return res;
    }

    throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
}

} // namespace can
} // namespace inet
