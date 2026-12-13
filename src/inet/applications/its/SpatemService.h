//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SPATEMSERVICE_H
#define __INET_SPATEMSERVICE_H

#include "inet/applications/its/SpatemMessage.h"
#include "inet/common/SimpleModule.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

/**
 * ITS facilities service module for publishing and receiving SPATEM signal states.
 *
 * Encodes Spatem messages into UPER payloads and transmits them over BTP-B and
 * GeoNetworking SHB, while decoding incoming SPATEMs for local subscribers.
 */
class INET_API SpatemService : public SimpleModule, public BtpSocket::ICallback
{
  protected:
    BtpSocket socket;       ///< BTP-B socket bound to the SPATEM port.
    uint32_t stationId = 0; ///< Originating RSU ITS station identifier.

    /**
     * Returns the number of initialization stages required by SpatemService.
     *
     * @return Total number of OMNeT++ initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Configures the station ID and binds the BTP socket to the SPATEM port.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Delegates incoming BTP socket messages to BtpSocket::processMessage().
     *
     * @param message Incoming packet message.
     */
    virtual void handleMessage(cMessage *message) override { socket.processMessage(message); }

    /**
     * Decodes a received SPATEM packet and emits spatemReceivedSignal with an indication wrapper.
     *
     * @param socket Receiving BTP socket.
     * @param packet Received SPATEM packet (ownership transferred to this callback).
     * @param indication BTP port indication metadata.
     */
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

  public:
    static const simsignal_t spatemSubmittedSignal; ///< Emitted whenever a SPATEM packet is submitted to BTP.
    static const simsignal_t spatemReceivedSignal;  ///< Emitted with an InfrastructureMessageIndication<its::Spatem> upon valid reception.

    /**
     * Closes the BTP socket on destruction.
     */
    virtual ~SpatemService() { socket.close(); }

    /**
     * Encodes and transmits a SPATEM signal state message over BTP-B and GeoNetworking SHB.
     *
     * @param message Spatem message to transmit (stationId is populated by the service).
     * @return True if encoding succeeded and fits within GeoNetworking MTU, false otherwise.
     */
    bool publish(its::Spatem message);
};

} // namespace inet

#endif
