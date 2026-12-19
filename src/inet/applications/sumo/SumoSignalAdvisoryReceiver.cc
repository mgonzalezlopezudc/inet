//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/sumo/SumoSignalAdvisoryReceiver.h"

#include <cmath>
#include <string_view>

#include "inet/applications/sumo/SumoSignalAdvisory_m.h"

namespace inet {

Define_Module(SumoSignalAdvisoryReceiver);

SumoSignalAdvisoryReceiver::~SumoSignalAdvisoryReceiver()
{
    cancelAndDelete(releaseTimer);
}

void SumoSignalAdvisoryReceiver::initialize(int stage)
{
    UdpSink::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        mobility.reference(this, "mobilityModule", true);
        advisorySpeed = par("advisorySpeed");
        maximumAge = par("maximumAge");
        holdTime = par("holdTime");
        if (!std::isfinite(advisorySpeed) || advisorySpeed <= 0 || holdTime <= SIMTIME_ZERO || maximumAge < SIMTIME_ZERO)
            throw cRuntimeError("SUMO signal advisory needs positive speed and hold time and nonnegative maximum age");
        releaseTimer = new cMessage("releaseAdvisorySpeed");
    }
}

void SumoSignalAdvisoryReceiver::processPacket(Packet *packet)
{
    Ptr<const SumoSignalAdvisory> advisory;
    if (packet->hasAtFront<SumoSignalAdvisory>())
        advisory = packet->peekAtFront<SumoSignalAdvisory>();
    UdpSink::processPacket(packet);
    if (!advisory)
        return;

    EV_DETAIL << "SUMO advisory received " << advisory->getControllerId() << " " << advisory->getSampleTime() << endl;
    if (!par("respondToAdvisory").boolValue() || releaseTimer->isScheduled() || advisory->getSampleTime() > simTime() ||
        advisory->getSampleTime() < SIMTIME_ZERO || simTime() - advisory->getSampleTime() > maximumAge || advisory->getNextSwitch() <= simTime())
        return;

    auto approach = mobility->getApproach();
    if (!approach || !approach->signal)
        return;
    const auto& signal = *approach->signal;
    std::string_view state(advisory->getState());
    if (signal.id != advisory->getControllerId() || signal.linkIndex < 0 || static_cast<size_t>(signal.linkIndex) >= state.size() ||
        state[signal.linkIndex] != 'G' || signal.distance / advisorySpeed >= (advisory->getNextSwitch() - simTime()).dbl())
        return;

    mobility->requestSpeedLimit(this, advisorySpeed);
    scheduleAfter(holdTime, releaseTimer);
    EV_DETAIL << "SUMO advisory requested speed " << signal.id << " " << signal.linkIndex << " " << advisorySpeed << endl;
}

void SumoSignalAdvisoryReceiver::releaseOverride()
{
    if (mobility->hasLiveSample())
        mobility->releaseSpeedLimit(this);
}

void SumoSignalAdvisoryReceiver::cancelOverride()
{
    if (releaseTimer->isScheduled()) {
        cancelEvent(releaseTimer);
        releaseOverride();
    }
}

void SumoSignalAdvisoryReceiver::handleMessageWhenUp(cMessage *message)
{
    if (message == releaseTimer)
        releaseOverride();
    else
        UdpSink::handleMessageWhenUp(message);
}

void SumoSignalAdvisoryReceiver::processStop()
{
    cancelOverride();
    UdpSink::processStop();
}

void SumoSignalAdvisoryReceiver::handleStopOperation(LifecycleOperation *operation)
{
    cancelOverride();
    UdpSink::handleStopOperation(operation);
}

void SumoSignalAdvisoryReceiver::handleCrashOperation(LifecycleOperation *operation)
{
    cancelOverride();
    UdpSink::handleCrashOperation(operation);
}

} // namespace inet
