//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLECONTACTROUTING_H
#define __INET_BUNDLECONTACTROUTING_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "inet/applications/dtn/BundleEncoding.h"

namespace inet::dtn {

class INET_API BundleContactRouting
{
  public:
    struct Contact {
        std::string id;
        std::string from;
        std::string to;
        simtime_t open;
        simtime_t close;
        uint64_t rate;
        simtime_t owlt;
    };

    struct Route {
        std::string firstContactId;
        simtime_t start;
        simtime_t finish;
        simtime_t arrival;
    };

    static std::optional<std::string> nodeForEndpoint(const std::string& endpoint);
    static bool isCanonicalNode(const std::string& node);
    static std::vector<Contact> parsePlan(const std::string& text);
    static std::optional<simtime_t> deadline(uint64_t expiryMs, uint64_t epochOffsetMs, int64_t ticksPerMs);
    static bool eligible(const BundleDecodeResult& decoded, bool rewritePending);
    static bool fitsPeer(size_t wireBytes, size_t maxBundleBytes, size_t pathMtu);
    static std::optional<Route> route(const std::vector<Contact>& contacts, const std::string& local,
                                      const std::string& destination, simtime_t now, simtime_t expiry,
                                      size_t budgetBytes, const std::map<std::string, simtime_t>& cursors,
                                      std::optional<simtime_t> pace, const std::set<std::string>& eligibleFirstContacts);
};

} // namespace inet::dtn

#endif
