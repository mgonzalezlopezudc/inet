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
    key.rrs = header.getRrs();
    return key;
}

CanArbitrationKey CanArbitrationKey::fromTag(const CanTag& tag)
{
    CanArbitrationKey key;
    key.frameFormat = tag.getFrameFormat();
    key.canId = tag.getCanId();
    key.rtr = tag.getRtr();
    key.rrs = tag.getRrs();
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
            bits.push_back(key.rrs ? 1 : 0);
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
    return static_cast<uint16_t>(computeBitwiseCrc(bits, 13, 0x19E7U, 0x0001U));
}

uint32_t CanBitTiming::computeFcrc32(const std::vector<uint8_t>& bits)
{
    // ISO 11898-1:2024 Clauses 6.6.4.4 and 6.6.12.5 specify the CAN XL frame CRC.
    return computeBitwiseCrc(bits, 32, 0xF4ACFB13U, 0x00000001U);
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
        // A terminal run of five uses the leading fixed CRC stuff bit.
        if (!positions.empty() && positions.back() == static_cast<int>(raw.size()) - 1) {
            positions.pop_back();
            res.bits.pop_back();
        }
        res.dynamicStuffBits = static_cast<int>(positions.size());
        for (int pos : positions)
            if (pos < brsRawIndex)
                ++res.dynamicStuffBitsNominal;
        const int brsIndex = brsRawIndex + res.dynamicStuffBitsNominal;
        const int resRawIndex = brsRawIndex - 1;
        res.reservedBitIndex = resRawIndex + std::count_if(positions.begin(), positions.end(),
            [resRawIndex](int pos) { return pos < resRawIndex; });
        res.stuffCount = computeFdStuffCount(res.dynamicStuffBits);
        std::vector<uint8_t> crcInput = res.bits;
        appendBitsMsb(crcInput, res.stuffCount, 4);
        const bool crc21 = header.getPayloadLength() > 16;
        res.crc = crc21 ? computeCrc21(crcInput) : computeCrc17(crcInput);
        std::vector<uint8_t> tail;
        appendBitsMsb(tail, res.stuffCount, 4);
        appendBitsMsb(tail, res.crc, crc21 ? 21 : 17);
        appendFixedStuffed(res.bits, tail, 4, true, res.fixedStuffBits);
        res.fdRateSwitch = header.getBrs();
        res.dataPhaseStart = header.getBrs() ? brsIndex + 1 : static_cast<int>(res.bits.size());
        if (!header.getBrs())
            res.dynamicStuffBitsNominal = res.dynamicStuffBits;
        return res;
    }

    if (fmt == CAN_XL) {
        // Dynamic stuffing ends in the arbitration field. Both CRCs cover ID and RRS;
        // only PCRC also covers the dynamic stuff bits, in their transmitted order.
        const auto arbitrationEnd = raw.size() - 2; // resXL and ADH follow XLF
        std::vector<uint8_t> arbitration(raw.begin(), raw.begin() + arbitrationEnd);
        std::vector<int> positions;
        res.bits = stuffing ? applyDynamicStuffing(arbitration, &positions) : arbitration;
        std::vector<uint8_t> pcrcInput;
        size_t stuffIndex = 0;
        for (size_t i = 0; i < arbitration.size(); ++i) {
            if (i >= 1 && i <= 12) // 11 ID bits and RRS
                pcrcInput.push_back(arbitration[i]);
            if (stuffIndex < positions.size() && positions[stuffIndex] == static_cast<int>(i)) {
                pcrcInput.push_back(res.bits[i + stuffIndex + 1]);
                ++stuffIndex;
            }
        }
        res.reservedBitIndex = static_cast<int>(res.bits.size());
        res.bits.insert(res.bits.end(), raw.begin() + arbitrationEnd, raw.end());
        res.dynamicStuffBits = res.dynamicStuffBitsNominal = static_cast<int>(positions.size());
        res.dataPhaseStart = static_cast<int>(res.bits.size());
        std::vector<uint8_t> data;
        appendBitsMsb(data, header.getSdt(), 8);
        data.push_back(header.getSec() ? 1 : 0);
        appendBitsMsb(data, header.getDlc() & 0x7FFU, 11);
        uint8_t sbcGray = static_cast<uint8_t>((res.dynamicStuffBits & 3) ^ ((res.dynamicStuffBits & 3) >> 1));
        res.stuffCount = (sbcGray << 1) | (1U ^ (sbcGray & 1U) ^ (sbcGray >> 1));
        appendBitsMsb(data, res.stuffCount, 3);
        pcrcInput.insert(pcrcInput.end(), data.begin(), data.end());
        res.headerCrc = computePcrc13(pcrcInput);
        appendBitsMsb(data, res.headerCrc, 13);
        appendBitsMsb(data, header.getVcid(), 8);
        appendBitsMsb(data, header.getAf(), 32);
        appendBytesMsb(data, normalizedPayload);
        std::vector<uint8_t> fcrcInput(arbitration.begin() + 1, arbitration.begin() + 13);
        fcrcInput.insert(fcrcInput.end(), data.begin(), data.end());
        res.crc = computeFcrc32(fcrcInput);
        appendBitsMsb(data, res.crc, 32);
        res.bits.insert(res.bits.end(), { 1, 1 }); // DH1, DH2
        data.insert(data.begin(), 0); // DL1 starts the fixed stuffing count
        appendFixedStuffed(res.bits, data, 10, false, res.fixedStuffBits);
        appendBitsMsb(res.bits, 0xC, 4); // FCP ends the XL data phase
        return res;
    }

    throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
}

CanFrameValidation CanBitTiming::validateFrameBitstream(const CanFrameHeader& header, const std::vector<uint8_t>& bits)
{
    const auto format = header.getFrameFormat();
    const bool xl = format == CAN_XL;
    const bool fd = format == CAN_FBFF || format == CAN_FEFF;
    const bool extended = format == CAN_CEFF || format == CAN_FEFF;
    const size_t fdf = extended ? 33 : 14;
    const int payloadBits = header.getRtr() ? 0 : 8 * header.getPayloadLength();
    const int crcWidth = xl ? 32 : fd ? (payloadBits > 128 ? 21 : 17) : 15;
    const auto prefix = buildRawControlPrefix(header);
    size_t cursor = 0;
    auto failure = [&cursor](CanErrorType error, int offset = 0) {
        return CanFrameValidation{ error, static_cast<int>(cursor) + offset };
    };
    std::vector<uint8_t> raw;
    std::vector<uint8_t> pcrcInput;
    int runLength = 0;
    int stuffCount = 0;
    int previous = -1;
    const size_t dynamicEnd = xl ? prefix.size() - 2 : prefix.size() + payloadBits + (fd ? 0 : crcWidth);
    for (size_t i = 0; i < dynamicEnd; ++i) {
        if (cursor >= bits.size() || bits[cursor] > 1)
            return failure(CAN_ERR_FORM);
        const int bit = bits[cursor++];
        if ((i == 0 && bit != 0) || (i == 13 && bit != extended) ||
            ((fd || xl) && ((i == fdf && bit != 1) || (i == fdf + 1 && bit != xl))))
            return failure(CAN_ERR_FORM, -1);
        raw.push_back(bit);
        if (xl && i >= 1 && i <= 12)
            pcrcInput.push_back(bit);
        runLength = bit == previous ? runLength + 1 : 1;
        previous = bit;
        const bool atFdBoundary = fd && i + 1 == dynamicEnd;
        if (runLength == 5 && !atFdBoundary) {
            if (cursor >= bits.size() || bits[cursor] != 1 - previous)
                return failure(CAN_ERR_STUFF);
            previous = bits[cursor++];
            if (xl)
                pcrcInput.push_back(previous);
            runLength = 1;
            ++stuffCount;
        }
    }

    auto readField = [](const std::vector<uint8_t>& field, size_t start, size_t count) {
        uint32_t value = 0;
        for (size_t i = start; i < start + count; ++i)
            value = (value << 1) | field[i];
        return value;
    };
    if (!xl && !fd) {
        const size_t crcStart = raw.size() - crcWidth;
        const uint32_t receivedCrc = readField(raw, crcStart, crcWidth);
        raw.resize(crcStart);
        if (computeCrc15(raw) != receivedCrc)
            return failure(CAN_ERR_CRC);
        return cursor == bits.size() ? CanFrameValidation{} : failure(CAN_ERR_FORM);
    }

    auto readFixedStuff = [&bits, &cursor]() {
        if (cursor >= bits.size() || bits[cursor] != 1 - bits[cursor - 1])
            return false;
        ++cursor;
        return true;
    };
    if (fd) {
        std::vector<uint8_t> crcInput(bits.begin(), bits.begin() + cursor);
        if (!readFixedStuff())
            return failure(CAN_ERR_FORM);
        std::vector<uint8_t> field;
        for (int i = 1; i <= 4 + crcWidth; ++i) {
            if (cursor >= bits.size() || bits[cursor] > 1)
                return failure(CAN_ERR_FORM);
            field.push_back(bits[cursor++]);
            if (i % 4 == 0 && !readFixedStuff())
                return failure(CAN_ERR_FORM);
        }
        crcInput.insert(crcInput.end(), field.begin(), field.begin() + 4);
        const auto calculatedCrc = crcWidth == 17 ? computeCrc17(crcInput) : computeCrc21(crcInput);
        if (readField(field, 0, 4) != computeFdStuffCount(stuffCount) || readField(field, 4, crcWidth) != calculatedCrc)
            return failure(CAN_ERR_CRC);
        return cursor == bits.size() ? CanFrameValidation{} : failure(CAN_ERR_FORM);
    }

    if (cursor < bits.size() && bits[cursor] == 1)
        return {CAN_ERR_FORM, static_cast<int>(cursor), true};
    if (cursor + 2 >= bits.size() || bits[cursor] != 0) // resXL; ADH is ignored
        return failure(CAN_ERR_FORM);
    cursor += 2;
    const size_t dh1 = cursor;
    while (cursor < bits.size() && bits[cursor] == 1 && cursor - dh1 < 7)
        ++cursor;
    if (cursor == dh1 || cursor - dh1 > 6 || cursor >= bits.size() || bits[cursor] != 0)
        return failure(CAN_ERR_FORM);

    const int prefaceBits = 1 + 8 + 1 + 11 + 3; // DL1 through SBC
    const int fixedRegionBits = prefaceBits + 13 + 8 + 32 + payloadBits + crcWidth;
    std::vector<uint8_t> field;
    for (int i = 1; i <= fixedRegionBits; ++i) {
        if (cursor >= bits.size() || bits[cursor] > 1)
            return failure(CAN_ERR_FORM);
        field.push_back(bits[cursor++]);
        if (i % 10 == 0 && !readFixedStuff())
            return failure(CAN_ERR_FORM);
        if (i == prefaceBits + 13) {
            const int gray = (stuffCount & 3) ^ ((stuffCount & 3) >> 1);
            const int expectedSbc = (gray << 1) | (1 ^ (gray & 1) ^ (gray >> 1));
            pcrcInput.insert(pcrcInput.end(), field.begin() + 1, field.begin() + prefaceBits);
            if (readField(field, prefaceBits - 3, 3) != static_cast<uint32_t>(expectedSbc) ||
                computePcrc13(pcrcInput) != readField(field, prefaceBits, 13))
                return failure(CAN_ERR_PCRC);
        }
    }

    std::vector<uint8_t> fcrcInput(raw.begin() + 1, raw.begin() + 13);
    fcrcInput.insert(fcrcInput.end(), field.begin() + 1, field.end() - crcWidth);
    if (cursor + 4 != bits.size())
        return failure(CAN_ERR_FORM);
    cursor += 4;
    if (readField(bits, cursor - 4, 4) != 0xC ||
        computeFcrc32(fcrcInput) != readField(field, field.size() - crcWidth, crcWidth))
        return failure(CAN_ERR_CRC);
    return {};
}

namespace {

struct SamplingClock
{
    simtime_t quantum;
    int timeQuanta;
    int phaseSeg2;
    int sjw;

    SamplingClock(bps rate, int timeQuanta, int phaseSeg2, int sjw) :
        timeQuanta(timeQuanta), phaseSeg2(phaseSeg2), sjw(sjw)
    {
        if (rate <= bps(0) || phaseSeg2 <= 0 || phaseSeg2 >= timeQuanta ||
            sjw <= 0 || sjw > std::min(phaseSeg2, timeQuanta - phaseSeg2 - 1))
            throw cRuntimeError("Invalid CAN receiver bit timing");
        quantum = SimTime(1.0 / (rate.get() * timeQuanta));
        if (quantum <= SIMTIME_ZERO)
            throw cRuntimeError("Simulation time resolution is too coarse for CAN sampling");
    }
};

enum class EdgeSynchronization { NONE, RESYNC, HARD };

// The transmitted waveform is known from SOF. The receiver advances on
// its own quantum grid, without scheduling simulation events for bits.
class FrameSampler
{
    const std::vector<uint8_t>& levels;
    const std::vector<simtime_t>& bitStarts;
    std::vector<simtime_t> fallingEdges;
    size_t nextEdge = 0;
    simtime_t gridStart = SIMTIME_ZERO;
    simtime_t lastSample = SIMTIME_ZERO;
    uint8_t lastLevel = 0; // SOF already hard-synchronized the receiver
    const std::function<void(int, int, int, simtime_t)>& observer;

  public:
    simtime_t bitStart = SIMTIME_ZERO;
    std::vector<uint8_t> samples;
    std::vector<simtime_t> bitEnds;

    FrameSampler(const std::vector<uint8_t>& levels, const std::vector<simtime_t>& bitStarts,
        const std::function<void(int, int, int, simtime_t)>& observer) :
        levels(levels), bitStarts(bitStarts), observer(observer)
    {
        for (size_t i = 1; i < levels.size(); ++i)
            if (levels[i - 1] == 1 && levels[i] == 0)
                fallingEdges.push_back(bitStarts[i]);
    }

    uint8_t read(const SamplingClock& clock, EdgeSynchronization synchronization = EdgeSynchronization::RESYNC)
    {
        auto sample = bitStart + clock.quantum * (clock.timeQuanta - clock.phaseSeg2);
        int appliedCorrection = 0;
        while (nextEdge < fallingEdges.size() && fallingEdges[nextEdge] <= lastSample)
            ++nextEdge;

        if (synchronization != EdgeSynchronization::NONE && lastLevel == 1 &&
            nextEdge < fallingEdges.size() && fallingEdges[nextEdge] <= sample) {
            const auto raw = (fallingEdges[nextEdge++] - gridStart).raw();
            const auto tq = clock.quantum.raw();
            const auto edgeQuantum = raw / tq + (raw % tq > 0);
            const auto edge = gridStart + clock.quantum * edgeQuantum;
            if (edge <= sample) {
                const auto error = (edge - bitStart).raw() / tq;
                const auto correction = synchronization == EdgeSynchronization::HARD ?
                    error : std::clamp<int64_t>(error, -clock.sjw, clock.sjw);
                appliedCorrection = correction;
                bitStart += clock.quantum * correction;
                sample += clock.quantum * correction;
            }
        }

        const auto after = std::upper_bound(bitStarts.begin(), bitStarts.end(), sample);
        lastLevel = after == bitStarts.end() ? 1 : levels[after - bitStarts.begin() - 1];
        lastSample = sample;
        if (observer)
            observer(samples.size(), lastLevel, appliedCorrection, sample);
        samples.push_back(lastLevel);
        bitStart += clock.quantum * clock.timeQuanta;
        bitEnds.push_back(bitStart);
        return lastLevel;
    }

    void switchAtSample(const SamplingClock& nextClock)
    {
        gridStart = lastSample;
        bitStart = lastSample + nextClock.quantum * nextClock.phaseSeg2;
        bitEnds.back() = bitStart;
    }

    void switchAtBoundary() { gridStart = bitStart; }

    CanSampledReception formError() const
    {
        return {{CAN_ERR_FORM, static_cast<int>(samples.size()) - 1}, bitStart};
    }
};

} // namespace

CanSampledReception CanBitTiming::sampleFrame(const CanFrameHeader& header, const CanFrameBitstream& bitstream,
    bps transmitNominalBitrate, bps transmitDataBitrate, double transmitNominalSamplePoint,
    double transmitFdDataSamplePoint, const CanReceiverTiming& receiver,
    const std::function<void(int, int, int, simtime_t)>& observer)
{
    ASSERT(!bitstream.bits.empty() && bitstream.bits.front() == 0);
    const bool xl = header.getFrameFormat() == CAN_XL;
    const bool fdSwitch = bitstream.fdRateSwitch;
    const int dataStart = bitstream.dataPhaseStart;
    const int wireSize = static_cast<int>(bitstream.bits.size());
    const SamplingClock nominal(receiver.nominalBitrate, receiver.timeQuanta, receiver.phaseSeg2, receiver.sjw);
    if (fdSwitch && !(receiver.fdDataSamplePoint > 0 && receiver.fdDataSamplePoint < 1))
        throw cRuntimeError("CAN FD receiver sample point must be inside the data bit time");
    const int dataPhaseSeg2 = fdSwitch ? receiver.timeQuanta -
        static_cast<int>(std::lround(receiver.fdDataSamplePoint * receiver.timeQuanta)) : receiver.phaseSeg2;
    const SamplingClock data(xl || fdSwitch ? receiver.dataBitrate : receiver.nominalBitrate,
        receiver.timeQuanta, dataPhaseSeg2, std::min(receiver.sjw,
            std::min(dataPhaseSeg2, receiver.timeQuanta - dataPhaseSeg2 - 1)));

    auto levels = bitstream.bits;
    if (xl)
        levels.insert(levels.end(), {1, 1, 0, 1}); // DAS through AH2
    else
        levels.push_back(1); // CRC delimiter
    levels.insert(levels.end(), {1, 1, 1}); // ACK, ACK delimiter and first EOF bit
    std::vector<simtime_t> bitStarts;
    for (size_t i = 0; i <= levels.size(); ++i)
        bitStarts.push_back(computeBitOffsetTime(bitstream, i, transmitNominalBitrate, transmitDataBitrate,
            fdSwitch, transmitNominalSamplePoint, transmitFdDataSamplePoint));

    FrameSampler sampler(levels, bitStarts, observer);
    const SamplingClock *clock = &nominal;
    for (int i = 0; i < dataStart; ++i) {
        auto level = sampler.read(*clock, i == bitstream.reservedBitIndex ? EdgeSynchronization::HARD : EdgeSynchronization::RESYNC);
        if (fdSwitch && i + 1 == dataStart && level == 1) {
            sampler.switchAtSample(data); // BRS uses the data-rate Phase_Seg2
            clock = &data;
        }
    }

    int extraDhBits = 0;
    if (xl) {
        sampler.switchAtBoundary(); // ADH is entirely nominal; DH1 is entirely data rate
        if (sampler.read(data, EdgeSynchronization::NONE) != 1)
            return sampler.formError();
        int dhBits = 1;
        while (sampler.read(data, EdgeSynchronization::HARD) == 1)
            if (++dhBits > 6)
                return sampler.formError();
        extraDhBits = dhBits - 2;
        clock = &data;
    }
    while (static_cast<int>(sampler.samples.size()) < wireSize + extraDhBits)
        sampler.read(*clock);

    const auto validation = validateFrameBitstream(header, sampler.samples);
    if (validation.errorType != CAN_ERR_NONE && validation.errorType != CAN_ERR_CRC)
        return {validation, sampler.bitEnds.at(std::min<size_t>(validation.bitIndex, sampler.bitEnds.size() - 1))};

    if (xl) {
        sampler.switchAtBoundary(); // FCP0 ends the XL data phase before DAH
        if (sampler.read(nominal) != 1)
            return sampler.formError();
        // A recessive sample after DAH is AH1. AL1 may immediately follow DAH
        // and hard-synchronizes the receiver at the first dominant bit.
        if (sampler.read(nominal, EdgeSynchronization::HARD) == 1 &&
            sampler.read(nominal, EdgeSynchronization::HARD) != 0)
            return sampler.formError();
        if (sampler.read(nominal) != 1) // AH2
            return sampler.formError();
    }
    else {
        if (sampler.read(*clock) != 1)
            return sampler.formError();
        if (clock == &data)
            sampler.switchAtSample(nominal); // CRC delimiter uses nominal Phase_Seg2
    }

    if (validation.errorType == CAN_ERR_NONE)
        return {validation, SIMTIME_ZERO, sampler.bitStart};
    sampler.read(nominal); // ACK slot
    sampler.read(nominal); // ACK delimiter
    if (header.getFrameFormat() == CAN_FBFF || header.getFrameFormat() == CAN_FEFF)
        sampler.read(nominal); // FD sends the FCRC error flag one bit into EOF
    return {validation, sampler.bitStart};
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

simtime_t CanBitTiming::computeBitOffsetTime(const CanFrameBitstream& bitstream, int bitIndex, bps nominalBitrate, bps dataBitrate,
    bool sampleAlignedBrs, double nominalSamplePoint, double fdDataSamplePoint)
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
    if (bitstream.fdRateSwitch && sampleAlignedBrs && bitIndex >= dps) {
        if (bitIndex > size)
            t += tData - tNom; // both BRS and the CRC delimiter have elapsed
        else
            t += (1.0 - fdDataSamplePoint) * tData - (1.0 - nominalSamplePoint) * tNom;
    }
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
                    // Across BRS and the CRC delimiter, the nominal segments sum to
                    // one nominal bit time and the data segments to one data bit time.
                    dur -= 1.0 / rNom - 1.0 / fdDataBitrate.get();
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
            // DAS (4) + ACK (2) + EOF (7) + IFS (3), all nominal.
            res.stuffBitsNominal = bs.dynamicStuffBitsNominal;
            res.stuffBitsData = bs.fixedStuffBits;
            res.nominalBits = bs.dataPhaseStart + 16;
            res.dataBits = static_cast<int>(bs.bits.size()) - bs.dataPhaseStart;
            double dur = static_cast<double>(res.nominalBits) / rNom +
                         static_cast<double>(res.dataBits) / xlDataBitrate.get();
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
                dur -= 1.0 / rNom - 1.0 / fdDataBitrate.get();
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
        // Dynamic stuffing runs from SOF through arbitration; resXL and ADH follow.
        const int arbRawLen = 16;
        res.stuffBitsNominal = estimateStuff(arbRawLen);
        res.nominalBits = 18 + 16 + res.stuffBitsNominal;

        const int fixedStuffRegion = 109 + 8 * dataLen; // DL1 through FCRC
        const int xlRawBits = fixedStuffRegion + 6; // DH1, DH2 and FCP
        res.fixedStuffBits = fixedStuffRegion / 10;
        res.stuffBitsData = res.fixedStuffBits;
        res.dataBits = xlRawBits + res.fixedStuffBits;
        double dur = static_cast<double>(res.nominalBits) / rNom +
                     static_cast<double>(res.dataBits) / xlDataBitrate.get();
        res.duration = SimTime(dur);
        return res;
    }

    throw cRuntimeError("Unknown CAN frame format %d", static_cast<int>(fmt));
}

} // namespace can
} // namespace inet
