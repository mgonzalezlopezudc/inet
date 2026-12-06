//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/sumo/SumoSignalAdvisorySender.h"

#include "inet/applications/sumo/SumoSignalAdvisory_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/TimeTag_m.h"
#include "inet/networklayer/common/FragmentationTag_m.h"

namespace inet {

Define_Module(SumoSignalAdvisorySender);

void SumoSignalAdvisorySender::initialize(int stage)
{
    UdpBasicApp::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        manager.reference(this, "sumoManagerModule", true);
        controllerId = par("controllerId").stdstringValue();
    }
}

void SumoSignalAdvisorySender::sendPacket()
{
    const auto& snapshot = manager->getSnapshot();
    auto state = snapshot.trafficLights.find(controllerId);
    auto timing = snapshot.trafficLightTiming.find(controllerId);
    if (state == snapshot.trafficLights.end() || timing == snapshot.trafficLightTiming.end() || !timing->second.nextSwitch)
        return;

    auto payload = makeShared<SumoSignalAdvisory>();
    payload->setChunkLength(B(par("messageLength")));
    payload->setSequenceNumber(numSent);
    payload->setControllerId(controllerId.c_str());
    payload->setState(state->second.c_str());
    payload->setSampleTime(snapshot.time);
    payload->setNextSwitch(*timing->second.nextSwitch);
    payload->addTag<CreationTimeTag>()->setCreationTime(simTime());
    auto destAddr = chooseDestAddr();
    auto packet = new Packet((std::string(packetName) + "-" + std::to_string(numSent)).c_str(), payload);
    if (dontFragment)
        packet->addTag<FragmentationReq>()->setDontFragment(true);
    emit(packetSentSignal, packet);
    EV_DETAIL << "SUMO advisory sent " << controllerId << " " << snapshot.time << endl;
    socket.sendTo(packet, destAddr, destPort);
    numSent++;
}

} // namespace inet
