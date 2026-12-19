//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>
#include <map>

#include "inet/applications/automotive/vehicle/BrakeCommand.h"
#include "inet/applications/canapp/CanApp.h"
#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet::automotive {

class BrakeCanApp : public can::CanApp, public cListener
{
  protected:
    opp_component_ptr<DenmService> denm;
    opp_component_ptr<ItsPosition> position;
    std::map<its::DenmActionId, int64_t> deadlinesMs;
    bool multiEvent = false;
    uint8_t decelerationTenths = 0;
    BrakeCommand command = {};

    void initialize(int stage) override
    {
        CanApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            multiEvent = par("multiEvent");
            if (frameFormat != can::CAN_CBFF && !(multiEvent && frameFormat == can::CAN_FBFF))
                throw cRuntimeError("Brake commands require Classical CAN base format or multi-event CAN FD base format");
            if (multiEvent) {
                double tenths = 10 * par("deceleration").doubleValue();
                if (!std::isfinite(tenths) || tenths < 1 || tenths > 127 || std::abs(tenths - std::round(tenths)) > 1e-8)
                    throw cRuntimeError("Expected deceleration in increments of 0.1 m/s² from 0.1 through 12.7");
                decelerationTenths = std::lround(tenths);
            }
        }
        else if (stage == INITSTAGE_LAST) {
            denm = getModuleFromPar<DenmService>(par("denmModule"), this);
            denm->subscribe("denmReceived", this);
            if (multiEvent) {
                position = getModuleFromPar<ItsPosition>(denm->par("positionModule"), denm);
                denm->subscribe("denmExpired", this);
            }
        }
    }

    std::vector<uint8_t> buildPayloadBytes(uint16_t len, can::CanFrameFormat fmt, uint16_t dlc) override
    {
        return multiEvent ? command.encode() : CanApp::buildPayloadBytes(len, fmt, dlc);
    }

    void handleMessageWhenDown(cMessage *message) override
    {
        if (message->isSelfMessage())
            throw cRuntimeError("Unexpected timer while brake CAN application is stopped");
        // The bus may still deliver frames from other ECUs while this app is down.
        delete message;
    }

    void receiveSignal(cComponent *, simsignal_t, intval_t, cObject *details) override
    {
        Enter_Method_Silent();
        // The actuator already has the absolute deadline, even if CAN is down.
        deadlinesMs.erase(check_and_cast<DenmService::Expiration *>(details)->actionId);
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (!multiEvent && !isUp())
            return;
        const auto packet = check_and_cast<const Packet *>(value);
        const auto warning = its::Denm::decode(packet->peekDataAsBytes()->getBytes());
        const bool withdrawal = warning.cancellation || warning.cause != 99 || warning.subCause != 1;
        if (!multiEvent) {
            if (numSent != 0 || withdrawal)
                return;
        }
        else {
            const auto nowMs = simTime().inUnit(SIMTIME_MS);
            const auto detectionMs = position->toSimulationTime(warning.detectionTime).inUnit(SIMTIME_MS);
            // An accepted DENM update can change the cause under the same ID.
            // A non-braking replacement withdraws the previous brake request.
            if (withdrawal) {
                if (!deadlinesMs.erase(warning.actionId))
                    return;
            }
            else
                deadlinesMs[warning.actionId] = detectionMs + 1000LL * warning.validityDuration;
            // The DENM service runs independently. Keep its accepted state
            // current while this CAN application cannot transmit.
            if (!isUp())
                return;

            // Every action requests the same braking magnitude. Keeping the last
            // expiry makes the state self-contained if a scheduled slot skips a write.
            int64_t expiresMs = nowMs;
            for (auto it = deadlinesMs.begin(); it != deadlinesMs.end();) {
                if (it->second <= nowMs)
                    it = deadlinesMs.erase(it);
                else {
                    expiresMs = std::max(expiresMs, it->second);
                    ++it;
                }
            }
            if (nowMs < 0 || nowMs > UINT32_MAX || expiresMs - nowMs > UINT16_MAX)
                throw cRuntimeError("Brake command needs a 32-bit simulation time and 16-bit remaining validity in ms");
            command = {static_cast<uint8_t>(numSent + 1), static_cast<uint32_t>(nowMs),
                       static_cast<uint16_t>(expiresMs - nowMs), deadlinesMs.empty() ? uint8_t(0) : decelerationTenths,
                       withdrawal};
            EV_INFO << "BrakeCommand time=" << simTime().str() << " action=" << warning.actionId.stationId
                    << "/" << warning.actionId.sequenceNumber << " serial=" << unsigned(command.serial)
                    << " generationMs=" << nowMs << " detectionMs=" << detectionMs << " expiresMs=" << expiresMs
                    << " cancel=" << int(command.cancellation) << " deceleration=" << command.decelerationTenths / 10.0
                    << " active=" << deadlinesMs.size() << endl;
            emit(registerSignal("brakeCommandSerial"), static_cast<long>(command.serial), value);
            emit(registerSignal("brakeActionCount"), static_cast<long>(deadlinesMs.size()));
        }
        sendCanFrame(false, false);
        emit(registerSignal("brakeCommand"), 1L);
    }

  public:
    ~BrakeCanApp() override
    {
        if (denm) {
            denm->unsubscribe("denmReceived", this);
            if (multiEvent)
                denm->unsubscribe("denmExpired", this);
        }
    }
};

Define_Module(BrakeCanApp);

} // namespace inet::automotive
