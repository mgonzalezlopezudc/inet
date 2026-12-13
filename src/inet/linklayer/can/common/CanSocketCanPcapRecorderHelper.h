//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANSOCKETCANPCAPRECORDERHELPER_H
#define __INET_CANSOCKETCANPCAPRECORDERHELPER_H

#include "inet/common/packet/recorder/PcapRecorder.h"

namespace inet {
namespace can {

/**
 * PcapRecorder::IHelper implementation mapping `inet::can::protocol` to
 * `LINKTYPE_CAN_SOCKETCAN` (DLT 227) per tcpdump.org `LINKTYPE_CAN_SOCKETCAN`
 * and Linux `include/uapi/linux/can.h`, without modifying sealed `common/packet/`.
 */
class INET_API CanSocketCanPcapRecorderHelper : public cObject, public PcapRecorder::IHelper
{
  public:
    /**
     * Reports whether an already serialized packet matches the target PCAP link
     * type directly without conversion.
     *
     * Always returns false so Classical CAN and CAN FD records are padded to
     * their fixed SocketCAN record sizes (16 B and 72 B respectively).
     *
     * @param pcapLinkType Target PCAP link-layer header type.
     * @param protocol Protocol of the recorded packet.
     * @return False to force conversion via tryConvertToLinkType().
     */
    virtual bool matchesLinkType(PcapLinkType pcapLinkType, const Protocol *protocol) const override;

    /**
     * Maps `inet::can::protocol` to `LINKTYPE_CAN_SOCKETCAN`.
     *
     * @param protocol Protocol to map.
     * @return `LINKTYPE_CAN_SOCKETCAN` for CAN, or `LINKTYPE_INVALID` otherwise.
     */
    virtual PcapLinkType protocolToLinkType(const Protocol *protocol) const override;

    /**
     * Converts a CAN packet into a SocketCAN-formatted packet for PCAP output.
     *
     * Strips the requested front/back offsets, serializes the frame, and pads
     * Classical CAN records to 16 bytes and CAN FD records to 72 bytes (CAN XL
     * records keep their 12-byte header plus payload length).
     *
     * @param packet Source packet to convert.
     * @param frontOffset Leading byte/bit offset to strip before conversion.
     * @param backOffset Trailing byte/bit offset to strip before conversion.
     * @param pcapLinkType Target PCAP link-layer header type.
     * @param protocol Protocol of the packet.
     * @param direction Capture direction (inbound/outbound).
     * @return Newly allocated SocketCAN-formatted packet, or nullptr if unsupported.
     */
    virtual Packet *tryConvertToLinkType(const Packet *packet, b frontOffset, b backOffset,
            PcapLinkType pcapLinkType, const Protocol *protocol, Direction direction) const override;
};

} // namespace can
} // namespace inet

#endif
