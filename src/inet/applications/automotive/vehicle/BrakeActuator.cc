//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/automotive/vehicle/BrakeCommand.h"
#include "inet/applications/flexray/FlexRayDemoApp.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/sumo/SumoMobility.h"

namespace inet::automotive {

// All transport adapters use the same command ordering and control law.
// The timer and speed request belong to the receiving application module.
class BrakeControl
{
  private:
    cSimpleModule *owner;
    opp_component_ptr<SumoMobility> mobility;
    cMessage *timer = nullptr;
    simtime_t interval;
    simtime_t start;
    double initialSpeed = 0;
    std::optional<BrakeCommand> latest;
    bool active = false;

    void updateTarget()
    {
        const auto expiry = SimTime(latest->expirationMs(), SIMTIME_MS);
        if (simTime() >= expiry || !mobility || !mobility->hasLiveSample()) {
            release("expiry");
            return;
        }
        // A cap for the next controller tick, referenced to the initial speed.
        // SUMO still constrains the actual acceleration and the submission time.
        const auto next = std::min(expiry, simTime() + interval);
        double reduction = (next - start).dbl() * latest->decelerationTenths / 10.0;
        mobility->requestSpeedLimit(owner, std::max(0.0, initialSpeed - reduction));
        owner->rescheduleAt(next, timer);
    }

  public:
    explicit BrakeControl(cSimpleModule *owner) : owner(owner) {}
    ~BrakeControl() { owner->cancelAndDelete(timer); }

    void initialize(SumoMobility *target)
    {
        mobility = target;
        interval = owner->par("controlInterval");
        if (interval <= SIMTIME_ZERO)
            throw cRuntimeError("Brake controller interval must be positive");
        timer = new cMessage("brakeControl");
    }

    void release(const char *reason)
    {
        if (active) {
            active = false;
            owner->cancelEvent(timer);
            if (mobility)
                mobility->releaseSpeedLimit(owner);
            owner->emit(cComponent::registerSignal("brakeReleased"), 1L);
            EV_INFO << "BrakeRelease time=" << simTime().str() << " serial=" << unsigned(latest->serial)
                    << " generationMs=" << latest->generationMs << " reason=" << reason << endl;
        }
        // Keep latest across expiry and lifecycle changes. A repeated FlexRay
        // slot or a late redundant copy must never restart an old command.
    }

    bool handleTimer(cMessage *message)
    {
        if (message != timer)
            return false;
        updateTarget();
        return true;
    }

    void receive(Packet& packet, const char *path, int channel = -1, int slot = 0)
    {
        const auto candidate = BrakeCommand::decode(packet.peekDataAsBytes()->getBytes());
        if (!candidate || !mobility || !mobility->hasLiveSample())
            return;
        const auto& command = *candidate;
        if (latest && command.generationMs == latest->generationMs && command.serial == latest->serial)
            return;
        const auto nowMs = simTime().inUnit(SIMTIME_MS);
        const char *disposition;
        if (command.generationMs > nowMs)
            disposition = "future";
        else if (latest && !command.isNewerThan(*latest))
            disposition = "stale";
        else {
            latest = command;
            if (command.decelerationTenths == 0) {
                disposition = "cancel";
                release("cancel");
            }
            else if (command.expirationMs() <= nowMs) {
                disposition = "expired";
                release("expiry");
            }
            else {
                disposition = active ? "update" : "apply";
                if (!active) {
                    active = true;
                    start = simTime();
                    initialSpeed = mobility->getCurrentVelocity().length();
                    owner->emit(cComponent::registerSignal("brakeApplied"), 1L);
                }
                updateTarget();
            }
            if (command.decelerationTenths == 0 || command.expirationMs() > nowMs)
                owner->emit(cComponent::registerSignal("brakeSerial"), static_cast<long>(command.serial), &packet);
        }
        EV_INFO << "BrakeActuation time=" << simTime().str() << " serial=" << unsigned(command.serial)
                << " generationMs=" << command.generationMs << " expiresMs=" << command.expirationMs()
                << " deceleration=" << command.decelerationTenths / 10.0 << " disposition=" << disposition
                << " path=" << path
                << (channel < 0 ? "" : opp_stringf(" channel=%c slot=%d", 'A' + channel, slot)) << endl;
    }
};

class BrakeCommandSink : public ApplicationBase
{
  protected:
    BrakeControl control{this};

    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            control.initialize(getModuleFromPar<SumoMobility>(par("mobilityModule"), this));
    }

    void handleStartOperation(LifecycleOperation *operation) override {}
    void handleStopOperation(LifecycleOperation *operation) override { control.release("stop"); }
    void handleCrashOperation(LifecycleOperation *operation) override { control.release("crash"); }

    void handleMessageWhenDown(cMessage *message) override
    {
        if (message->isSelfMessage())
            throw cRuntimeError("Unexpected timer while brake actuator is stopped");
        EV_INFO << "Discarding brake command while actuator is stopped" << endl;
        delete message;
    }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (!control.handleTimer(message)) {
            std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
            control.receive(*packet, par("transport").stringValue());
        }
    }
};

Define_Module(BrakeCommandSink);

class BrakeActuator : public flexray::FlexRayDemoApp
{
  protected:
    opp_component_ptr<SumoMobility> mobility;
    cMessage *release = nullptr;
    BrakeControl control{this};
    bool multiEvent = false;
    int brakeSlot = 3;
    int brakeChannel = 0;

    void initialize(int stage) override
    {
        FlexRayDemoApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
            multiEvent = par("multiEvent");
            brakeSlot = par("brakeSlot");
            brakeChannel = par("brakeChannel");
            if (brakeSlot < 1 || brakeSlot > 2047 || brakeChannel < -1 || brakeChannel > 1)
                throw cRuntimeError("Invalid brake slot or channel");
            if (multiEvent)
                control.initialize(mobility);
            if (par("holdTime").doubleValue() <= 0)
                throw cRuntimeError("Brake hold time must be positive");
        }
    }

    void clearBrake()
    {
        if (release && release->isScheduled()) {
            cancelEvent(release);
            mobility->releaseSpeedLimit(this);
        }
    }

    void handleStopOperation(LifecycleOperation *operation) override
    {
        control.release("stop");
        clearBrake();
        FlexRayDemoApp::handleStopOperation(operation);
    }

    void handleCrashOperation(LifecycleOperation *operation) override
    {
        control.release("crash");
        clearBrake();
        FlexRayDemoApp::handleCrashOperation(operation);
    }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (control.handleTimer(message))
            return;
        if (release && message == release) {
            mobility->releaseSpeedLimit(this);
            return;
        }
        if (!release && message->arrivedOn("flexrayIn")) {
            if (auto packet = dynamic_cast<Packet *>(message)) {
                const auto& ind = packet->getTag<flexray::FlexRayInd>();
                if ((brakeChannel == -1 || ind->getChannel() == brakeChannel) && ind->getSlotId() == brakeSlot && mobility->hasLiveSample()) {
                    if (multiEvent)
                        control.receive(*packet, "FlexRay", ind->getChannel(), ind->getSlotId());
                    else {
                        auto data = packet->peekDataAsBytes();
                        const auto& bytes = data->getBytes();
                        if (bytes.size() >= 8 && std::all_of(bytes.begin(), bytes.begin() + 8, [](uint8_t b) { return b == 170; })) {
                            mobility->requestSpeedLimit(this, 0);
                            emit(registerSignal("brakeApplied"), 1L);
                            release = new cMessage("releaseBrake");
                            scheduleAfter(par("holdTime"), release);
                        }
                    }
                }
            }
        }
        FlexRayDemoApp::handleMessageWhenUp(message);
    }

  public:
    ~BrakeActuator() override { cancelAndDelete(release); }
};

Define_Module(BrakeActuator);

} // namespace inet::automotive
