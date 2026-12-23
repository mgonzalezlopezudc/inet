//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CAN_OBSERVED_PHY_H
#define __INET_CAN_OBSERVED_PHY_H

#include "inet/physicallayer/wired/can/CanPhy.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

// Observe an error indication delivered to this PHY. For signed signals, a
// positive value denotes its own detection and a negative value another node's error.
class CanObservedPhy : public inet::physicallayer::CanPhy
{
  protected:
    void handleMessage(omnetpp::cMessage *message) override
    {
        using namespace inet::physicallayer;
        if (message->arrivedOn("phys$i")) {
            const auto *signal = omnetpp::check_and_cast<CanSignal *>(message);
            if (signal->getSignalType() == CAN_SIG_ACK_ERROR || signal->getSignalType() == CAN_SIG_ERROR_FRAME) {
                if (signal->isErrorDetector())
                    emit(registerSignal("observedDetectorActiveFlag"), signal->getActiveErrorFlag() ? 1L : 0L);
                emit(registerSignal("observedTxError"), signal->isErrorDetector() ? long(signal->getSignalType()) : -long(signal->getSignalType()));
                emit(registerSignal("observedErrorType"), long(signal->getErrorType()));
                emit(registerSignal("observedDetectorErrorType"), signal->isErrorDetector() ? long(signal->getErrorType()) : -long(signal->getErrorType()));
            }
        }
        CanPhy::handleMessage(message);
    }
};

Define_Module(CanObservedPhy);
#endif
