// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_BUNDLETCPCLTLS_H
#define __INET_BUNDLETCPCLTLS_H

#include <memory>
#include <string>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

class BundleTcpTls
{
  public:
    virtual ~BundleTcpTls() = default;
    virtual bool receive(const std::vector<uint8_t>& ciphertext, std::vector<uint8_t>& plaintext) = 0;
    virtual bool isEstablished() const = 0;
    virtual bool write(const std::vector<uint8_t>& plaintext) = 0;
    virtual void shutdown() = 0;
    virtual std::vector<uint8_t> takeOutput() = 0;
};

std::unique_ptr<BundleTcpTls> createBundleTcpTls(bool active, const std::string& peerNode,
                                                const char *caFile, const char *certificateFile, const char *keyFile);

} // namespace inet::dtn

#endif
