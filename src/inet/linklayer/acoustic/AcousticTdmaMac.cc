// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/linklayer/acoustic/AcousticTdmaMac.h"

#include <cmath>
#include <sstream>

#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/acoustic/AcousticSlotTiming.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericRadio.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"

namespace inet {

using namespace inet::physicallayer;
using namespace inet::units::values;

Define_Module(AcousticTdmaMac);

AcousticTdmaMac::~AcousticTdmaMac()
{
    cancelAndDelete(accessTimer);
}

void AcousticTdmaMac::initialize(int stage)
{
    AckingMac::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        epoch = AcousticSlotTiming::readTime(par("epoch"));
        slotDuration = AcousticSlotTiming::readTime(par("slotDuration"));
        guard = AcousticSlotTiming::readTime(par("guard"));
        slots = par("slotCount").intValue();
        slot = par("assignedSlot").intValue();
        auto mtu = par("mtu").intValue();
        if (epoch < SIMTIME_ZERO || slotDuration <= SIMTIME_ZERO || guard < SIMTIME_ZERO ||
            guard > slotDuration || slots <= 0 || slot < 0 || slot >= slots ||
            useAck || fullDuplex || headerLength != 23 || !std::isfinite(bitrate) || bitrate <= 0 ||
            mtu <= 0 || mtu > UINT16_MAX)
            throw cRuntimeError("Invalid slotted acoustic access configuration");
        auto radioModule = check_and_cast<GenericRadio *>(radio);
        std::istringstream switching(radioModule->par("switchingTimes").stringValue());
        std::string unit;
        double value;
        switching >> unit;
        int count = 0;
        while (switching >> value) {
            if (value != 0 || !std::isfinite(value))
                throw cRuntimeError("Slotted acoustic access requires zero radio switching times");
            count++;
        }
        if (count != IRadio::RADIO_MODE_SWITCHING * IRadio::RADIO_MODE_SWITCHING ||
            !switching.eof() || (unit != "s" && unit != "ms" && unit != "ns"))
            throw cRuntimeError("Invalid radio switching-time matrix");
        auto transmitter = check_and_cast<GenericTransmitter *>(radioModule->getSubmodule("transmitter"));
        double radioBitrate = transmitter->par("bitrate").doubleValue();
        simtime_t preamble = transmitter->par("preambleDuration");
        auto phyBits = transmitter->par("headerLength").intValue();
        auto maximumBytes = mtu + headerLength;
        if (radioBitrate != bitrate || preamble < SIMTIME_ZERO || phyBits < 0)
            throw cRuntimeError("Invalid slotted acoustic transmitter configuration");
        // GenericTransmitter quantizes the header and data airtimes separately.
        if (preamble + SimTime(phyBits / bitrate) + SimTime(8.0 * maximumBytes / bitrate) > slotDuration - guard)
            throw cRuntimeError("Maximum acoustic frame exceeds its slot and guard");
        accessTimer = new cMessage("acoustic slot");
        accessTimer->setSchedulingPriority(1);
    }
}

void AcousticTdmaMac::scheduleAccess()
{
    if (stopping || accessTimer->isScheduled() || !currentTxFrame || transmitting)
        return;
    auto index = AcousticSlotTiming::nextIndex(simTime().raw(), epoch.raw(), slotDuration.raw(), lastSlot, slots, slot);
    if (index) {
        scheduledSlot = *index;
        scheduleAt(AcousticSlotTiming::timeOf(epoch.raw(), slotDuration.raw(), *index), accessTimer);
    }
}

void AcousticTdmaMac::handleUpperPacket(Packet *packet)
{
    if (currentTxFrame)
        throw cRuntimeError("Acoustic slot already owns a packet");
    currentTxFrame = packet;
    auto bitrateRequest = packet->findTag<SignalBitrateReq>();
    if (bitrateRequest && bitrateRequest->getDataBitrate() != bps(bitrate))
        throw cRuntimeError("Slotted acoustic access requires the configured packet bitrate");
    if (packet->getDataLength() > B(par("mtu").intValue())) {
        PacketDropDetails details;
        details.setReason(PACKET_TOO_BIG);
        dropCurrentTxFrame(details);
    }
    scheduleAccess();
}

void AcousticTdmaMac::handleCanPullPacketChanged(const cGate *)
{
    Enter_Method("handleCanPullPacketChanged");
    if (stopping || acquiring)
        return;
    acquiring = true;
    while (!stopping && !currentTxFrame && canDequeuePacket())
        handleUpperPacket(dequeuePacket());
    acquiring = false;
}

void AcousticTdmaMac::handleSelfMessage(cMessage *message)
{
    if (message != accessTimer) {
        AckingMac::handleSelfMessage(message);
        return;
    }
    lastSlot = scheduledSlot;
    scheduledSlot = -1;
    if (!currentTxFrame || stopping)
        return;
    if (transmitting || radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING) {
        scheduleAccess();
        return;
    }
    transmitting = true;
    startTransmitting();
}

void AcousticTdmaMac::receiveSignal(cComponent *, simsignal_t signalID, intval_t value, cObject *)
{
    Enter_Method("%s", cComponent::getSignalName(signalID));
    if (signalID != IRadio::transmissionStateChangedSignal)
        return;
    auto next = static_cast<IRadio::TransmissionState>(value);
    bool completed = transmitting && transmissionState == IRadio::TRANSMISSION_STATE_TRANSMITTING &&
                     next == IRadio::TRANSMISSION_STATE_IDLE;
    transmissionState = next;
    if (completed) {
        transmitting = false;
        deleteCurrentTxFrame();
        radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
        if (!stopping && canDequeuePacket())
            handleCanPullPacketChanged(gate(upperLayerInGateId));
    }
}

void AcousticTdmaMac::handleStartOperation(LifecycleOperation *operation)
{
    stopping = false;
    MacProtocolBase::handleStartOperation(operation);
    if (canDequeuePacket())
        handleCanPullPacketChanged(gate(upperLayerInGateId));
}

void AcousticTdmaMac::handleStopOperation(LifecycleOperation *operation)
{
    stopping = true;
    cancelEvent(accessTimer);
    transmitting = false;
    AckingMac::handleStopOperation(operation);
}

void AcousticTdmaMac::handleCrashOperation(LifecycleOperation *operation)
{
    stopping = true;
    cancelEvent(accessTimer);
    transmitting = false;
    AckingMac::handleCrashOperation(operation);
}

} // namespace inet
