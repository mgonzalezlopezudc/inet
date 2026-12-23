// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __INET_CAN_OBSERVED_BUS_H
#define __INET_CAN_OBSERVED_BUS_H

#include "inet/physicallayer/wired/can/CanBus.h"

// Expose the public pulse details to ProtocolTester as two values per port.
// These are calculated endpoints, reported when the bus schedules the pulse.
class CanObservedBus : public inet::physicallayer::CanBus, public omnetpp::cListener
{
    void initialize() override
    {
        CanBus::initialize();
        subscribe("canAckPulseScheduled", this);
    }

    void receiveSignal(omnetpp::cComponent *, omnetpp::simsignal_t, omnetpp::intval_t port, omnetpp::cObject *details) override
    {
        auto pulse = omnetpp::check_and_cast<inet::physicallayer::CanAckPulse *>(details);
        auto suffix = std::to_string(port);
        emit(registerSignal(("observedAckStart" + suffix).c_str()), pulse->start.dbl());
        emit(registerSignal(("observedAckEnd" + suffix).c_str()), pulse->end.dbl());
    }
};
Define_Module(CanObservedBus);
#endif
