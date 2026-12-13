//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYFAULTLINK_H
#define __INET_FLEXRAYFAULTLINK_H

#include "inet/common/scenario/IScriptable.h"
#include "inet/physicallayer/wired/common/WireJunction.h"
#include "inet/physicallayer/wired/flexray/FlexRayWireSignal.h"

namespace inet::flexray {

/**
 * Two-port FlexRay wire link supporting scripted outages and single-bit frame corruption.
 *
 * Extends `WireJunction` with `IScriptable` commands (`<set-link-state>` and
 * `<corrupt-next-frame>`) for fault-injection testing.
 */
class INET_API FlexRayFaultLink : public physicallayer::WireJunction, public IScriptable
{
  protected:
    /// True when the link forwards incoming signals; false drops new transmissions.
    bool enabled = true;
    /// True when the next matching frame on @ref armedIngressPort will have one bit inverted.
    bool corruptionArmed = false;
    /// Ingress port index (`0` or `1`) armed for single-bit corruption.
    int armedIngressPort = -1;
    /// Zero-based bit index within the encoded @ref FlexRayWireSignal to flip.
    int armedBitIndex = -1;
    /// Signal emitted with `1` or `0` when @ref enabled changes.
    simsignal_t linkStateChangedSignal = -1;
    /// Signal emitted with the corrupted bit index when a frame bit is flipped.
    simsignal_t frameCorruptedSignal = -1;

    /// Initializes the two-port junction, initial enabled state, and fault signals.
    void initialize() override;

    /**
     * Applies link outage dropping or armed bit corruption before forwarding via `WireJunction`.
     * @param msg Arriving wire packet or transmission update.
     */
    void handleMessage(cMessage *msg) override;

    /**
     * Handles `<set-link-state>` and `<corrupt-next-frame>` scenario commands.
     * @param node XML command element from `ScenarioManager`.
     */
    void processCommand(const cXMLElement& node) override;
};

} // namespace inet::flexray

#endif
