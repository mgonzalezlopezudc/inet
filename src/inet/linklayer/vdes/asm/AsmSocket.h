// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMSOCKET_H
#define __INET_ASMSOCKET_H

#include "inet/common/socket/SocketBase.h"
#include "inet/linklayer/vdes/asm/AsmServiceRequest_m.h"

namespace inet::vdes::asm_ {

/**
 * @ingroup maritime_vdes
 *
 * Submits broadcast, addressed and geographic requests to AsmMac. Bind first and match the returned
 * request ID to Callback::broadcastCompleted() even for addressed sends.
 */
class INET_API AsmSocket : public SocketBase
{
  public:
    /** Receives local service results and borrowed inbound data during processMessage(). */
    class Callback
    {
      public:
        virtual ~Callback() = default;
        /** Report the result of binding. Only a successful result permits new requests. */
        virtual void socketBound(AsmServiceResult result) = 0;
        /** Report that the local socket has returned to the unbound state. */
        virtual void socketClosed() = 0;
        /**
         * Match the service result to the original request ID. This callback can arrive while
         * the socket is closing.
         */
        virtual void broadcastCompleted(uint64_t requestId, AsmServiceResult result) = 0;
        /** Inspect the received packet during the callback. Duplicate it to retain a copy. */
        virtual void broadcastReceived(const Packet& packet) = 0;
    };

  private:
    enum State { UNBOUND, BINDING, BOUND, CLOSING };
    State state = UNBOUND;
    uint64_t nextRequestId = 0;
    Callback *callback = nullptr;

    void submit(AsmServiceRequest *request);
    uint64_t submitBroadcast(AsmServiceRequest *request, uint16_t applicationId,
        const std::vector<uint8_t>& data, uint8_t priority, simtime_t expiry);

  public:
    /**
     * Register a non-owning callback pointer. Keep the listener alive until detached or the socket
     * is destroyed.
     */
    void setCallback(Callback *value) { callback = value; }
    /**
     * Begin asynchronous binding. Wait for Callback::socketBound() to report success before
     * submitting requests.
     */
    void bind();
    /**
     * Submit a broadcast and return its request ID. Expiry is absolute simulation time, with zero
     * meaning no deadline.
     */
    uint64_t broadcast(uint16_t applicationId, const std::vector<uint8_t>& data, uint8_t priority = 0,
        simtime_t expiry = SIMTIME_ZERO, uint8_t messageId = 2, uint8_t encapsulatedMessageId = 8,
        bool requireDesignatedAccess = false);
    /** Request scheduled access with the specified coding, recurrence and repetition flags. */
    uint64_t scheduledBroadcast(uint16_t applicationId, const std::vector<uint8_t>& data, uint8_t priority = 0,
        simtime_t expiry = SIMTIME_ZERO, bool coded = false, bool recurring = false, bool repeat = false);
    /** Copy the payload for one destination and return the ID for tracking the service result. */
    uint64_t sendAddressed(uint32_t destinationId, uint16_t applicationId, const std::vector<uint8_t>& data,
        bool scheduled = false, uint8_t priority = 0, simtime_t expiry = SIMTIME_ZERO, bool coded = false);
    /** Target stations in the supplied geographic area and return the local request ID. */
    uint64_t sendGeographic(const AsmGeographicArea& area, uint16_t applicationId, const std::vector<uint8_t>& data,
        uint8_t priority = 0, simtime_t expiry = SIMTIME_ZERO, bool coded = false);
    /** Return true only after successful binding and before close begins. */
    virtual bool isOpen() const override { return state == BOUND; }
    /** Generic packet submission is unsupported and throws. Use the typed service requests instead. */
    virtual void send(Packet *packet) override;
    /** Request closure of a bound socket. Completion is reported through Callback::socketClosed(). */
    virtual void close() override;
    /** Reset local binding state without sending a close request. */
    virtual void destroy() override;
    /**
     * Take ownership of the indication or packet, including on error. References passed to
     * callbacks are valid only during the call.
     */
    virtual void processMessage(cMessage *message) override;
};

} // namespace inet::vdes::asm_

#endif
