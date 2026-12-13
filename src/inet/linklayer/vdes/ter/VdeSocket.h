// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESOCKET_H
#define __INET_VDESOCKET_H

#include "inet/common/socket/SocketBase.h"
#include "inet/linklayer/vdes/ter/VdeServiceRequest_m.h"
#include "inet/linklayer/vdes/ter/VdeTerMessage_m.h"

namespace inet {
class Protocol;
}

namespace inet::vdes::sat {
class VdeSatShortDelivery;
}

namespace inet::vdes::ter {

class VdeTerSegmentData;

/**
 * @ingroup maritime_vdes
 *
 * Provides asynchronous access to terrestrial and satellite VDE. Select the service before binding.
 * Once bound, match the request IDs from typed submissions to Callback::sendCompleted().
 * Expiry is an absolute simulation time, with zero disabling the request deadline.
 */
class INET_API VdeSocket : public SocketBase
{
  public:
    /** Receives local service results and borrowed inbound data during processMessage(). */
    class Callback
    {
      public:
        virtual ~Callback() = default;
        /** Report the result of binding. Only a successful result permits new requests. */
        virtual void socketBound(VdeServiceResult result) = 0;
        /** Report that the local socket has returned to the unbound state. */
        virtual void socketClosed() = 0;
        /**
         * Match the service result to the original request ID. This callback can arrive while
         * the socket is closing.
         */
        virtual void sendCompleted(uint64_t requestId, VdeServiceResult result) = 0;
        /** Inspect terrestrial short data for the duration of this callback. */
        virtual void shortDataReceived(const VdeTerShortData& data) = 0;
        /** Override to handle reassembled segment data. The default callback ignores it. */
        virtual void segmentReceived(const VdeTerSegmentData&) {}
        /** Override to consume satellite short data. The default callback ignores it. */
        virtual void satelliteShortDataReceived(const sat::VdeSatShortDelivery&) {}
    };

  private:
    enum State { UNBOUND, BINDING, BOUND, CLOSING };
    State state = UNBOUND;
    uint64_t nextRequestId = 0;
    const Protocol *serviceProtocol = nullptr;
    Callback *callback = nullptr;

    void submit(VdeServiceRequest *request);
    uint64_t sendData(uint32_t destination, const std::vector<uint8_t>& payload, VdeDeliveryMode mode, simtime_t expiry, uint32_t source = 0);

  public:
    /**
     * Register a non-owning callback pointer. Keep the listener alive until detached or the socket
     * is destroyed.
     */
    void setCallback(Callback *value) { callback = value; }
    /** Borrow the protocol used to tag requests. The default is terrestrial VDE. */
    void setServiceProtocol(const Protocol& protocol) { serviceProtocol = &protocol; }
    /**
     * Begin asynchronous binding. Wait for Callback::socketBound() to report success before
     * submitting requests.
     */
    void bind();
    /**
     * Copy the payload for short data service and return the request ID. The default mode requests
     * no acknowledgement.
     */
    uint64_t sendShortData(uint32_t destination, const std::vector<uint8_t>& payload,
        VdeDeliveryMode mode = VDE_SHORT_UNACKNOWLEDGED, simtime_t expiry = SIMTIME_ZERO, uint32_t source = 0);
    /** Request satellite paging of a ship without submitting application data. */
    uint64_t page(uint32_t ship, simtime_t expiry = SIMTIME_ZERO);
    /** Ask the controller for an uplink allocation without attaching segment data. */
    uint64_t requestUplink(uint32_t controller, simtime_t expiry = SIMTIME_ZERO);
    /**
     * Submit a copy of the application bytes for an allocated transfer. The service handles
     * fragmentation.
     */
    uint64_t sendSegment(uint32_t destination, const std::vector<uint8_t>& payload, simtime_t expiry = SIMTIME_ZERO, uint32_t source = 0);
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

} // namespace inet::vdes::ter

#endif
