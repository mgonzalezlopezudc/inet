//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

class CooperativeMergeApp : public SimpleModule, public cListener
{
  protected:
    opp_component_ptr<cModule> cam;
    opp_component_ptr<ItsPosition> position;
    opp_component_ptr<SumoMobility> mobility;
    opp_component_ptr<SumoScenarioManager> manager;
    opp_component_ptr<cModule> stepSource;
    cMessage *expiry = nullptr;
    simtime_t maxAge;
    simtime_t lastGeneration = -1;
    double mergeX = 0;
    double mergeY = 0;
    double targetGap = 0;
    bool crossed = false;
    bool yielding = false;

    void initialize() override
    {
        SimpleModule::initialize();
        cam = getModuleFromPar<cModule>(par("camModule"), this);
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
        manager = getModuleFromPar<SumoScenarioManager>(par("managerModule"), this);
        mergeX = par("mergeX");
        mergeY = par("mergeY");
        targetGap = par("targetGap");
        maxAge = par("maxCamAge");
        const auto peer = par("peerStationId").intValue();
        // CAM generationDeltaTime wraps after 65536 ms. Require an age window
        // below half that period to reject future timestamps.
        if (peer < 0 || peer > UINT32_MAX || !std::isfinite(mergeX) || !std::isfinite(mergeY) ||
            !std::isfinite(targetGap) || targetGap <= 0 || maxAge <= SIMTIME_ZERO || maxAge >= SimTime(32768, SIMTIME_MS))
            throw cRuntimeError("Invalid merge location, peer station, time gap or CAM freshness window");
        expiry = new cMessage("expireMergeAdvice");
        cam->subscribe("camReceived", this);
        stepSource = manager->getParentModule();
        stepSource->subscribe(SumoScenarioManager::stepCompletedSignal, this);
    }

    void withdraw()
    {
        if (yielding) {
            cancelEvent(expiry);
            mobility->releaseSpeedLimit(this);
            yielding = false;
            emit(registerSignal("mergeTarget"), -1.0);
        }
    }

    void handleMessage(cMessage *message) override
    {
        if (message != expiry)
            throw cRuntimeError("Unexpected message %s", message->getName());
        withdraw();
    }

    void receiveSignal(cComponent *source, simsignal_t, const simtime_t&, cObject *) override
    {
        Enter_Method_Silent();
        if (source != manager || crossed)
            return;
        if (!mobility->hasLiveSample())
            withdraw();
        else if (mobility->getCurrentPosition().x >= mergeX) {
            crossed = true;
            withdraw();
            emit(registerSignal("mergeCrossing"), simTime());
        }
        else
            emit(registerSignal("mergeApproachSpeed"), mobility->getCurrentVelocity().length());
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (crossed || !mobility->hasLiveSample())
            return;
        const auto packet = check_and_cast<const Packet *>(value);
        const auto report = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
        if (report.stationId != par("peerStationId").intValue() || report.isRoadsideUnit())
            return;
        const auto now = position->getTimestamp();
        const auto generation = position->toSimulationTime(now - static_cast<uint16_t>(now - report.generationDeltaTime));
        if (generation <= lastGeneration || generation + maxAge <= simTime())
            return;
        lastGeneration = generation;
        emit(registerSignal("mergeCamAge"), simTime() - generation);
        if (!par("cooperate").boolValue())
            return;
        if (report.speed == 0 || report.speed == 16383 || report.position.latitude > 900000000 ||
            report.position.longitude > 1800000000) {
            withdraw();
            return;
        }
        const auto peer = position->toScene(GeoCoord(deg(report.position.latitude * 1e-7),
                deg(report.position.longitude * 1e-7), m(0)));
        const auto own = mobility->getCurrentPosition();
        const auto speed = mobility->getCurrentVelocity().length();
        // Estimate both arrival times from the same SUMO sample time. Only
        // slow down, leaving acceleration and right-of-way decisions to SUMO.
        const auto ageAtSample = (manager->getSnapshot().time - generation).dbl();
        const auto delay = std::hypot(mergeX - peer.x, mergeY - peer.y) / (report.speed * 0.01) - ageAtSample + targetGap;
        if (peer.x >= mergeX || delay <= 0 || speed <= 0) {
            withdraw();
            return;
        }
        const auto target = std::hypot(mergeX - own.x, mergeY - own.y) / delay;
        if (!yielding && target >= speed)
            return;
        mobility->requestSpeedLimit(this, std::min(target, speed));
        yielding = true;
        emit(registerSignal("mergeTarget"), std::min(target, speed));
        rescheduleAt(generation + maxAge, expiry);
    }

  public:
    ~CooperativeMergeApp() override
    {
        if (cam)
            cam->unsubscribe("camReceived", this);
        if (stepSource)
            stepSource->unsubscribe(SumoScenarioManager::stepCompletedSignal, this);
        if (yielding && mobility && mobility->hasLiveSample())
            mobility->releaseSpeedLimit(this);
        cancelAndDelete(expiry);
    }
};

Define_Module(CooperativeMergeApp);

} // namespace inet
