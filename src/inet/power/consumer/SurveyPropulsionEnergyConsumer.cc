// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cmath>
#include <vector>

#include "inet/common/ModuleAccess.h"
#include "inet/common/SimpleModule.h"
#include "inet/mobility/contract/UnderwaterMissionPhase.h"
#include "inet/power/contract/IEpEnergyConsumer.h"
#include "inet/power/contract/IEpEnergySource.h"

namespace inet::power {

/**
 * @ingroup maritime_underwater
 *
 * Accounts for propulsion power during survey motion and reports consumption to the energy model.
 */
class SurveyPropulsionEnergyConsumer : public SimpleModule, public IEpEnergyConsumer, public cListener
{
  private:
    struct Phase
    {
        simtime_t start;
        W power;
    };

    IEpEnergySource *energySource = nullptr;
    cModule *mission = nullptr;
    bool registered = false;
    bool initialPhaseSeen = false;
    cMessage *timer = nullptr;
    std::vector<Phase> phases;
    size_t phaseIndex = 0;
    W power = W(0);
    W movingPower = W(0), dwellPower = W(0);

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override;
    void handleMessage(cMessage *message) override;
    void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;

  public:
    ~SurveyPropulsionEnergyConsumer() override
    {
        unsubscribeAll();
        cancelAndDelete(timer);
    }
    IEnergySource *getEnergySource() const override { return energySource; }
    W getPowerConsumption() const override { return power; }
};

Define_Module(SurveyPropulsionEnergyConsumer);

void SurveyPropulsionEnergyConsumer::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        energySource = getModuleFromPar<IEpEnergySource>(par("energySourceModule"), this);
        auto values = check_and_cast<cValueArray *>(par("phases").objectValue());
        const char *missionPath = par("missionModule").stringValue();
        if (*missionPath) {
            if (values->size() != 0)
                throw cRuntimeError("Set either missionModule or a survey phase timeline");
            mission = getModuleFromPar<cModule>(par("missionModule"), this);
            movingPower = W(par("movingPower"));
            dwellPower = W(par("dwellPower"));
            if (!std::isfinite(movingPower.get()) || movingPower < W(0) ||
                !std::isfinite(dwellPower.get()) || dwellPower < W(0))
                throw cRuntimeError("Live survey power must be finite and nonnegative");
            mission->subscribe(UNDERWATER_MISSION_PHASE_CHANGED, this);
            return;
        }
        for (int i = 0; i < values->size(); i++) {
            auto phase = check_and_cast<cValueMap *>(values->get(i).objectValue());
            double seconds = phase->get("start").doubleValueInUnit("s");
            double watts = phase->get("power").doubleValueInUnit("W");
            if (!std::isfinite(seconds) || seconds < 0 || !std::isfinite(watts) || watts < 0)
                throw cRuntimeError("Survey phase time and power must be finite and nonnegative");
            simtime_t start = SimTime(seconds);
            if (phases.empty() ? start != SIMTIME_ZERO : start <= phases.back().start)
                throw cRuntimeError("Survey phase times must increase from zero at the simulation resolution");
            phases.push_back({start, W(watts)});
        }
        if (phases.empty() || phases.back().power != W(0))
            throw cRuntimeError("Survey phase timeline must end with zero power");
        power = phases.front().power;
        timer = new cMessage("propulsion phase");
    }
    else if (stage == INITSTAGE_POWER) {
        energySource->addEnergyConsumer(this);
        registered = true;
        if (phases.size() > 1)
            scheduleAt(phases[1].start, timer);
    }
    else if (stage == INITSTAGE_LAST && mission && !initialPhaseSeen)
        throw cRuntimeError("The live survey source did not publish its initial mission phase");
}

void SurveyPropulsionEnergyConsumer::receiveSignal(cComponent *, simsignal_t, intval_t value, cObject *)
{
    Enter_Method_Silent();
    W next;
    switch (static_cast<UnderwaterMissionPhase>(value)) {
        case UnderwaterMissionPhase::APPROACH:
        case UnderwaterMissionPhase::DEPARTURE:
            next = movingPower;
            break;
        case UnderwaterMissionPhase::DWELL:
            next = dwellPower;
            break;
        case UnderwaterMissionPhase::PARKED:
            next = W(0);
            break;
        default:
            throw cRuntimeError("Invalid live underwater mission phase");
    }
    initialPhaseSeen = true;
    if (power != next) {
        power = next;
        if (registered)
            emit(IEpEnergyConsumer::powerConsumptionChangedSignal, power.get());
    }
}

void SurveyPropulsionEnergyConsumer::handleMessage(cMessage *message)
{
    if (message != timer)
        throw cRuntimeError("Unexpected survey power message");
    power = phases[++phaseIndex].power;
    emit(IEpEnergySource::powerConsumptionChangedSignal, power.get());
    if (phaseIndex + 1 < phases.size())
        scheduleAt(phases[phaseIndex + 1].start, timer);
}

} // namespace inet::power
