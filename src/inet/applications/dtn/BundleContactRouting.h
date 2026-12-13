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

/**
 * @ingroup maritime_dtn
 *
 * Searches a directed contact plan for a feasible first hop before expiry. The search accounts for
 * transmission time and propagation, and leaves reservation of the selected contact to the caller.
 */
class INET_API BundleContactRouting
{
  public:
    /**
     * Describes one directed opportunity with a bit rate in bits per second and a one-way
     * propagation delay (owlt).
     */
    struct Contact {
        std::string id;
        std::string from;
        std::string to;
        simtime_t open;
        simtime_t close;
        uint64_t rate;
        simtime_t owlt;
    };

    /**
     * Holds first-hop transmission start and finish times and the predicted arrival at the final
     * destination.
     */
    struct Route {
        std::string firstContactId;
        simtime_t start;
        simtime_t finish;
        simtime_t arrival;
    };

    /** Reduce a supported service endpoint to its canonical routing node, or return no value. */
    static std::optional<std::string> nodeForEndpoint(const std::string& endpoint);
    static bool isCanonicalNode(const std::string& node);
    /**
     * Read a CSV contact plan with times in seconds and rates in bits per second. The column
     * order is contact_id, from_node, to_node, open_s, close_s, rate_bps, owlt_s.
     */
    static std::vector<Contact> parsePlan(const std::string& text);
    /**
     * Convert expiry from DTN milliseconds to simulation time. An expiry before the epoch offset
     * or outside the simulation range yields no value.
     */
    static std::optional<simtime_t> deadline(uint64_t expiryMs, uint64_t epochOffsetMs, int64_t ticksPerMs);
    /**
     * Check the scheduled forwarding subset. It requires a creation timestamp, routable
     * endpoints and an unfragmented bundle without pending block rewrites or age, hop count or
     * previous node blocks.
     */
    static bool eligible(const BundleDecodeResult& decoded, bool rewritePending);
    /** Check the peer's bundle size limit and reserve 28 bytes of the path MTU for IPv4 and UDP. */
    static bool fitsPeer(size_t wireBytes, size_t maxBundleBytes, size_t pathMtu);
    /**
     * Find the earliest arrival strictly before expiry. The first hop must be eligible and respect
     * the local pacing time and contact cursor. No pacing time means no route.
     */
    static std::optional<Route> route(const std::vector<Contact>& contacts, const std::string& local,
                                      const std::string& destination, simtime_t now, simtime_t expiry,
                                      size_t budgetBytes, const std::map<std::string, simtime_t>& cursors,
                                      std::optional<simtime_t> pace, const std::set<std::string>& eligibleFirstContacts);
};

} // namespace inet::dtn

#endif
