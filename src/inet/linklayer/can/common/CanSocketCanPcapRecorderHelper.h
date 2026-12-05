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
 * PcapRecorder::IHelper implementation mapping inet::can::protocol to
 * LINKTYPE_CAN_SOCKETCAN (DLT 227) per tcpdump.org LINKTYPE_CAN_SOCKETCAN
 * and Linux include/uapi/linux/can.h, without modifying sealed common/packet/.
 */
class INET_API CanSocketCanPcapRecorderHelper : public cObject, public PcapRecorder::IHelper
{
  public:
    virtual bool matchesLinkType(PcapLinkType pcapLinkType, const Protocol *protocol) const override;
    virtual PcapLinkType protocolToLinkType(const Protocol *protocol) const override;
    virtual Packet *tryConvertToLinkType(const Packet *packet, b frontOffset, b backOffset,
            PcapLinkType pcapLinkType, const Protocol *protocol, Direction direction) const override;
};

} // namespace can
} // namespace inet

#endif
