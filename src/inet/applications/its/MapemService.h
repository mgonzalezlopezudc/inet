//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_MAPEMSERVICE_H
#define __INET_MAPEMSERVICE_H

#include "inet/applications/its/ItsInfrastructureMessages.h"
#include "inet/common/SimpleModule.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

/**
 * ITS facilities service module for publishing and receiving MAPEM intersection topologies.
 *
 * Encodes an active Mapem topology and periodically transmits it over BTP-B and
 * GeoNetworking SHB, while decoding incoming MAPEMs and notifying subscribers.
 */
class INET_API MapemService : public SimpleModule, public BtpSocket::ICallback
{
  protected:
    BtpSocket socket;                ///< BTP-B socket bound to the MAPEM port.
    cMessage *repeatTimer = nullptr; ///< Self-message timer scheduling periodic MAPEM retransmissions.
    simtime_t repeatInterval;        ///< Interval between periodic MAPEM retransmissions.
    uint32_t stationId = 0;          ///< Originating RSU ITS station identifier.
    std::vector<uint8_t> topology;   ///< Cached UPER-encoded MAPEM PDU bytes for retransmission.

    /**
     * Returns the number of initialization stages required by MapemService.
     *
     * @return Total number of OMNeT++ initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Configures station ID, repetition interval, and BTP socket binding.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Retransmits the cached MAPEM topology on repeatTimer expiry or delegates to the BTP socket.
     *
     * @param message Repeat timer or BTP socket message.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Decodes a received MAPEM packet and emits mapemReceivedSignal with an indication wrapper.
     *
     * @param socket Receiving BTP socket.
     * @param packet Received MAPEM packet (ownership transferred to this callback).
     * @param indication BTP port indication metadata.
     */
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

    /**
     * Sends the encoded cached MAPEM topology via BTP-B and GeoNetworking SHB.
     */
    void submitTopology();

  public:
    static const simsignal_t mapemSubmittedSignal; ///< Emitted whenever a MAPEM packet is submitted to BTP.
    static const simsignal_t mapemReceivedSignal;  ///< Emitted with an InfrastructureMessageIndication<its::Mapem> upon valid reception.

    /**
     * Closes the BTP socket and deletes the repeat timer.
     */
    virtual ~MapemService();

    /**
     * Encodes and publishes a new MAPEM intersection topology and starts periodic repetition.
     *
     * @param message Mapem topology to publish (stationId is populated by the service).
     * @return True if encoding succeeded and fits within GeoNetworking MTU, false otherwise.
     */
    bool publish(its::Mapem message);

    /**
     * Stops periodic MAPEM retransmission and clears the cached topology.
     */
    void terminate();
};

} // namespace inet

#endif
