//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSIGNALADVISORYSENDER_H
#define __INET_SUMOSIGNALADVISORYSENDER_H

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

class INET_API SumoSignalAdvisorySender : public UdpBasicApp
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    std::string controllerId;

    virtual void initialize(int stage) override;
    virtual void sendPacket() override;
};

} // namespace inet

#endif
