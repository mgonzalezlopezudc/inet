// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/ModuleAccess.h"
#include "inet/common/SimpleModule.h"
#include "inet/power/contract/IEpEnergyConsumer.h"
#include "inet/power/contract/IEpEnergySource.h"

namespace inet::power {

class SignalEpEnergyConsumer : public SimpleModule, public IEpEnergyConsumer, public cListener
{
  private:
    IEpEnergySource *source = nullptr;
    cModule *device = nullptr;
    W load = W(0);

    void setLoad(double value)
    {
        if (!std::isfinite(value) || value < 0)
            throw cRuntimeError("Expected finite nonnegative power in watts");
        load = W(value);
    }

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            source = getModuleFromPar<IEpEnergySource>(par("energySourceModule"), this);
            device = getModuleFromPar<cModule>(par("deviceModule"), this);
            const char *name = par("powerSignal");
            if (!*name || device == this)
                throw cRuntimeError("Specify a device and its power signal");
            setLoad(par("initialPower"));
            device->subscribe(name, this);
        }
        else if (stage == INITSTAGE_POWER)
            source->addEnergyConsumer(this);
    }

    void receiveSignal(cComponent *emitter, simsignal_t, double value, cObject *) override
    {
        Enter_Method_Silent();
        if (emitter != device)
            return;
        setLoad(value);
        emit(IEpEnergyConsumer::powerConsumptionChangedSignal, value);
    }

  public:
    ~SignalEpEnergyConsumer() override { unsubscribeAll(); }
    IEnergySource *getEnergySource() const override { return source; }
    W getPowerConsumption() const override { return load; }
};

Define_Module(SignalEpEnergyConsumer);

} // namespace inet::power
