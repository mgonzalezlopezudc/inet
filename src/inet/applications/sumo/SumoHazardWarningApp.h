//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOHAZARDWARNINGAPP_H
#define __INET_SUMOHAZARDWARNINGAPP_H

#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/ModuleRefByPar.h"

namespace inet {

class SumoMobility;

class INET_API SumoHazardWarningApp : public UdpSink
{
  protected:
    ModuleRefByPar<SumoMobility> mobility;

    virtual void initialize(int stage) override;
    virtual void processPacket(Packet *packet) override;
};

} // namespace inet

#endif
