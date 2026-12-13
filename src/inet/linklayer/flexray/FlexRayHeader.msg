//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet::flexray;

//
// FlexRay 5-byte link-layer frame header (FlexRay Protocol Specification v3.0.1, Section 4.2).
//
// Carries the five header indicator flags, the 11-bit frame/slot identifier,
// the 7-bit payload word count, the 11-bit header CRC, and the 6-bit cycle
// counter.
//
// @see ~FlexRayTrailer, ~FlexRayController, ~FlexRayPhy
//
class FlexRayHeader extends FieldsChunk
{
    chunkLength = B(5); // Fixed 5-byte (40-bit) serialized FlexRay header length.
    bool reserved = false; // Reserved bit (1 bit; transmitted as `false`).
    bool payloadPreamble = false; // Payload preamble indicator (1 bit; signals network management vector or message ID in payload).
    bool nonNull = false; // Null frame indicator (1 bit; `true` for normal frames with valid data, `false` for null frames).
    bool sync = false; // Sync frame indicator (1 bit; `true` if this frame participates in distributed clock synchronization).
    bool startup = false; // Startup frame indicator (1 bit; `true` for coldstart/integration startup frames in a key slot).
    uint16_t frameId; // Frame / slot identifier (11 bits, valid range `1..2047`).
    uint8_t payloadWords; // Payload length in 16-bit words (7 bits, range `0..127`, i.e. `0..254` bytes).
    uint16_t headerCrc; // 11-bit header CRC covering `sync`, `startup`, `frameId`, and `payloadWords`.
    uint8_t cycleCount; // Communication cycle counter when the frame was transmitted (6 bits, range `0..63`).
}

//
// FlexRay 3-byte link-layer frame trailer carrying the 24-bit frame CRC (FlexRay Protocol Specification v3.0.1, Section 4.4).
//
// @see ~FlexRayHeader, ~FlexRayController, ~FlexRayPhy
//
class FlexRayTrailer extends FieldsChunk
{
    chunkLength = B(3); // Fixed 3-byte (24-bit) serialized FlexRay trailer length.
    uint32_t frameCrc; // 24-bit frame CRC computed over the header and payload bytes with channel-specific initialization.
}
