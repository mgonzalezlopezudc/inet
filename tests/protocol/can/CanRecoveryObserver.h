//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CAN_RECOVERY_OBSERVER_H
#define __INET_CAN_RECOVERY_OBSERVER_H

#include <algorithm>

#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/physicallayer/wired/can/CanPhy.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

// Both fixtures run one simulation and put this observer on the recovering ECU.
struct RecoveryTrace
{
    omnetpp::simtime_t restart;
    omnetpp::simtime_t lastOccurrence;
    omnetpp::simtime_t lastAck;
    int occurrences = 0;
    int peerAcks = 0;
};

static RecoveryTrace recovery;

class RecoveryObserver : public inet::physicallayer::CanPhy
{
  protected:
    void handleMessage(omnetpp::cMessage *message) override
    {
        using namespace inet::physicallayer;
        using namespace omnetpp;
        auto *signal = dynamic_cast<CanSignal *>(message);
        if (signal && message->arrivedOn("upperLayerIn") && signal->getSignalType() == CAN_SIG_PORT_CONFIG &&
            signal->getBusOffRestartRequested()) {
            if (recovery.restart != SIMTIME_ZERO || signal->getErrorState() != inet::can::CAN_BUS_OFF)
                throw cRuntimeError("Expected one restart request while bus-off");
            recovery.restart = simTime();
        }
        if (signal && message->arrivedOn("phys$i") && signal->getSignalType() == CAN_SIG_RECESSIVE_SEQ) {
            // At 500 kbit/s the error flag, delimiter and intermission take
            // 17 bits. Each subsequent idle group or acknowledged frame
            // contributes 11 recessive bits. A peer ACK ends the busy part.
            const auto idle = SimTime(22, SIMTIME_US);
            const auto expected = recovery.occurrences == 0 ? recovery.restart + SimTime(34, SIMTIME_US) :
                    std::max(recovery.lastOccurrence, recovery.lastAck) + idle;
            if (recovery.restart == SIMTIME_ZERO || signal->getRecessiveOccurrences() != 1 ||
                simTime() != expected || recovery.occurrences >= 128)
                throw cRuntimeError("Recovery notification %d reported %d groups at %s, expected one at %s after restart at %s",
                        recovery.occurrences + 1, signal->getRecessiveOccurrences(), simTime().str().c_str(),
                        expected.str().c_str(), recovery.restart.str().c_str());
            ++recovery.occurrences;
            recovery.lastOccurrence = simTime();
        }
        CanPhy::handleMessage(message);
    }
};
Define_Module(RecoveryObserver);

#endif
