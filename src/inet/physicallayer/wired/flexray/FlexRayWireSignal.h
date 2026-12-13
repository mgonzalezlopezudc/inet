//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYWIRESIGNAL_H
#define __INET_FLEXRAYWIRESIGNAL_H

#include "inet/clock/contract/ClockTime.h"
#include "inet/common/packet/Packet.h"

namespace inet::flexray {

/**
 * Wire-level packet representing an encoded FlexRay communication element or driven-low interval.
 *
 * An active star forwarding a frame already in progress advances @ref encodingOffset
 * into its bit encoding so receivers preserve bit alignment.
 */
class INET_API FlexRayWireSignal : public cPacket
{
  public:
    /// Encoded wire bit sequence (`false` = dominant/low, `true` = recessive/high).
    std::vector<bool> bits;
    /// Number of leading dominant transmission start sequence (TSS) bits; `0` for non-frame low intervals.
    int tssBits = 0;
    /// Bit index where the frame end sequence (FES) begins.
    int frameEndBit = 0;
    /// True if this signal carries a dynamic frame with a trailing DTS bit.
    bool dynamic = false;
    /// Total nominal encoded duration of the complete bit stream.
    simtime_t encodingDuration;
    /// Elapsed offset into @ref encodingDuration when relayed mid-frame by an active star.
    simtime_t encodingOffset;

    /**
     * Constructs a wire signal packet with scheduling priority `-20`.
     * @param name Optional OMNeT++ packet name.
     */
    explicit FlexRayWireSignal(const char *name = nullptr) : cPacket(name) { setSchedulingPriority(-20); }

    /**
     * Creates a polymorphic copy of this wire signal.
     * @return Newly allocated copy of this @ref FlexRayWireSignal.
     */
    FlexRayWireSignal *dup() const override { return new FlexRayWireSignal(*this); }

    /**
     * Returns true if this signal carries an encoded FlexRay frame rather than a low pulse.
     * @return True when @ref tssBits is non-zero.
     */
    bool isFrame() const { return tssBits != 0; }
};

/**
 * Control or transmission command sent from `FlexRayController` to `FlexRayPhy`.
 */
class FlexRayPhyCommand : public cPacket
{
  public:
    /**
     * Command kind issued by the controller to the PHY.
     */
    enum Kind {
        /// Transmit an encapsulated FlexRay frame packet.
        FRAME,
        /// Drive the wire low for @ref lowBits bit times (wakeup symbol or CAS).
        LOW,
        /// Abort any ongoing local wire transmission immediately.
        ABORT,
        /// Enable the local bus driver for transmission and normal reception.
        ENABLE_DRIVER,
        /// Update wakeup and CAS low-pulse timing thresholds on the PHY.
        CONFIGURE_WAKEUP,
        /// Stop monitoring for wakeup collisions during transmission.
        STOP_WAKEUP_MONITOR
    };

    /// Command type to execute.
    Kind command;
    /// Number of TSS bits to prepend when @ref command is @ref FRAME.
    int tssBits = 0;
    /// Post-transmission blind duration in bit times (`gdIgnoreAfterTx`).
    int ignoreAfterTx = 0;
    /// True for dynamic segment frame transmissions.
    bool dynamic = false;
    /// Duration in bit times of a @ref LOW interval command.
    int lowBits = 0;
    /// Minimum local clock stop time for dynamic frame transmissions.
    clocktime_t stopTime;
    /// True to monitor the wire for dominant collision during wakeup transmission.
    bool monitorCollision = false;
    /// Configured `gdWakeupRxLow` threshold in bit times.
    int wakeupRxLow = 40;
    /// Configured `gdWakeupRxIdle` threshold in bit times.
    int wakeupRxIdle = 40;
    /// Configured `gdWakeupRxWindow` bound in bit times.
    int wakeupRxWindow = 480;
    /// Configured `gdCASRxLowMax` threshold in bit times.
    int casRxLowMax = 97;

    /**
     * Constructs a PHY command packet of the given kind.
     * @param command Command kind to execute.
     */
    explicit FlexRayPhyCommand(Kind command) : cPacket("flexRayPhyCommand"), command(command) {}

    /**
     * Creates a polymorphic copy of this PHY command.
     * @return Newly allocated copy of this @ref FlexRayPhyCommand.
     */
    FlexRayPhyCommand *dup() const override { return new FlexRayPhyCommand(*this); }
};

/**
 * Physical-layer event notification sent from `FlexRayPhy` to `FlexRayController`.
 */
class FlexRayPhyEvent : public cPacket
{
  public:
    /**
     * Physical-layer indication event kind.
     */
    enum Kind {
        /// Wire activity began on an idle channel.
        START,
        /// Reference strobe sampled at the second BSS bit of a frame.
        REFERENCE,
        /// Valid 5-byte FlexRay frame header decoded (passes header CRC).
        HEADER,
        /// Complete FlexRay frame decoded; packet is encapsulated in this event.
        DECODED,
        /// Wire coding or overlap error prevented frame decoding.
        ERROR,
        /// Non-null transmitted frame reached its frame end bit on the wire.
        FRAME_SENT,
        /// Wire activity ended and the 11-bit channel idle delimiter began.
        IDLE_START,
        /// Channel remained idle for the full 11-bit idle delimiter.
        IDLE,
        /// Active wire element reached the 80-bit frame threshold (CHIRP).
        THRESHOLD,
        /// Dynamic trailing sequence (DTS) observed at the end of a dynamic frame.
        DTS,
        /// Driven-low wakeup collision interval ended on the wire.
        LOW_END,
        /// Wakeup pattern detected while the bus driver was asleep.
        REMOTE_WAKEUP,
        /// Wakeup pattern detected while the bus driver was awake.
        WAKEUP_PATTERN,
        /// Collision detected while transmitting a wakeup symbol.
        WAKEUP_COLLISION,
        /// Collision avoidance symbol (CAS) low pulse observed on the wire.
        CAS
    };

    /// Indication event kind.
    Kind event;
    /// Simulation time associated with the event or signal start.
    simtime_t start;
    /// Local clock timestamp of the frame reference strobe, when applicable.
    clocktime_t reference;
    /// Optional diagnostic reason string for @ref ERROR events.
    const char *reason = nullptr;

    /**
     * Constructs a PHY event indication with scheduling priority `-5`.
     * @param event Indication event kind.
     */
    explicit FlexRayPhyEvent(Kind event) : cPacket("flexRayPhyEvent"), event(event) { setSchedulingPriority(-5); }

    /**
     * Creates a polymorphic copy of this PHY event.
     * @return Newly allocated copy of this @ref FlexRayPhyEvent.
     */
    FlexRayPhyEvent *dup() const override { return new FlexRayPhyEvent(*this); }
};

} // namespace inet::flexray

#endif
