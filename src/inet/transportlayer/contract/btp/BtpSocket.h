//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPSOCKET_H
#define __INET_BTPSOCKET_H

#include "inet/common/socket/ISocket.h"

namespace inet {

class BtpInd;

// A socket for a BTP port configured on the connected transport module.
class INET_API BtpSocket : public ISocket
{
  public:
    static constexpr int headerBytes = 4; // Both BTP-A and BTP-B

    class INET_API ICallback
    {
      public:
        virtual ~ICallback() = default;
        // The callback takes ownership of the packet.
        virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) = 0;
    };

  protected:
    int socketId;
    cGate *outputGate = nullptr;
    cGate *inputGate = nullptr;
    opp_component_ptr<cModule> transport;
    ICallback *callback = nullptr;
    bool open = false;
    bool wasBound = false;

  public:
    BtpSocket();
    ~BtpSocket() override;

    void setOutputGate(cGate *gate);
    void setCallback(ICallback *value) { callback = value; }
    void bind(int localPort);
    void prepareDatagram(Packet *packet, int destinationPort, bool interactive = false,
            int sourcePort = 0, int destinationPortInfo = 0);
    void sendTo(Packet *packet, int destinationPort, bool interactive = false,
            int sourcePort = 0, int destinationPortInfo = 0);

    int getSocketId() const override { return socketId; }
    bool belongsToSocket(cMessage *message) const override;
    void processMessage(cMessage *message) override;
    void send(Packet *packet) override;
    void close() override;
    void destroy() override { close(); }
    bool isOpen() const override { return open && static_cast<bool>(transport); }
};

} // namespace inet

#endif
