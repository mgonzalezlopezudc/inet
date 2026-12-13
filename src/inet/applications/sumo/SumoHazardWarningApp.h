//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOHAZARDWARNINGAPP_H
#define __INET_SUMOHAZARDWARNINGAPP_H

#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/ModuleRefByPar.h"

namespace inet {

class SumoMobility;

/**
 * UDP sink application that reacts to received hazard warnings by slowing its SUMO vehicle.
 *
 * When `respondToWarning` is enabled, receiving a packet requests `warningSpeed`
 * on the local vehicle's SumoMobility module.
 */
class INET_API SumoHazardWarningApp : public UdpSink
{
  protected:
    ModuleRefByPar<SumoMobility> mobility; ///< Reference to the local vehicle's SumoMobility module.

    /**
     * Initializes the base UDP sink and resolves the `mobilityModule` reference.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Records the received warning packet and applies the configured warning speed if enabled.
     *
     * @param packet Received UDP packet.
     */
    virtual void processPacket(Packet *packet) override;
};

} // namespace inet

#endif
