//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <deque>
#include <list>
#include <memory>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::automotive {

class AutomotiveEcu : public ApplicationBase, public TransparentProtocolRegistrationListener, public cListener
{
  private:
    enum Kind { FOREGROUND, BACKGROUND, PERIODIC };
    struct Job {
        long id;
        Kind kind;
        std::unique_ptr<Packet> packet;
        intval_t priority;
        simtime_t released;
        simtime_t remaining;
        simtime_t deadline;
        bool started = false;
        bool missed = false;
    };

    // The head owns the processor. The other jobs are in dispatch order.
    std::list<Job> jobs;
    std::deque<Job> output;
    long nextJobId = 0;
    size_t capacity = 0;
    size_t outputCapacity = 0;
    bool preemptive = false;
    simtime_t period;
    simtime_t outputTime;
    opp_component_ptr<cModule> backgroundSignalSource;
    cMessage *periodTimer = nullptr;
    cMessage *completionTimer = nullptr;
    cMessage *deadlineTimer = nullptr;
    cMessage *outputTimer = nullptr;

    static std::string getPayloadHex(const Job& job)
    {
        // The eight command bytes may be followed by Ethernet padding.
        // Inspect only the prefix, without serializing unrelated chunk types.
        if (job.kind != FOREGROUND || job.packet->getDataLength() == b(0))
            return "none";
        const auto length = std::min(job.packet->getDataLength(), b(B(8)));
        const auto data = dynamicPtrCast<const BytesChunk>(job.packet->peekAtFront(length));
        if (!data)
            return "none";
        const char *hex = "0123456789abcdef";
        std::string result;
        for (auto byte : data->getBytes()) {
            result += hex[byte >> 4];
            result += hex[byte & 15];
        }
        return result;
    }

    void trace(const char *event, const Job& job)
    {
        auto remaining = !jobs.empty() && &job == &jobs.front() && completionTimer->isScheduled()
                         ? completionTimer->getArrivalTime() - simTime() : job.remaining;
        EV_INFO << "ECU event=" << event << " job=" << job.id
                << " kind=" << (job.kind == FOREGROUND ? "foreground" : job.kind == BACKGROUND ? "background" : "periodic")
                << " treeId=" << (job.packet ? job.packet->getTreeId() : -1)
                << " data=" << getPayloadHex(job) << " remaining=" << remaining.str()
                << " deadline=" << job.deadline.str() << " t=" << simTime().str() << endl;
    }

    void updateDeadlineTimer()
    {
        simtime_t next = SimTime::getMaxTime();
        for (const auto& job : jobs)
            if (!job.missed && job.deadline > SIMTIME_ZERO)
                next = std::min(next, job.deadline);
        if (next == SimTime::getMaxTime())
            cancelEvent(deadlineTimer);
        else if (!deadlineTimer->isScheduled() || deadlineTimer->getArrivalTime() != next)
            rescheduleAt(next, deadlineTimer);
    }

    void dispatch()
    {
        auto& job = jobs.front();
        trace(job.started ? "resume" : "start", job);
        job.started = true;
        scheduleAfter(job.remaining, completionTimer);
    }

    void releaseJob(Kind kind, Packet *packet = nullptr)
    {
        const bool foreground = kind == FOREGROUND;
        simtime_t deadline = par(foreground ? "deadline" : "backgroundDeadline");
        Job job{++nextJobId, kind, std::unique_ptr<Packet>(packet),
                par(foreground ? "priority" : "backgroundPriority").intValue(), simTime(),
                par(foreground ? "executionTime" : "backgroundExecutionTime"),
                deadline > SIMTIME_ZERO ? simTime() + deadline : SIMTIME_ZERO};
        trace("release", job);
        emit(registerSignal("ecuReleased"), job.id, foreground ? job.packet.get() : nullptr);
        if (jobs.size() >= capacity) {
            trace("drop", job);
            emit(registerSignal("ecuDropped"), job.id);
            return;
        }
        bool idle = jobs.empty();
        auto pos = jobs.begin();
        if (!idle && !preemptive)
            ++pos;
        while (pos != jobs.end() && pos->priority <= job.priority)
            ++pos;
        if (!idle && pos == jobs.begin()) {
            auto& running = jobs.front();
            running.remaining = completionTimer->getArrivalTime() - simTime();
            cancelEvent(completionTimer);
            trace("preempt", running);
            emit(registerSignal("ecuPreempted"), running.id);
        }
        jobs.insert(pos, std::move(job));
        if (idle)
            emit(registerSignal("ecuBusy"), true);
        if (!completionTimer->isScheduled())
            dispatch();
        updateDeadlineTimer();
    }

    void completeJob()
    {
        auto job = std::move(jobs.front());
        jobs.pop_front();
        job.remaining = SIMTIME_ZERO;
        trace("finish", job);
        emit(registerSignal("ecuCompleted"), job.id);
        emit(registerSignal("ecuResponseTime"), simTime() - job.released);
        if (job.kind == FOREGROUND) {
            if (output.size() >= outputCapacity) {
                trace("drop", job);
                emit(registerSignal("ecuDropped"), job.id);
            }
            else {
                output.push_back(std::move(job));
                if (output.size() == 1)
                    scheduleAfter(outputTime, outputTimer);
            }
        }
        if (jobs.empty())
            emit(registerSignal("ecuBusy"), false);
        else
            dispatch();
        updateDeadlineTimer();
    }

    void stop()
    {
        cancelEvent(periodTimer);
        cancelEvent(deadlineTimer);
        cancelEvent(outputTimer);
        auto abort = [this](const Job& job) {
            trace("abort", job);
            emit(registerSignal("ecuAborted"), job.id);
        };
        for (const auto& job : jobs)
            abort(job);
        for (const auto& job : output)
            abort(job);
        cancelEvent(completionTimer);
        jobs.clear();
        output.clear();
        emit(registerSignal("ecuBusy"), false);
    }

  protected:
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            for (auto name : {"executionTime", "deadline", "backgroundExecutionTime", "backgroundDeadline", "period", "startTime", "outputTime"})
                if (!std::isfinite(par(name).doubleValue()) || par(name).doubleValue() < 0)
                    throw cRuntimeError("%s must be a nonnegative finite time", name);
            if (par("capacity").intValue() <= 0 || par("outputCapacity").intValue() <= 0)
                throw cRuntimeError("ECU capacities must be positive");
            capacity = par("capacity").intValue();
            outputCapacity = par("outputCapacity").intValue();
            preemptive = par("preemptive");
            period = par("period");
            outputTime = par("outputTime");
            periodTimer = new cMessage("period");
            completionTimer = new cMessage("completion");
            deadlineTimer = new cMessage("deadline");
            outputTimer = new cMessage("output");
            // Free an output slot before accepting a simultaneous completion.
            // Completion exactly at the deadline succeeds.
            outputTimer->setSchedulingPriority(-2);
            completionTimer->setSchedulingPriority(-1);
            deadlineTimer->setSchedulingPriority(1);
            emit(registerSignal("ecuBusy"), false);
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER && !par("backgroundSignalSourceModule").stdstringValue().empty()) {
            backgroundSignalSource = getModuleFromPar<cModule>(par("backgroundSignalSourceModule"), this);
            backgroundSignalSource->subscribe("linFrame", this);
        }
    }

    cGate *getRegistrationForwardingGate(cGate *sourceGate) override
    {
        if (sourceGate == gate("in"))
            return gate("out");
        if (sourceGate == gate("out"))
            return gate("in");
        return nullptr;
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *, cObject *) override
    {
        Enter_Method_Silent();
        // A subscription on a compound module covers each LIN bus below it.
        if (isUp())
            releaseJob(BACKGROUND);
    }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (message == periodTimer) {
            releaseJob(PERIODIC);
            scheduleAfter(period, periodTimer);
        }
        else if (message == completionTimer)
            completeJob();
        else if (message == deadlineTimer) {
            for (auto& job : jobs)
                if (!job.missed && job.deadline == simTime()) {
                    job.missed = true;
                    trace("miss", job);
                    emit(registerSignal("ecuDeadlineMissed"), job.id);
                }
            updateDeadlineTimer();
        }
        else if (message == outputTimer) {
            auto& job = output.front();
            trace("send", job);
            emit(registerSignal("ecuSent"), job.id);
            emit(registerSignal("ecuLatency"), simTime() - job.released);
            send(job.packet.release(), "out");
            output.pop_front();
            if (!output.empty())
                scheduleAfter(outputTime, outputTimer);
        }
        else
            releaseJob(message->arrivedOn("in") ? FOREGROUND : BACKGROUND, check_and_cast<Packet *>(message));
    }

    void handleMessageWhenDown(cMessage *message) override
    {
        if (message->isSelfMessage())
            throw cRuntimeError("Unexpected timer while ECU is stopped");
        delete message;
    }

    void handleStartOperation(LifecycleOperation *operation) override
    {
        if (period > SIMTIME_ZERO)
            scheduleAfter(par("startTime"), periodTimer);
    }

    void handleStopOperation(LifecycleOperation *operation) override { stop(); }
    void handleCrashOperation(LifecycleOperation *operation) override { stop(); }

  public:
    ~AutomotiveEcu()
    {
        if (backgroundSignalSource)
            backgroundSignalSource->unsubscribe("linFrame", this);
        cancelAndDelete(periodTimer);
        cancelAndDelete(completionTimer);
        cancelAndDelete(deadlineTimer);
        cancelAndDelete(outputTimer);
    }
};

Define_Module(AutomotiveEcu);

} // namespace inet::automotive
