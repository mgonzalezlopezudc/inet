//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <cmath>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

class CooperativeCruiseControl : public SimpleModule, public cListener
{
  protected:
    opp_component_ptr<cModule> cam;
    opp_component_ptr<SumoMobility> mobility;
    opp_component_ptr<ItsPosition> position;
    simtime_t maxAge;
    simtime_t lastGeneration = -1;
    cMessage *expiry = nullptr;

    void initialize() override
    {
        SimpleModule::initialize();
        cam = getModuleFromPar<cModule>(par("camModule"), this);
        mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        const auto id = par("predecessorId").intValue();
        maxAge = par("maxCamAge");
        if (id < 0 || id > UINT32_MAX || maxAge <= SIMTIME_ZERO || maxAge > SimTime(1))
            throw cRuntimeError("Invalid predecessor or CAM age");
        for (auto name : {"headway", "standstillDistance", "correctionTime", "speedCeiling"})
            if (!std::isfinite(par(name).doubleValue()) || par(name).doubleValue() <= 0)
                throw cRuntimeError("Invalid cruise control parameter '%s'", name);
        expiry = new cMessage("expireCruiseTarget");
        cam->subscribe("camReceived", this);
    }

    void withdraw()
    {
        cancelEvent(expiry);
        mobility->releaseSpeedLimit(this);
        emit(registerSignal("cruiseTarget"), -1.0);
    }

    void handleMessage(cMessage *message) override
    {
        if (message != expiry)
            throw cRuntimeError("Unexpected cruise control input");
        withdraw();
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (!mobility->hasLiveSample())
            return;
        const auto packet = check_and_cast<const Packet *>(value);
        const auto report = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
        if (report.stationId != par("predecessorId").intValue() || report.isRoadsideUnit())
            return;
        // CAM reports milliseconds modulo 65536. The service lifetime is at most 1 s.
        const auto now = position->getTimestamp();
        const auto generation = position->toSimulationTime(now - static_cast<uint16_t>(now - report.generationDeltaTime));
        if (generation <= lastGeneration || generation + maxAge <= simTime())
            return;
        lastGeneration = generation;
        if (report.speed == 16383 || report.position.latitude > 900000000 || report.position.longitude > 1800000000) {
            withdraw();
            return;
        }
        const auto offset = position->toScene(GeoCoord(deg(report.position.latitude * 1e-7),
                deg(report.position.longitude * 1e-7), m(0))) - mobility->getCurrentPosition();
        const auto forward = mobility->getCurrentAngularPosition().rotate(Coord::X_AXIS);
        const double spacing = offset.x * forward.x + offset.y * forward.y;
        if (spacing <= 0) {
            withdraw();
            return;
        }
        const double desired = par("standstillDistance").doubleValue() +
                par("headway").doubleValue() * mobility->getCurrentVelocity().length();
        const double error = spacing - desired;
        const double target = std::clamp(report.speed * 0.01 + error / par("correctionTime").doubleValue(),
                0.0, std::min(par("speedCeiling").doubleValue(), mobility->getMaxSpeed()));
        mobility->requestSpeedLimit(this, target);
        rescheduleAt(generation + maxAge, expiry);
        emit(registerSignal("spacingError"), error);
        emit(registerSignal("cruiseTarget"), target);
    }

  public:
    ~CooperativeCruiseControl() override
    {
        if (cam)
            cam->unsubscribe("camReceived", this);
        cancelAndDelete(expiry);
    }
};

Define_Module(CooperativeCruiseControl);

} // namespace inet
