// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet;

enum UnderwaterRoutingAlgorithm
{
    UNDERWATER_FLOODING = 0;
    UNDERWATER_DBR = 1;
    UNDERWATER_VBF = 2;
    UNDERWATER_HH_VBF = 3;
}

//
// Observation header carried in one UDP datagram. Flooding and DBR carry
// the previous depth. VBF and HH-VBF carry three Cartesian positions instead.
// Creation time uses the simulation's raw tick resolution.
//
class UnderwaterRoutingHeader extends FieldsChunk
{
    uint8_t version = 1;
    uint8_t algorithm @enum(UnderwaterRoutingAlgorithm);
    uint16_t remainingHops;
    uint32_t originId;
    uint64_t sequence;
    uint64_t creationTimeTicks;
    uint32_t previousDepthMm;
    int32_t sourceMm[3];
    int32_t targetMm[3];
    int32_t forwarderMm[3];
    uint16_t payloadBytes;
}

cplusplus(UnderwaterRoutingHeader) {{
  public:
    static bool usesCoordinates(uint8_t algorithm) { return algorithm == UNDERWATER_VBF || algorithm == UNDERWATER_HH_VBF; }
    static int headerBytes(uint8_t algorithm) { return usesCoordinates(algorithm) ? 62 : 30; }
}}
