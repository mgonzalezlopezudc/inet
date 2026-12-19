//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/sumo/SumoHazardWarningApp.h"

#include "inet/mobility/sumo/SumoMobility.h"

namespace inet {

Define_Module(SumoHazardWarningApp);

void SumoHazardWarningApp::initialize(int stage)
{
    UdpSink::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        mobility.reference(this, "mobilityModule", true);
}

void SumoHazardWarningApp::processPacket(Packet *packet)
{
    UdpSink::processPacket(packet);
    if (par("respondToWarning").boolValue())
        mobility->requestSpeedLimit(this, par("warningSpeed").doubleValue());
}

} // namespace inet
