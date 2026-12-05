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
 * ISO 11898-1:2024 Clause 10.4.2.6 on-wire CSMA/CR priority comparison.
 */
struct INET_API CanArbitrationKey
{
    CanFrameFormat frameFormat = CAN_CBFF;
    uint32_t canId = 0;
    bool rtr = false;

    static CanArbitrationKey fromHeader(const CanFrameHeader& header);
    static CanArbitrationKey fromTag(const CanTagBase& tag);
};

/**
 * Breakdown of a CAN frame's nominal-phase and data-phase bit counts and
 * resulting simulation duration.
 */
struct INET_API CanFrameDuration
{
    int nominalBits = 0;
    int dataBits = 0;
    int stuffBitsNominal = 0;
    int stuffBitsData = 0;
    simtime_t duration = SIMTIME_ZERO;
};

class INET_API CanBitTiming
{
  public:
    // SocketCAN constants from include/uapi/linux/can.h
    static constexpr uint32_t CAN_EFF_FLAG = 0x80000000U;
    static constexpr uint32_t CAN_RTR_FLAG = 0x40000000U;
    static constexpr uint32_t CAN_ERR_FLAG = 0x20000000U;
    static constexpr uint32_t CAN_SFF_MASK = 0x000007FFU;
    static constexpr uint32_t CAN_EFF_MASK = 0x1FFFFFFFU;

    static constexpr uint8_t CANFD_BRS = 0x01U;
    static constexpr uint8_t CANFD_ESI = 0x02U;
    static constexpr uint8_t CANFD_FDF = 0x04U;

    static constexpr uint8_t CANXL_SEC = 0x01U;
    static constexpr uint8_t CANXL_RRS = 0x02U;
    static constexpr uint8_t CANXL_XLF = 0x80U;
    static constexpr unsigned CANXL_VCID_OFFSET = 16U;
    static constexpr uint32_t CANXL_VCID_VAL_MASK = 0xFFU;

    // DLC <-> payload length helpers (ISO 11898-1:2024)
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

    // CRC generators per ISO 11898-1:2024 / Bosch CAN 2.0 Part B Section 3.2.5.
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
        CanStuffingMode stuffingMode = CanStuffingMode::EXACT);
};

} // namespace can
} // namespace inet

#endif
