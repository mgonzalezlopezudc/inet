//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>
#include <set>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

/** Coordinates SUMO clearance requests using the position delivered in a single emergency vehicle's CAMs. */
class CorridorPriorityApp : public SimpleModule, public cListener
{
  private:
    static const simsignal_t priorityRequestedSignal;
    opp_component_ptr<SumoScenarioManager> manager;
    opp_component_ptr<cModule> cam;
    opp_component_ptr<ItsPosition> position;
    std::vector<std::string> lights;
    std::set<std::string> requested;
    std::string program;
    int64_t lastGeneration = -1;
    uint32_t emergencyStationId = 0;
    double firstStopLineX = 0;
    double roadY = 0;
    double spacing = 0;
    double lateralTolerance = 0;
    double advanceDistance = 0;
    simtime_t maxCamAge;

    void initialize() override
    {
        SimpleModule::initialize();
        manager = getModuleFromPar<SumoScenarioManager>(par("managerModule"), this);
        cam = getModuleFromPar<cModule>(par("camModule"), this);
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        lights = cStringTokenizer(par("lightIds")).asVector();
        program = par("programId").stdstringValue();
        const auto station = par("emergencyStationId").intValue();
        firstStopLineX = par("firstStopLineX");
        roadY = par("roadY");
        spacing = par("spacing");
        lateralTolerance = par("lateralTolerance");
        advanceDistance = par("advanceDistance");
        maxCamAge = par("maxCamAge");
        if (lights.empty() || std::set<std::string>(lights.begin(), lights.end()).size() != lights.size() ||
            program.empty() || station < 0 || station > UINT32_MAX || !std::isfinite(firstStopLineX) || !std::isfinite(roadY) ||
            !std::isfinite(spacing) || spacing <= 0 || !std::isfinite(lateralTolerance) || lateralTolerance <= 0 ||
            !std::isfinite(advanceDistance) || advanceDistance <= 0 || maxCamAge <= SIMTIME_ZERO || maxCamAge > SimTime(1))
            throw cRuntimeError("Invalid priority corridor, emergency station or CAM age");
        emergencyStationId = station;
        cam->subscribe("camReceived", this);
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        const auto packet = check_and_cast<const Packet *>(value);
        const auto report = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
        if (report.stationId != emergencyStationId || report.isRoadsideUnit() ||
            report.position.latitude > 900000000 || report.position.longitude > 1800000000 ||
            report.heading < 800 || report.heading > 1000)
            return;

        // The modeled single-hop lifetime is at most 1 s, well below the
        // 65.536 s period of the generation timestamp in the CAM.
        const auto now = position->getTimestamp();
        const auto age = static_cast<uint16_t>(now - report.generationDeltaTime);
        if (SimTime(age, SIMTIME_MS) > maxCamAge || now - age <= lastGeneration)
            return;
        lastGeneration = now - age;
        const auto location = position->toScene(GeoCoord(deg(report.position.latitude * 1e-7),
                deg(report.position.longitude * 1e-7), m(0)));
        if (std::abs(location.y - roadY) > lateralTolerance)
            return;
        const auto& snapshot = manager->getSnapshot();
        for (size_t i = 0; i < lights.size(); ++i) {
            const auto& light = lights[i];
            const double distance = firstStopLineX + i * spacing - location.x;
            if (distance <= 0 || distance > advanceDistance || requested.count(light))
                continue;
            const auto timing = snapshot.trafficLightTiming.find(light);
            if (timing == snapshot.trafficLightTiming.end())
                throw cRuntimeError("Missing signal timing for priority controller '%s'", light.c_str());
            if (timing->second.programId != program || timing->second.phaseIndex != 0 || snapshot.trafficLights.at(light) != "Gr")
                continue;
            manager->requestTrafficLightPhase(light, program, 0, 1);
            requested.insert(light);
            emit(priorityRequestedSignal, static_cast<intval_t>(i));
        }
    }

  public:
    ~CorridorPriorityApp() override
    {
        if (cam)
            cam->unsubscribe("camReceived", this);
    }
};

Define_Module(CorridorPriorityApp);

const simsignal_t CorridorPriorityApp::priorityRequestedSignal = registerSignal("priorityRequested");

} // namespace inet
