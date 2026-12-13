// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IBUNDLESECURITY_H
#define __INET_IBUNDLESECURITY_H

#include "inet/applications/dtn/BundleEncoding.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Supplies the bundle agent with peer-specific integrity and confidentiality operations for its
 * supported protection profiles.
 */
class INET_API IBundleSecurity
{
  public:
    virtual ~IBundleSecurity() = default;
    virtual const std::string& getLocalNode() const = 0;
    virtual const std::string& getPeerNode() const = 0;
    virtual bool encryptsPayload() const = 0;
    virtual bool protectsPrimary() const = 0;
    virtual std::vector<uint8_t> sign(const std::vector<uint8_t>& input) const = 0;
    virtual bool verify(const std::vector<uint8_t>& input, const std::vector<uint8_t>& signature) const = 0;
    virtual std::vector<uint8_t> nextIv() = 0;
    virtual std::vector<uint8_t> encrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                          const std::vector<uint8_t>& iv, std::vector<uint8_t>& tag) const = 0;
    virtual std::optional<std::vector<uint8_t>> decrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                                         const std::vector<uint8_t>& iv, const std::vector<uint8_t>& tag) const = 0;
};

} // namespace inet::dtn

#endif
