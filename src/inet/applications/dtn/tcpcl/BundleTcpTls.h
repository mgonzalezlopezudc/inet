// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_BUNDLETCPCLTLS_H
#define __INET_BUNDLETCPCLTLS_H

#include <memory>
#include <string>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Bridges a simulated TCP byte stream and the TLS engine. Feed received bytes to the engine and
 * drain pending output for transmission, including during handshake and shutdown.
 */
class BundleTcpTls
{
  public:
    virtual ~BundleTcpTls() = default;
    /** Feed incoming transport bytes to the TLS engine and collect available plaintext. */
    virtual bool receive(const std::vector<uint8_t>& ciphertext, std::vector<uint8_t>& plaintext) = 0;
    virtual bool isEstablished() const = 0;
    virtual bool write(const std::vector<uint8_t>& plaintext) = 0;
    virtual void shutdown() = 0;
    /**
     * Drain pending TLS bytes for the simulated connection, including protocol traffic generated
     * during reads.
     */
    virtual std::vector<uint8_t> takeOutput() = 0;
};

/**
 * @ingroup maritime_dtn
 *
 * Create a TLS engine for the active or passive side of the simulated TCP connection.
 */
std::unique_ptr<BundleTcpTls> createBundleTcpTls(bool active, const std::string& peerNode,
                                                const char *caFile, const char *certificateFile, const char *keyFile);

} // namespace inet::dtn

#endif
