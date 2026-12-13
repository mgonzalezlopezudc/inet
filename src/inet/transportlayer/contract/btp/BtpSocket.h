//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPSOCKET_H
#define __INET_BTPSOCKET_H

#include "inet/common/socket/ISocket.h"

namespace inet {

class BtpInd;

/**
 * Socket abstraction for sending and receiving packets over an ETSI BTP transport module.
 */
class INET_API BtpSocket : public ISocket
{
  public:
    static constexpr int headerBytes = 4; ///< Wire length of both BTP-A and BTP-B headers in bytes.

    /**
     * Callback interface invoked by BtpSocket::processMessage() when a BTP datagram arrives.
     */
    class INET_API ICallback
    {
      public:
        virtual ~ICallback() = default;

        /**
         * Delivers an incoming packet and its BTP indication metadata to the socket owner.
         *
         * The callback takes ownership of @p packet.
         *
         * @param socket Receiving BtpSocket instance.
         * @param packet Received payload packet.
         * @param indication Decapsulated BTP port and mode indication.
         */
        virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) = 0;
    };

  protected:
    int socketId; ///< Unique socket identifier within the node.
    cGate *outputGate = nullptr; ///< Module output gate connected to the BTP transport layer.
    cGate *inputGate = nullptr; ///< Peer input gate on the bound BTP transport module.
    opp_component_ptr<cModule> transport; ///< Bound BTP transport module instance.
    ICallback *callback = nullptr; ///< Registered callback notified on incoming BTP datagrams.
    bool open = false; ///< True while the socket is bound to an active BTP transport module.
    bool wasBound = false; ///< True if this socket was previously bound and needs a fresh ID on rebind.

  public:
    /**
     * Constructs an unbound BTP socket with a unique simulation socket identifier.
     */
    BtpSocket();

    /**
     * Closes the socket if it is still bound to a BTP transport module.
     */
    ~BtpSocket() override;

    /**
     * Sets the module output gate connected to the BTP transport layer.
     *
     * @param gate Outgoing gate connected toward the BTP module.
     */
    void setOutputGate(cGate *gate);

    /**
     * Registers the callback notified when packets arrive on this socket.
     *
     * @param value Callback implementation, or nullptr to discard arrivals.
     */
    void setCallback(ICallback *value) { callback = value; }

    /**
     * Binds this socket to a configured BTP local port on the connected transport module.
     *
     * @param localPort Well-known or local BTP port number in [1, 65535].
     */
    void bind(int localPort);

    /**
     * Attaches a BtpReq tag to a packet without immediately transmitting it.
     *
     * @param packet Outgoing packet to tag.
     * @param destinationPort Destination BTP port number in [1, 65535].
     * @param interactive True to request BTP-A, false to request BTP-B.
     * @param sourcePort Source port for BTP-A (unused for BTP-B).
     * @param destinationPortInfo Additional port info for BTP-B (unused for BTP-A).
     */
    void prepareDatagram(Packet *packet, int destinationPort, bool interactive = false,
            int sourcePort = 0, int destinationPortInfo = 0);

    /**
     * Tags a packet with BTP parameters via prepareDatagram() and sends it through the socket.
     *
     * @param packet Outgoing packet to send.
     * @param destinationPort Destination BTP port number in [1, 65535].
     * @param interactive True to request BTP-A, false to request BTP-B.
     * @param sourcePort Source port for BTP-A (unused for BTP-B).
     * @param destinationPortInfo Additional port info for BTP-B (unused for BTP-A).
     */
    void sendTo(Packet *packet, int destinationPort, bool interactive = false,
            int sourcePort = 0, int destinationPortInfo = 0);

    /**
     * Returns the unique socket identifier within the node.
     *
     * @return Socket identifier.
     */
    int getSocketId() const override { return socketId; }

    /**
     * Checks whether an incoming message carries a SocketInd matching this socket's ID.
     *
     * @param message Message to inspect.
     * @return True if @p message belongs to this socket.
     */
    bool belongsToSocket(cMessage *message) const override;

    /**
     * Processes an incoming message and invokes the registered callback if it belongs to this socket.
     *
     * @param message Incoming packet message from the BTP layer.
     */
    void processMessage(cMessage *message) override;

    /**
     * Attaches SocketReq and transmits an already-prepared packet through the configured output gate.
     *
     * @param packet Prepared packet to transmit.
     */
    void send(Packet *packet) override;

    /**
     * Unbinds the socket from the BTP transport module and marks it closed.
     */
    void close() override;

    /**
     * Closes the socket on owner destruction or crash.
     */
    void destroy() override { close(); }

    /**
     * Returns whether the socket is currently bound to an active transport module.
     *
     * @return True if bound and the transport module is still alive.
     */
    bool isOpen() const override { return open && static_cast<bool>(transport); }
};

} // namespace inet

#endif
