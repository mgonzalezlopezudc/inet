// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <set>
#include <string_view>

#include "inet/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/common/SimpleModule.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Feeds recorded groups of synthetic range observations to the runtime position estimator.
 */
class SyntheticRangeReplay : public SimpleModule
{
  private:
    static const simsignal_t observationGroupSignal;
    static constexpr size_t MAX_OBSERVATIONS = 10000;

    std::vector<SyntheticRangeObservationGroup> groups;
    cMessage *replayTimer = nullptr;
    size_t nextGroup = 0;

    void loadTrace();

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *message) override;

  public:
    virtual ~SyntheticRangeReplay() { cancelAndDelete(replayTimer); }
};

Define_Module(SyntheticRangeReplay);
Register_Abstract_Class(SyntheticRangeObservationGroup);

const simsignal_t SyntheticRangeReplay::observationGroupSignal = cComponent::registerSignal("observationGroup");

namespace {

bool hasText(const cXMLElement& element)
{
    const auto text = element.getNodeValue();
    return text && std::string_view(text).find_first_not_of(" \t\r\n") != std::string_view::npos;
}

std::string_view requireAttribute(const cXMLElement& element, const char *name)
{
    const auto value = element.getAttribute(name);
    if (!value || !*value)
        throw cRuntimeError("Synthetic range trace is missing attribute '%s' at %s",
            name, element.getSourceLocation());
    return value;
}

template<typename T>
T parseNumber(const cXMLElement& element, const char *name)
{
    const auto text = requireAttribute(element, name);
    T value;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
        throw cRuntimeError("Invalid synthetic range '%s' at %s", name, element.getSourceLocation());
    return value;
}

} // namespace

void SyntheticRangeReplay::loadTrace()
{
    if (SimTime::getScaleExp() != -9)
        throw cRuntimeError("Synthetic range replay requires nanosecond simulation resolution");
    const auto frameId = par("frameId").stdstringValue();
    const auto ids = check_and_cast<cValueArray *>(par("referenceIds").objectValue())->asStringVector();
    const std::set<std::string> references(ids.begin(), ids.end());
    if (frameId.empty() || references.empty() || references.count("") || references.size() != ids.size())
        throw cRuntimeError("Synthetic range replay requires a frame and distinct nonempty references");

    const auto trace = par("trace").xmlValue();
    if (!trace || std::string_view(trace->getTagName()) != "rangeTrace" ||
        requireAttribute(*trace, "frameId") != frameId || trace->getAttributes().size() != 1 || hasText(*trace))
        throw cRuntimeError("Invalid synthetic range trace root or frame");

    size_t count = 0;
    uint64_t previousTick = 0;
    for (auto group = trace->getFirstChild(); group; group = group->getNextSibling()) {
        if (std::string_view(group->getTagName()) != "group" || group->getAttributes().size() != 1 || hasText(*group))
            throw cRuntimeError("Invalid synthetic range group at %s", group->getSourceLocation());
        const auto tick = parseNumber<uint64_t>(*group, "timeNs");
        if (tick > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) ||
            (!groups.empty() && tick <= previousTick))
            throw cRuntimeError("Synthetic range group times must increase strictly at %s", group->getSourceLocation());
        std::vector<SyntheticRangeObservationGroup::Observation> observations;
        std::set<std::string> seen;
        for (auto row = group->getFirstChild(); row; row = row->getNextSibling()) {
            if (++count > MAX_OBSERVATIONS)
                throw cRuntimeError("Synthetic range trace exceeds %zu observations", MAX_OBSERVATIONS);
            if (std::string_view(row->getTagName()) != "observation" ||
                row->getFirstChild() || row->getAttributes().size() != 3 || hasText(*row))
                throw cRuntimeError("Invalid synthetic range observation at %s", row->getSourceLocation());
            const std::string referenceId(requireAttribute(*row, "referenceId"));
            const auto value = parseNumber<double>(*row, "valueM");
            const auto valid = requireAttribute(*row, "valid");
            if (!references.count(referenceId) || !seen.insert(referenceId).second ||
                !std::isfinite(value) || value < 0 || (valid != "0" && valid != "1") ||
                (valid == "0" && value != 0))
                throw cRuntimeError("Invalid synthetic range observation at %s", row->getSourceLocation());
            observations.push_back({referenceId, value == 0 ? 0.0 : value, valid == "1"});
        }
        if (observations.empty())
            throw cRuntimeError("Empty synthetic range group at %s", group->getSourceLocation());
        std::sort(observations.begin(), observations.end(),
            [](const auto& a, const auto& b) { return a.referenceId < b.referenceId; });
        groups.emplace_back(frameId, SimTime::fromRaw(static_cast<int64_t>(tick)), std::move(observations));
        previousTick = tick;
    }
}

void SyntheticRangeReplay::initialize()
{
    SimpleModule::initialize();
    loadTrace();
    if (!groups.empty()) {
        replayTimer = new cMessage("replay range observations");
        scheduleAt(groups.front().getObservationTime(), replayTimer);
    }
}

void SyntheticRangeReplay::handleMessage(cMessage *message)
{
    if (message != replayTimer)
        throw cRuntimeError("Unexpected message at synthetic range replay source");
    emit(observationGroupSignal, &groups[nextGroup]);
    if (++nextGroup < groups.size())
        scheduleAt(groups[nextGroup].getObservationTime(), replayTimer);
}

} // namespace inet
