// SPDX-License-Identifier: LGPL-3.0-or-later
#include "inet/common/SimpleModule.h"

namespace inet {

// The demonstration observes local application signals. Delivery reports
// from a remote node would require a separately modeled feedback protocol.
class AdaptiveAcousticAccess : public SimpleModule, public cListener
{
  private:
    cModule *source = nullptr;
    cModule *sink = nullptr;
    cMessage *timer = nullptr;
    simsignal_t sentSignal = registerSignal("packetSent");
    simsignal_t receivedSignal = registerSignal("packetReceived");
    int sent = 0;
    int received = 0;
    int changes = 0;
    int64_t holdRemaining = 0;
    bool primary = true;

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            timer = new cMessage("acoustic access epoch");
        else if (stage == INITSTAGE_LAST) {
            if (!std::isfinite(par("epoch").doubleValue()) || !std::isfinite(par("minimumDelivery").doubleValue()) ||
                simtime_t(par("epoch")) <= SIMTIME_ZERO || par("minimumDelivery").doubleValue() < 0 ||
                par("minimumDelivery").doubleValue() > 1 || par("holdDownEpochs").intValue() < 0)
                throw cRuntimeError("Invalid acoustic access controller configuration");
            source = getModuleByPath(par("sourceModule"));
            sink = getModuleByPath(par("sinkModule"));
            if (!source || !sink || source == sink)
                throw cRuntimeError("Acoustic controller requires distinct source and sink modules");
            source->subscribe(sentSignal, this);
            sink->subscribe(receivedSignal, this);
            scheduleAfter(par("epoch"), timer);
        }
    }
    virtual void receiveSignal(cComponent *component, simsignal_t signal, cObject *, cObject *) override
    {
        Enter_Method_Silent();
        if (component == source && signal == sentSignal)
            sent++;
        if (component == sink && signal == receivedSignal)
            received++;
    }
    virtual void handleMessage(cMessage *msg) override
    {
        if (msg != timer)
            throw cRuntimeError("Unexpected acoustic controller message");
        if (sent > 0) {
            bool next = static_cast<double>(received) / sent >= par("minimumDelivery").doubleValue();
            if (!primary && next && holdRemaining > 0) {
                holdRemaining--;
                next = holdRemaining == 0;
            }
            if (primary && !next)
                holdRemaining = par("holdDownEpochs").intValue();
            if (next != primary) {
                changes++;
                EV_INFO << "Acoustic access changed to " << (next ? "primary" : "secondary")
                        << " after " << received << " receptions from " << sent << " submissions" << endl;
            }
            primary = next;
        }
        sent = received = 0;
        scheduleAfter(par("epoch"), timer);
    }
    virtual void finish() override
    {
        recordScalar("modeChanges", changes);
        recordScalar("primary", primary);
        SimpleModule::finish();
    }
  public:
    bool usePrimary() const { return primary; }
    virtual ~AdaptiveAcousticAccess()
    {
        unsubscribeAll();
        cancelAndDelete(timer);
    }
};

Define_Module(AdaptiveAcousticAccess);

static cNEDValue nedf_acousticPrimary(cComponent *context, cNEDValue argv[], int)
{
    auto network = context->getSimulation()->getSystemModule();
    return check_and_cast<AdaptiveAcousticAccess *>(network->getModuleByPath(argv[0].stringValue()))->usePrimary();
}

Define_NED_Function2(nedf_acousticPrimary, "bool acousticPrimary(string controller)", "wireless",
        "Current local feedback decision of an AdaptiveAcousticAccess controller.");

} // namespace inet
