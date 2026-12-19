//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_DENMSERVICE_H
#define __INET_DENMSERVICE_H

#include <map>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/Ptr.h"
#include "inet/common/SimpleModule.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class ItsPosition;
class Packet;

namespace its { class DenmPacket; }

/**
 * ETSI Decentralized Environmental Notification Basic Service (DEN basic service) module.
 *
 * Implements ETSI TS 103 831 DENM origination (trigger, update, cancellation),
 * periodic repetition, validity expiration, and duplicate/obsolete filtering on
 * incoming GeoBroadcast DENMs over BTP-B.
 */
class INET_API DenmService : public SimpleModule, public BtpSocket::ICallback
{
  public:
    /// Full identity supplied as details with the existing sequence-number signal.
    struct Expiration : public cObject
    {
        its::DenmActionId actionId;
        explicit Expiration(its::DenmActionId id) : actionId(id) {}
    };

    /**
     * Application-supplied event parameters used to originate or update a DENM action.
     */
    struct Event
    {
        its::ReferencePosition position;                   ///< Geographic event position.
        GeoNetworkingArea area;                            ///< Target GeoBroadcast destination area.
        std::vector<its::RelativePosition> approachingPath; ///< Event trace points approaching the hazard.
        uint32_t validityDuration = its::Denm::defaultValidity; ///< Event validity duration in seconds.
        bool storeCarryForward = false;                    ///< Whether GeoNetworking store-carry-forward is requested.
        simtime_t repetitionInterval;                      ///< Interval between repeated transmissions (0 disables repetition).
        simtime_t repetitionDuration;                      ///< Total repetition window duration from submission.
        uint8_t cause = 94;                                ///< Stationary vehicle by default.
        uint8_t subCause = 2;                              ///< Vehicle breakdown by default.
    };

  protected:
    /**
     * State of an active or cancelled DENM action originated by this station.
     */
    struct OriginatedAction
    {
        its::Denm denm;                  ///< Latest DENM payload structure.
        GeoNetworkingArea area;          ///< Target GeoBroadcast destination area.
        bool storeCarryForward = false;  ///< Store-carry-forward flag for GeoNetworking.
        simtime_t expiration;            ///< Simulation time when the action expires.
        simtime_t repeatUntil;           ///< End time of the repetition window.
        simtime_t nextRepeat;            ///< Scheduled time of the next repetition (or max time).
        simtime_t repetitionInterval;    ///< Configured repetition interval.
        Ptr<const its::DenmPacket> pdu;  ///< Cached encoded DENM packet chunk.
    };

    /**
     * State of an accepted DENM action received from a peer station.
     */
    struct ReceivedAction
    {
        its::Denm denm;       ///< Most recent accepted DENM for this action ID.
        simtime_t expiration; ///< Simulation time when this received entry expires.
    };

    static const simsignal_t denmSubmittedSignal; ///< Emitted when an originated/repeated/cancelled DENM is submitted to BTP.
    static const simsignal_t denmReceivedSignal;  ///< Emitted when a non-duplicate, valid incoming DENM is accepted.
    static const simsignal_t denmExpiredSignal;   ///< Emitted with the action sequence number when a received DENM expires.
    ItsPosition *position = nullptr;              ///< Local geographic position and timestamp provider.
    BtpSocket socket;                             ///< BTP-B socket bound to the DENM port.
    cMessage *actionTimer = nullptr;              ///< Self-message timer driving expiration and repetition deadlines.
    uint32_t stationId = 0;                       ///< Originating ITS station identifier.
    uint16_t nextSequenceNumber = 0;              ///< Next candidate DENM sequence number for new actions.
    uint8_t stationType = 5;                      ///< Originating station TrafficParticipantType (5 = vehicle, 15 = RSU).
    uint8_t trafficClass = 0;                     ///< GeoNetworking traffic class for outgoing DENMs.
    std::map<its::DenmActionId, OriginatedAction> originated; ///< Active and cancelled actions originated by this station.
    std::map<its::DenmActionId, ReceivedAction> received;     ///< Accepted non-expired actions received from peer stations.

    /**
     * Returns the number of initialization stages required by DenmService.
     *
     * @return Total number of OMNeT++ initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Configures station parameters, action timer, and BTP socket binding.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Processes action expirations, scheduled DENM repetitions, and incoming BTP packets.
     *
     * @param message Action timer or BTP socket message.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Wraps an originated action PDU in a Packet and sends it via BTP and GeoBroadcast.
     *
     * @param action Originated DENM action state to transmit.
     */
    void submit(const OriginatedAction& action);

    /**
     * Decodes, validates, deduplicates, and stores an incoming DENM received over BTP-B.
     *
     * @param socket Receiving BTP socket.
     * @param packet Received DENM packet (ownership transferred to this callback).
     * @param indication BTP port indication metadata.
     */
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

    /**
     * Removes expired originated and received DENM entries and emits denmExpiredSignal.
     */
    void processExpiredActions();

    /**
     * Reschedules the action timer for the earliest pending expiration or repetition deadline.
     */
    void scheduleNextAction();

    /**
     * Configures repetition timing bounds on an originated action.
     *
     * @param action Originated action to configure.
     * @param interval Repetition interval.
     * @param duration Repetition duration.
     */
    void configureRepetition(OriginatedAction& action, simtime_t interval, simtime_t duration);

    /**
     * Applies event fields, encodes the PDU, and computes validity expiration for an originated action.
     *
     * @param action Originated action to update.
     * @param event Event description.
     */
    void setEvent(OriginatedAction& action, const Event& event);

    /**
     * Looks up an active, non-cancelled originated action by ID or throws if not found.
     *
     * @param actionId DENM action identifier.
     * @return Reference to the active OriginatedAction entry.
     */
    OriginatedAction& findActiveOriginated(const its::DenmActionId& actionId);

  public:
    /**
     * Closes the BTP socket and deletes the action timer.
     */
    virtual ~DenmService();

    /**
     * Originates a new DENM action and transmits it immediately.
     *
     * @param event Event description and GeoBroadcast parameters.
     * @return Newly allocated DenmActionId for subsequent updates or cancellation.
     */
    its::DenmActionId trigger(const Event& event);

    /**
     * Updates an active originated DENM action with new event information and transmits it.
     *
     * @param actionId Identifier of an active originated action.
     * @param event Updated event parameters.
     */
    void update(const its::DenmActionId& actionId, const Event& event);

    /**
     * Cancels an active originated DENM action and optionally repeats the cancellation DENM.
     *
     * @param actionId Identifier of an active originated action.
     * @param repetitionInterval Interval between repeated cancellation transmissions.
     * @param repetitionDuration Total repetition duration for the cancellation.
     */
    void cancel(const its::DenmActionId& actionId, simtime_t repetitionInterval = SIMTIME_ZERO,
            simtime_t repetitionDuration = SIMTIME_ZERO);
};

} // namespace inet

#endif
