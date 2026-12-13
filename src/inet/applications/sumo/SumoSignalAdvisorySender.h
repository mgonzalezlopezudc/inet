//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSIGNALADVISORYSENDER_H
#define __INET_SUMOSIGNALADVISORYSENDER_H

#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

/**
 * UDP application that broadcasts live SUMO traffic light phase and timing advisories.
 *
 * Samples the configured traffic light controller from SumoScenarioManager and
 * transmits SumoSignalAdvisory payloads containing its state string and next
 * phase switch time.
 */
class INET_API SumoSignalAdvisorySender : public UdpBasicApp
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    std::string controllerId; ///< SUMO traffic light controller ID to broadcast advisories for.

    /**
     * Initializes the base UDP application and resolves the SUMO manager and controller ID.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Builds and transmits a SumoSignalAdvisory packet if live signal state and switch timing are available.
     */
    virtual void sendPacket() override;
};

} // namespace inet

#endif
