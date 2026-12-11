// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cmath>
#include <vector>

#include "inet/common/ModuleAccess.h"
#include "inet/common/SimpleModule.h"
#include "inet/power/contract/IEpEnergyConsumer.h"
#include "inet/power/contract/IEpEnergySource.h"

namespace inet::power {

class SurveyPropulsionEnergyConsumer : public SimpleModule, public IEpEnergyConsumer
{
  private:
    struct Phase
    {
        simtime_t start;
        W power;
    };

    IEpEnergySource *energySource = nullptr;
    cMessage *timer = nullptr;
    std::vector<Phase> phases;
    size_t phaseIndex = 0;
    W power = W(0);

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override;
    void handleMessage(cMessage *message) override;

  public:
    ~SurveyPropulsionEnergyConsumer() override { cancelAndDelete(timer); }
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
        if (phases.size() > 1)
            scheduleAt(phases[1].start, timer);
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
