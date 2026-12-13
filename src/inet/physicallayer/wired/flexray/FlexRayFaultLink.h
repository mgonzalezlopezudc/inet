//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYFAULTLINK_H
#define __INET_FLEXRAYFAULTLINK_H

#include "inet/common/scenario/IScriptable.h"
#include "inet/physicallayer/wired/common/WireJunction.h"
#include "inet/physicallayer/wired/flexray/FlexRayWireSignal.h"

namespace inet::flexray {

class INET_API FlexRayFaultLink : public physicallayer::WireJunction, public IScriptable
{
  protected:
    bool enabled = true;
    bool corruptionArmed = false;
    int armedIngressPort = -1;
    int armedBitIndex = -1;
    simsignal_t linkStateChangedSignal = -1;
    simsignal_t frameCorruptedSignal = -1;

    void initialize() override;
    void handleMessage(cMessage *msg) override;
    void processCommand(const cXMLElement& node) override;
};

} // namespace inet::flexray

#endif
