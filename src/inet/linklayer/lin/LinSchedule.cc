//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/lin/LinSchedule.h"

#include <algorithm>
#include <cstdlib>

namespace inet::lin {

namespace {

const char *attribute(const cXMLElement *element, const char *name)
{
    const char *value = element->getAttribute(name);
    if (!value || !*value)
        throw cRuntimeError("Missing LIN %s attribute '%s'", element->getTagName(), name);
    return value;
}

int number(const char *text, int maximum)
{
    char *end;
    auto value = std::strtol(text, &end, !strncmp(text, "0x", 2) ? 16 : 10);
    if (end == text || *end || value < 0 || value > maximum)
        throw cRuntimeError("Invalid LIN value '%s', expected 0..%d", text, maximum);
    return value;
}

std::vector<int> members(const char *text)
{
    std::vector<int> ids;
    for (const auto& token : cStringTokenizer(text).asVector()) {
        auto id = number(token.c_str(), 59);
        if (std::find(ids.begin(), ids.end(), id) != ids.end())
            throw cRuntimeError("Repeated LIN member %d", id);
        ids.push_back(id);
    }
    if (ids.empty())
        throw cRuntimeError("Empty LIN member list");
    return ids;
}

} // namespace

const LinSchedule::Table& LinSchedule::getTable(const std::string& name) const
{
    auto it = tables.find(name.empty() ? firstTable : name);
    if (it == tables.end())
        throw cRuntimeError("Unknown LIN schedule '%s'", name.c_str());
    return it->second;
}

const LinSchedule::Frame& LinSchedule::getFrame(int id) const
{
    auto it = frames.find(id);
    if (it == frames.end())
        throw cRuntimeError("Undefined LIN frame %d", id);
    return it->second;
}

void LinSchedule::parse(const cXMLElement *root)
{
    for (auto element : root->getChildren()) {
        std::string tag = element->getTagName();
        if (tag == "frame") {
            auto id = number(attribute(element, "id"), 59);
            auto length = number(attribute(element, "length"), 8);
            auto checksum = element->getAttribute("checksum");
            if (checksum && strcmp(checksum, "classic") && strcmp(checksum, "enhanced"))
                throw cRuntimeError("Unknown LIN checksum '%s'", checksum);
            Frame frame{static_cast<size_t>(length), checksum && !strcmp(checksum, "classic")};
            if (!length || !frames.emplace(id, frame).second)
                throw cRuntimeError("Invalid length or duplicate LIN frame %d", id);
        }
        else if (tag == "schedule") {
            std::string name = attribute(element, "name");
            if (tables.empty())
                firstTable = name;
            auto& table = tables[name];
            if (!table.empty())
                throw cRuntimeError("Duplicate LIN schedule '%s'", name.c_str());
            for (auto child : element->getChildren()) {
                auto duration = SimTime::parse(attribute(child, "duration"));
                std::string type = child->getTagName();
                if (type == "slot")
                    table.push_back({Kind::UNCONDITIONAL, duration, number(attribute(child, "id"), 59), {}, {}});
                else if (type == "event")
                    table.push_back({Kind::EVENT, duration, number(attribute(child, "id"), 59),
                                     members(attribute(child, "members")), attribute(child, "resolve")});
                else if (type == "sporadic") {
                    table.push_back({Kind::SPORADIC, duration, -1, members(attribute(child, "members")), {}});
                    const auto& ids = table.back().members;
                    sporadicMembers.insert(ids.begin(), ids.end());
                }
                else if (type == "sleep")
                    table.push_back({Kind::SLEEP, duration, 60, {}, {}});
                else
                    throw cRuntimeError("Unknown LIN schedule entry '%s'", type.c_str());
            }
            if (table.empty())
                throw cRuntimeError("Empty LIN schedule '%s'", name.c_str());
        }
        else
            throw cRuntimeError("Unknown LIN configuration element '%s'", tag.c_str());
    }
}

void LinSchedule::validate(double bitrate, simtime_t responseDelay)
{
    auto checkDuration = [&](const Slot& slot, size_t length) {
        // LIN 2.2A §§2.3.2 and 2.4.2, zero master jitter. Preserve the
        // earlier nominal-only check for the legacy array configuration.
        auto nominal = SimTime(34.0 / bitrate) + SimTime(10.0 * (length + 1) / bitrate);
        if (slot.duration <= nominal + responseDelay || (hasNamedTables() && slot.duration <= nominal * 1.4))
            throw cRuntimeError("LIN slot must leave idle time after its frame (%zu data bytes)", length);
    };
    for (auto& entry : tables) {
        auto& table = entry.second;
        for (auto& slot : table) {
            if (slot.kind == Kind::UNCONDITIONAL) {
                if (hasNamedTables())
                    slot.response = getFrame(slot.id);
                checkDuration(slot, slot.response.length);
            }
            else if (slot.kind == Kind::SLEEP)
                checkDuration(slot, 8);
            else {
                if (slot.kind == Kind::EVENT) {
                    if (frames.count(slot.id))
                        throw cRuntimeError("LIN event ID %d conflicts with an unconditional frame", slot.id);
                    slot.response = getFrame(slot.members.front());
                }
                for (auto id : slot.members) {
                    const auto& frame = getFrame(id);
                    checkDuration(slot, frame.length);
                    for (const auto& other : table)
                        if (other.kind == Kind::UNCONDITIONAL && other.id == id)
                            throw cRuntimeError("LIN member %d cannot also be polled in the same schedule", id);
                    if (slot.kind == Kind::EVENT) {
                        if (sporadicMembers.count(id))
                            throw cRuntimeError("LIN master frame %d cannot also be an event publisher", id);
                        if (frame.length != slot.response.length || frame.classic != slot.response.classic)
                            throw cRuntimeError("LIN event members must have equal length and checksum model");
                        const auto& resolver = getTable(slot.resolver);
                        bool included = false;
                        for (const auto& poll : resolver) {
                            if (poll.kind != Kind::UNCONDITIONAL)
                                throw cRuntimeError("LIN collision resolution requires unconditional polls");
                            included |= poll.id == id;
                        }
                        if (!included)
                            throw cRuntimeError("Missing LIN collision resolution poll for %d", id);
                    }
                }
            }
        }
    }
}

void LinSchedule::configure(cModule *module)
{
    auto root = module->par("schedule").xmlValue();
    if (!root || strcmp(root->getTagName(), "lin"))
        throw cRuntimeError("Expected a LIN configuration with a <lin> root");
    if (root->getFirstChild())
        parse(root);
    else {
        auto ids = check_and_cast<cValueArray *>(module->par("frameIds").objectValue());
        auto lengths = check_and_cast<cValueArray *>(module->par("dataLengths").objectValue());
        if (!ids->size() || ids->size() != lengths->size())
            throw cRuntimeError("LIN frameIds and dataLengths need the same nonzero size");
        auto duration = SimTime(module->par("slotDuration"));
        for (int i = 0; i < ids->size(); ++i) {
            auto id = ids->get(i).intValue();
            auto length = lengths->get(i).intValue();
            if (id < 0 || id > 59 || length < 1 || length > 8)
                throw cRuntimeError("Invalid LIN identifier or data length at schedule index %d", i);
            auto& table = tables[""];
            // Legacy arrays specify an expected length per slot, even for repeated IDs.
            table.push_back({Kind::UNCONDITIONAL, duration, static_cast<int>(id), {}, {}, {static_cast<size_t>(length), false}});
        }
    }
    validate(module->par("bitrate"), module->par("responseDelay"));
}

} // namespace inet::lin
