//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_LINSCHEDULE_H
#define __INET_LINSCHEDULE_H

#include <map>
#include <set>

#include "inet/common/INETDefs.h"

namespace inet::lin {

// Frame descriptions are shared by all schedules, including the
// unconditional polls that resolve an event-triggered collision.
class LinSchedule
{
  public:
    enum class Kind { UNCONDITIONAL, EVENT, SPORADIC, SLEEP };
    struct Frame {
        size_t length;
        bool classic;
    };
    struct Slot {
        Kind kind;
        simtime_t duration;
        int id = -1;
        std::vector<int> members;
        std::string resolver;
        Frame response = {}; // Expected responder format for unconditional and event headers.
    };
    using Table = std::vector<Slot>;

  private:
    std::map<int, Frame> frames;
    std::set<int> sporadicMembers;
    std::map<std::string, Table> tables;
    std::string firstTable;

    void parse(const cXMLElement *root);
    void validate(double bitrate, simtime_t responseDelay);

  public:
    void configure(cModule *module);
    bool hasNamedTables() const { return !firstTable.empty(); }
    const std::set<int>& getSporadicMembers() const { return sporadicMembers; }
    const Table& getTable(const std::string& name) const;
    const Frame& getFrame(int id) const;
};

} // namespace inet::lin

#endif
