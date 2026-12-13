//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/flexray/FlexRayDemoApp.h"

#include <charconv>
#include <cstring>
#include <memory>
#include <set>
#include <tuple>

#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/Message.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

Define_Module(FlexRayDemoApp);
Register_Class(FlexRayApplicationEvent);

namespace {

int parseIntAttr(const cXMLElement& el, const char *name, const int *defaultValue = nullptr)
{
    const char *raw = el.getAttribute(name);
    if (raw == nullptr) {
        if (defaultValue != nullptr)
            return *defaultValue;
        throw cRuntimeError("Missing mandatory attribute '%s' on <%s> in %s", name, el.getTagName(), el.getSourceLocation());
    }
    int val = 0;
    auto end = raw + strlen(raw);
    auto res = std::from_chars(raw, end, val, 10);
    if (res.ec != std::errc() || res.ptr != end || *raw == '\0')
        throw cRuntimeError("Invalid integer attribute '%s'='%s' in %s", name, raw, el.getSourceLocation());
    return val;
}

uint32_t parsePositiveUint32Attr(const cXMLElement& el, const char *name)
{
    const char *raw = el.getAttribute(name);
    if (raw == nullptr || *raw == '\0')
        throw cRuntimeError("Missing mandatory attribute '%s' on <%s> in %s", name, el.getTagName(), el.getSourceLocation());
    uint64_t val = 0;
    auto end = raw + strlen(raw);
    auto res = std::from_chars(raw, end, val, 10);
    if (res.ec != std::errc() || res.ptr != end || val == 0 || val > UINT32_MAX)
        throw cRuntimeError("Invalid positive uint32 attribute '%s'='%s' in %s", name, raw, el.getSourceLocation());
    return static_cast<uint32_t>(val);
}

} // namespace

FlexRayDemoApp::~FlexRayDemoApp()
{
    cancelAndDelete(bootTimer);
    cancelAndDelete(runTimer);
    cancelAndDelete(staticWriteTimer);
    cancelAndDelete(dynamicWriteTimer);
    for (auto& stream : streams)
        cancelAndDelete(stream.timer);
}

void FlexRayDemoApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bootTimer = new cMessage("bootTimer");
        runTimer = new cMessage("runTimer");
        staticWriteTimer = new cMessage("staticWriteTimer");
        dynamicWriteTimer = new cMessage("dynamicWriteTimer");
        runIssuedSignal = registerSignal("runIssued");
        remoteWakeupChannelSignal = registerSignal("remoteWakeupChannel");
        wakeupCompletedChannelSignal = registerSignal("wakeupCompletedChannel");
        receivedSignals = {registerSignal("receivedOnA"), registerSignal("receivedOnB")};
        applicationEventSignal = registerSignal("applicationEvent");
        attachedChannels = par("channels").stdstringValue();
        wakeupChannels = par("wakeupChannels").stdstringValue();
        for (auto channel : attachedChannels)
            attachedDrivers |= 1U << (channel - 'A');
        for (auto channel : wakeupChannels)
            if (attachedChannels.find(channel) == std::string::npos)
                throw cRuntimeError("Demo wakeup channel %c is not attached", channel);
        if (par("staticWriteInterval").doubleValue() <= 0 || par("dynamicWriteInterval").doubleValue() <= 0)
            throw cRuntimeError("FlexRay demo write intervals must be positive");
        parseTrafficConfiguration();
        parseReceptionConfiguration();
        if (!streams.empty() && (par("staticSlot").intValue() != 0 || par("dynamicSlot").intValue() != 0))
            throw cRuntimeError("Cannot combine configured <traffic> streams with staticSlot or dynamicSlot");
        if (!streams.empty() || !receptionConfigs.empty())
            configuration.reference(this, "configurationModule", true);
        registerProtocol(flexrayProtocol, gate("flexrayIn"), SP_INDICATION);
    }
}

void FlexRayDemoApp::parseTrafficConfiguration()
{
    auto *root = par("traffic").xmlValue();
    if (root == nullptr || strcmp(root->getTagName(), "traffic") != 0)
        throw cRuntimeError("FlexRayDemoApp traffic root element must be <traffic>");
    if (root->getFirstChild() == nullptr)
        return;
    std::set<uint32_t> seenIds;
    for (auto *child = root->getFirstChild(); child != nullptr; child = child->getNextSibling()) {
        if (strcmp(child->getTagName(), "stream") != 0)
            throw cRuntimeError("Unexpected element <%s> inside <traffic> in %s",
                    child->getTagName(), child->getSourceLocation());
        if (child->getFirstChild() != nullptr)
            throw cRuntimeError("Unexpected child element inside <stream> in %s", child->getSourceLocation());
        for (const auto& [attr, val] : child->getAttributes()) {
            if (attr != "id" && attr != "slotId" && attr != "channels" && attr != "payloadBytes" &&
                    attr != "payloadFormat" && attr != "mode" && attr != "period" &&
                    attr != "minimumInterarrival" && attr != "maximumAdditionalDelay" &&
                    attr != "cycleRepetition" && attr != "cycleOffset" && attr != "phase")
                throw cRuntimeError("Unknown attribute '%s' in <stream> in %s", attr.c_str(), child->getSourceLocation());
        }
        ConfiguredStream stream;
        stream.id = parsePositiveUint32Attr(*child, "id");
        if (!seenIds.insert(stream.id).second)
            throw cRuntimeError("Duplicate FlexRay stream id %u in %s", stream.id, child->getSourceLocation());
        stream.slotId = parseIntAttr(*child, "slotId");
        if (stream.slotId < 1 || stream.slotId > 2047)
            throw cRuntimeError("Invalid FlexRay stream %u slotId %d in %s", stream.id, stream.slotId, child->getSourceLocation());
        const char *chAttr = child->getAttribute("channels");
        if (chAttr == nullptr || (strcmp(chAttr, "A") != 0 && strcmp(chAttr, "B") != 0 && strcmp(chAttr, "AB") != 0))
            throw cRuntimeError("FlexRay stream %u channels must be A, B, or AB in %s", stream.id, child->getSourceLocation());
        stream.channels = chAttr;
        const char *fmtAttr = child->getAttribute("payloadFormat");
        if (fmtAttr == nullptr || strcmp(fmtAttr, "counter") == 0)
            stream.payloadFormat = PayloadFormat::COUNTER;
        else if (strcmp(fmtAttr, "identified") == 0)
            stream.payloadFormat = PayloadFormat::IDENTIFIED;
        else
            throw cRuntimeError("FlexRay stream %u payloadFormat must be counter or identified in %s",
                    stream.id, child->getSourceLocation());
        stream.payloadBytes = parseIntAttr(*child, "payloadBytes");
        int minBytes = stream.payloadFormat == PayloadFormat::IDENTIFIED ? 8 : 2;
        if (stream.payloadBytes < minBytes || stream.payloadBytes % 2 != 0)
            throw cRuntimeError("FlexRay stream %u payloadBytes must be even and >= %d in %s",
                    stream.id, minBytes, child->getSourceLocation());
        int defRep = 1;
        int defOff = 0;
        stream.cycleRepetition = parseIntAttr(*child, "cycleRepetition", &defRep);
        stream.cycleOffset = parseIntAttr(*child, "cycleOffset", &defOff);
        if (stream.cycleRepetition < 1 || stream.cycleOffset < 0)
            throw cRuntimeError("Invalid cycleRepetition/cycleOffset on FlexRay stream %u in %s",
                    stream.id, child->getSourceLocation());
        const char *modeAttr = child->getAttribute("mode");
        if (modeAttr == nullptr || strcmp(modeAttr, "periodic") == 0) {
            stream.sporadic = false;
            if (child->getAttribute("minimumInterarrival") != nullptr ||
                    child->getAttribute("maximumAdditionalDelay") != nullptr)
                throw cRuntimeError("Periodic FlexRay stream %u cannot specify sporadic interarrival attributes in %s",
                        stream.id, child->getSourceLocation());
            const char *periodAttr = child->getAttribute("period");
            if (periodAttr == nullptr || *periodAttr == '\0')
                throw cRuntimeError("Missing period on FlexRay stream %u in %s", stream.id, child->getSourceLocation());
            stream.period = SimTime::parse(periodAttr);
            if (stream.period <= SIMTIME_ZERO)
                throw cRuntimeError("FlexRay stream %u period must be positive in %s", stream.id, child->getSourceLocation());
        }
        else if (strcmp(modeAttr, "sporadic") == 0) {
            stream.sporadic = true;
            if (child->getAttribute("period") != nullptr)
                throw cRuntimeError("Sporadic FlexRay stream %u cannot specify period in %s",
                        stream.id, child->getSourceLocation());
            const char *minAttr = child->getAttribute("minimumInterarrival");
            const char *maxAttr = child->getAttribute("maximumAdditionalDelay");
            if (minAttr == nullptr || *minAttr == '\0' || maxAttr == nullptr || *maxAttr == '\0')
                throw cRuntimeError("Sporadic FlexRay stream %u requires minimumInterarrival and maximumAdditionalDelay in %s",
                        stream.id, child->getSourceLocation());
            stream.minimumInterarrival = SimTime::parse(minAttr);
            stream.maximumAdditionalDelay = SimTime::parse(maxAttr);
            if (stream.minimumInterarrival <= SIMTIME_ZERO || stream.maximumAdditionalDelay < SIMTIME_ZERO)
                throw cRuntimeError("Invalid sporadic interarrival bounds on FlexRay stream %u in %s",
                        stream.id, child->getSourceLocation());
        }
        else {
            throw cRuntimeError("FlexRay stream %u mode must be periodic or sporadic in %s",
                    stream.id, child->getSourceLocation());
        }
        const char *phaseAttr = child->getAttribute("phase");
        stream.phase = phaseAttr != nullptr ? SimTime::parse(phaseAttr) : SIMTIME_ZERO;
        if (stream.phase < SIMTIME_ZERO)
            throw cRuntimeError("FlexRay stream %u phase must be non-negative in %s", stream.id, child->getSourceLocation());
        streams.push_back(std::move(stream));
        streams.back().timer = new cMessage("streamTimer");
        streams.back().timer->setContextPointer(&streams.back());
    }
}

void FlexRayDemoApp::validateTrafficConfiguration()
{
    if (streams.empty())
        return;
    const auto& cycle = configuration->getCycle();
    const auto& node = configuration->getNode(par("nodeName").stringValue());
    std::set<std::tuple<int, int, int, int>> usedBuffers;
    for (auto& stream : streams) {
        stream.counter = 0;
        for (char c : stream.channels) {
            int ch = c - 'A';
            if (!node.channels[ch])
                throw cRuntimeError("FlexRay stream %u references unattached channel %c on node '%s'",
                        stream.id, c, par("nodeName").stringValue());
            if (!usedBuffers.emplace(stream.slotId, ch, stream.cycleRepetition, stream.cycleOffset).second)
                throw cRuntimeError("Multiple FlexRay streams share buffer (slot=%d, channel=%c, rep=%d, offset=%d)",
                        stream.slotId, c, stream.cycleRepetition, stream.cycleOffset);
            const FlexRayTransmitConfiguration *matched = nullptr;
            for (const auto& entry : node.transmit) {
                if (entry.key.slotId == stream.slotId && static_cast<int>(entry.key.channel) == ch &&
                        entry.key.cycleRepetition == stream.cycleRepetition &&
                        entry.key.cycleOffset == stream.cycleOffset) {
                    matched = &entry;
                    break;
                }
            }
            if (matched == nullptr)
                throw cRuntimeError("No matching transmit buffer for FlexRay stream %u (slot=%d, channel=%c, rep=%d, offset=%d)",
                        stream.id, stream.slotId, c, stream.cycleRepetition, stream.cycleOffset);
            if (stream.slotId <= cycle.staticSlots) {
                if (stream.payloadBytes > 2 * cycle.staticPayloadWords)
                    throw cRuntimeError("Static FlexRay stream %u payloadBytes %d exceeds slot capacity %d",
                            stream.id, stream.payloadBytes, 2 * cycle.staticPayloadWords);
            }
            else if (stream.payloadBytes != 2 * matched->payloadWords) {
                throw cRuntimeError("Dynamic FlexRay stream %u payloadBytes %d must equal buffer capacity %d",
                        stream.id, stream.payloadBytes, 2 * matched->payloadWords);
            }
        }
    }
}

void FlexRayDemoApp::parseReceptionConfiguration()
{
    auto *root = par("reception").xmlValue();
    if (root == nullptr || strcmp(root->getTagName(), "reception") != 0)
        throw cRuntimeError("FlexRayDemoApp reception root element must be <reception>");
    if (root->getFirstChild() == nullptr)
        return;
    struct ReceptionSpec {
        PayloadFormat format;
        int bytes;
        ReceptionPolicy policy;
    };
    std::map<uint32_t, ReceptionSpec> streamSpecs;
    for (auto *child = root->getFirstChild(); child != nullptr; child = child->getNextSibling()) {
        if (strcmp(child->getTagName(), "stream") != 0)
            throw cRuntimeError("Unexpected element <%s> inside <reception> in %s",
                    child->getTagName(), child->getSourceLocation());
        if (child->getFirstChild() != nullptr)
            throw cRuntimeError("Unexpected child element inside <reception><stream> in %s", child->getSourceLocation());
        for (const auto& [attr, val] : child->getAttributes()) {
            if (attr != "id" && attr != "slotId" && attr != "channels" && attr != "payloadFormat" &&
                    attr != "payloadBytes" && attr != "receptionPolicy")
                throw cRuntimeError("Unknown attribute '%s' in <reception><stream> in %s",
                        attr.c_str(), child->getSourceLocation());
        }
        ReceptionConfig rc;
        rc.id = parsePositiveUint32Attr(*child, "id");
        rc.slotId = parseIntAttr(*child, "slotId");
        if (rc.slotId < 1 || rc.slotId > 2047)
            throw cRuntimeError("Invalid FlexRay reception stream %u slotId %d in %s",
                    rc.id, rc.slotId, child->getSourceLocation());
        const char *chAttr = child->getAttribute("channels");
        if (chAttr == nullptr || (strcmp(chAttr, "A") != 0 && strcmp(chAttr, "B") != 0 && strcmp(chAttr, "AB") != 0))
            throw cRuntimeError("FlexRay reception stream %u channels must be A, B, or AB in %s",
                    rc.id, child->getSourceLocation());
        rc.channels = chAttr;
        const char *fmtAttr = child->getAttribute("payloadFormat");
        if (fmtAttr == nullptr || strcmp(fmtAttr, "identified") != 0)
            throw cRuntimeError("FlexRay reception stream %u payloadFormat must be identified in %s",
                    rc.id, child->getSourceLocation());
        rc.payloadFormat = PayloadFormat::IDENTIFIED;
        rc.payloadBytes = parseIntAttr(*child, "payloadBytes");
        if (rc.payloadBytes < 8 || rc.payloadBytes % 2 != 0)
            throw cRuntimeError("FlexRay reception stream %u payloadBytes must be even and >= 8 in %s",
                    rc.id, child->getSourceLocation());
        const char *policyAttr = child->getAttribute("receptionPolicy");
        if (policyAttr == nullptr || strcmp(policyAttr, "independent") == 0)
            rc.receptionPolicy = ReceptionPolicy::INDEPENDENT;
        else if (strcmp(policyAttr, "latestValue") == 0)
            rc.receptionPolicy = ReceptionPolicy::LATEST_VALUE;
        else
            throw cRuntimeError("Invalid FlexRay reception stream %u receptionPolicy '%s' in %s",
                    rc.id, policyAttr, child->getSourceLocation());
        auto [it, inserted] = streamSpecs.try_emplace(rc.id, ReceptionSpec{rc.payloadFormat, rc.payloadBytes, rc.receptionPolicy});
        if (!inserted && (it->second.format != rc.payloadFormat || it->second.bytes != rc.payloadBytes ||
                it->second.policy != rc.receptionPolicy))
            throw cRuntimeError("Inconsistent FlexRay reception specification for stream id %u in %s",
                    rc.id, child->getSourceLocation());
        receptionConfigs.push_back(std::move(rc));
    }
}

void FlexRayDemoApp::validateReceptionConfiguration()
{
    receptionMap.clear();
    if (receptionConfigs.empty())
        return;
    const auto& cycle = configuration->getCycle();
    const auto& node = configuration->getNode(par("nodeName").stringValue());
    staticSlots = cycle.staticSlots;
    int maxSlot = std::min(2047, cycle.staticSlots + cycle.minislots);
    for (const auto& rc : receptionConfigs) {
        if (rc.slotId > maxSlot)
            throw cRuntimeError("FlexRay reception stream %u slotId %d exceeds maximum %d",
                    rc.id, rc.slotId, maxSlot);
        if (rc.slotId <= cycle.staticSlots) {
            if (rc.payloadBytes > 2 * cycle.staticPayloadWords)
                throw cRuntimeError("Static FlexRay reception stream %u payloadBytes %d exceeds slot capacity %d",
                        rc.id, rc.payloadBytes, 2 * cycle.staticPayloadWords);
        }
        else if (rc.payloadBytes > 254) {
            throw cRuntimeError("Dynamic FlexRay reception stream %u payloadBytes %d exceeds 254",
                    rc.id, rc.payloadBytes);
        }
        for (char c : rc.channels) {
            int ch = c - 'A';
            if (!node.channels[ch])
                throw cRuntimeError("FlexRay reception stream %u references unattached channel %c on node '%s'",
                        rc.id, c, par("nodeName").stringValue());
            if (!receptionMap.emplace(std::make_pair(rc.slotId, ch),
                    ReceptionMapping{rc.id, rc.payloadBytes, rc.receptionPolicy}).second)
                throw cRuntimeError("Duplicate FlexRay reception mapping for slot %d channel %c", rc.slotId, c);
        }
    }
}

void FlexRayDemoApp::handleStartOperation(LifecycleOperation *operation)
{
    configured = false;
    started = false;
    sequence = 0;
    wakeupIndex = 0;
    validateTrafficConfiguration();
    validateReceptionConfiguration();
    awakeDrivers = par("initiallyAwake") ? attachedDrivers : 0;
    scheduleAt(simTime(), bootTimer);
    scheduleAt(std::max(simTime(), simtime_t(par("runAt"))), runTimer);
}

void FlexRayDemoApp::handleStopOperation(LifecycleOperation *operation)
{
    clearTimers();
}

void FlexRayDemoApp::handleCrashOperation(LifecycleOperation *operation)
{
    clearTimers();
}

void FlexRayDemoApp::clearTimers()
{
    cancelEvent(bootTimer);
    cancelEvent(runTimer);
    cancelEvent(staticWriteTimer);
    cancelEvent(dynamicWriteTimer);
    for (auto& stream : streams)
        cancelEvent(stream.timer);
}

void FlexRayDemoApp::handleMessageWhenUp(cMessage *message)
{
    if (message->isSelfMessage()) {
        if (message == bootTimer)
            wakeNextChannel();
        else if (message == runTimer)
            maybeRun();
        else if (message == staticWriteTimer) {
            writeBuffers(par("staticChannels"), par("staticSlot"), 1);
            scheduleAfter(par("staticWriteInterval"), staticWriteTimer);
        }
        else if (message == dynamicWriteTimer) {
            writeBuffers(par("dynamicChannels"), par("dynamicSlot"), par("dynamicCycleRepetition"));
            scheduleAfter(par("dynamicWriteInterval"), dynamicWriteTimer);
        }
        else {
            auto *stream = static_cast<ConfiguredStream *>(message->getContextPointer());
            writeStream(*stream);
            simtime_t delay = stream->period;
            if (stream->sporadic) {
                delay = stream->minimumInterarrival;
                if (stream->maximumAdditionalDelay > SIMTIME_ZERO) {
                    simtime_t sample = delay + SimTime(uniform(0.0, stream->maximumAdditionalDelay.dbl()));
                    if (sample > delay)
                        delay = sample;
                }
            }
            scheduleAfter(delay, message);
        }
    }
    else {
        std::unique_ptr<cMessage> owner(message);
        if (auto packet = dynamic_cast<Packet *>(message)) {
            const auto& indication = packet->getTag<FlexRayInd>();
            emit(receivedSignals.at(indication->getChannel()), static_cast<long>(indication->getSlotId()));
            handleReceivedPayload(*packet, *indication);
        }
        else
            handleStatus(*check_and_cast<Message *>(message)->getTag<FlexRayStatusInd>());
    }
}

void FlexRayDemoApp::handleReceivedPayload(Packet& packet, const FlexRayInd& indication)
{
    auto it = receptionMap.find({indication.getSlotId(), indication.getChannel()});
    if (it == receptionMap.end())
        return;
    const auto& bytes = packet.peekDataAsBytes()->getBytes();
    int channel = indication.getChannel();
    if (bytes.size() < 8) {
        onIdentifiedRejected("tooShort", std::nullopt, std::nullopt, channel);
        return;
    }
    auto header = decodeIdentifiedApplicationHeader(bytes);
    bool lenOk = indication.getSlotId() <= staticSlots ?
        static_cast<int>(bytes.size()) >= it->second.payloadBytes :
        static_cast<int>(bytes.size()) == it->second.payloadBytes;
    if (!lenOk) {
        onIdentifiedRejected("lengthMismatch", header->streamId, header->sequence, channel);
        return;
    }
    if (header->streamId != it->second.streamId) {
        onIdentifiedRejected("unexpectedStreamId", header->streamId, header->sequence, channel);
        return;
    }
    int usefulBytes = it->second.payloadBytes - 8;
    FlexRayApplicationEvent receivedEvent;
    receivedEvent.kind = FlexRayApplicationEvent::Kind::RECEIVED;
    receivedEvent.streamId = header->streamId;
    receivedEvent.sequence = header->sequence;
    receivedEvent.channel = channel;
    receivedEvent.usefulBytes = usefulBytes;
    emit(applicationEventSignal, &receivedEvent);
    if (it->second.receptionPolicy == ReceptionPolicy::INDEPENDENT) {
        onIdentifiedAccepted(header->streamId, header->sequence, channel, usefulBytes);
        return;
    }
    auto& highest = highestSequenceByStream[header->streamId];
    if (!highest || header->sequence > *highest) {
        highest = header->sequence;
        onIdentifiedAccepted(header->streamId, header->sequence, channel, usefulBytes);
    }
    else {
        FlexRayApplicationEvent suppressed;
        suppressed.kind = header->sequence == *highest ?
            FlexRayApplicationEvent::Kind::EQUAL_SEQUENCE_SUPPRESSED :
            FlexRayApplicationEvent::Kind::OBSOLETE_SUPPRESSED;
        suppressed.streamId = header->streamId;
        suppressed.sequence = header->sequence;
        suppressed.channel = channel;
        suppressed.usefulBytes = usefulBytes;
        emit(applicationEventSignal, &suppressed);
    }
}

void FlexRayDemoApp::onIdentifiedAccepted(uint32_t streamId, uint32_t sequence, int channel, int usefulBytes)
{
    FlexRayApplicationEvent event;
    event.kind = FlexRayApplicationEvent::Kind::ACCEPTED;
    event.streamId = streamId;
    event.sequence = sequence;
    event.channel = channel;
    event.usefulBytes = usefulBytes;
    emit(applicationEventSignal, &event);
    EV_INFO << "Accepted identified FlexRay payload stream=" << streamId << " seq=" << sequence
            << " channel=" << "AB"[channel] << " usefulBytes=" << usefulBytes << endl;
}

void FlexRayDemoApp::onIdentifiedRejected(const char *reason, std::optional<uint32_t> streamId,
        std::optional<uint32_t> sequence, int channel)
{
    FlexRayApplicationEvent event;
    event.kind = FlexRayApplicationEvent::Kind::REJECTED;
    event.streamId = streamId;
    event.sequence = sequence;
    event.channel = channel;
    event.rejectionReason = reason != nullptr ? reason : "";
    emit(applicationEventSignal, &event);
    EV_WARN << "Rejected identified FlexRay payload reason=" << reason << " channel=" << "AB"[channel]
            << " stream=" << (streamId ? std::to_string(*streamId) : "-")
            << " seq=" << (sequence ? std::to_string(*sequence) : "-") << endl;
}

void FlexRayDemoApp::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void FlexRayDemoApp::wakeNextChannel()
{
    if (wakeupIndex == wakeupChannels.size()) {
        maybeRun();
        return;
    }
    int channel = wakeupChannels[wakeupIndex] - 'A';
    if (configured)
        issueCommand(FLEXRAY_CONFIG);
    issueCommand(FLEXRAY_SELECT_WAKEUP_CHANNEL, channel);
    issueCommand(FLEXRAY_CONFIG_COMPLETE);
    configured = true;
    issueCommand(FLEXRAY_WAKEUP);
}

void FlexRayDemoApp::handleStatus(const FlexRayStatusInd& status)
{
    if (status.getStatus() == FLEXRAY_REMOTE_WAKEUP) {
        int channel = status.getChannel();
        awakeDrivers |= 1U << channel;
        emit(remoteWakeupChannelSignal, static_cast<long>(channel));
        issueCommand(FLEXRAY_ENABLE_DRIVER, channel);
        maybeRun();
    }
    else if (status.getResult() == FLEXRAY_TRANSMITTED || status.getResult() == FLEXRAY_RECEIVED_WUP ||
            status.getResult() == FLEXRAY_RECEIVED_HEADER) {
        emit(wakeupCompletedChannelSignal, static_cast<long>(status.getChannel()));
        wakeupIndex++;
        wakeNextChannel();
    }
    else
        EV_WARN << "FlexRay wakeup failed with status " << status.getResult() << EV_ENDL;
}

void FlexRayDemoApp::maybeRun()
{
    if (started || wakeupIndex != wakeupChannels.size() || awakeDrivers != attachedDrivers || simTime() < simtime_t(par("runAt")))
        return;
    started = true;
    if (!configured)
        issueCommand(FLEXRAY_CONFIG_COMPLETE);
    if (par("coldstarter").boolValue())
        issueCommand(FLEXRAY_ALLOW_COLDSTART);
    issueCommand(FLEXRAY_RUN);
    emit(runIssuedSignal, 1L);
    if (!streams.empty()) {
        for (auto& stream : streams)
            scheduleAt(simTime() + stream.phase, stream.timer);
    }
    else {
        if (par("staticSlot").intValue() != 0)
            scheduleAt(simTime(), staticWriteTimer);
        if (par("dynamicSlot").intValue() != 0)
            scheduleAt(simTime(), dynamicWriteTimer);
    }
}

void FlexRayDemoApp::writeStream(ConfiguredStream& stream)
{
    std::vector<uint8_t> bytes;
    if (stream.payloadFormat == PayloadFormat::IDENTIFIED) {
        if (stream.nextSequence > UINT32_MAX)
            throw cRuntimeError("FlexRay identified stream %u sequence overflow", stream.id);
        uint32_t seq = static_cast<uint32_t>(stream.nextSequence++);
        bytes = encodeIdentifiedApplicationPayload(stream.id, seq, stream.payloadBytes);
        FlexRayApplicationEvent generatedEvent;
        generatedEvent.kind = FlexRayApplicationEvent::Kind::GENERATED;
        generatedEvent.streamId = stream.id;
        generatedEvent.sequence = seq;
        generatedEvent.channel = -1;
        generatedEvent.usefulBytes = stream.payloadBytes - 8;
        emit(applicationEventSignal, &generatedEvent);
    }
    else {
        bytes.assign(stream.payloadBytes, 0);
        bytes[0] = static_cast<uint8_t>((stream.counter >> 8) & 0xff);
        bytes[1] = static_cast<uint8_t>(stream.counter & 0xff);
        stream.counter = static_cast<uint16_t>((stream.counter + 1) & 0xffff);
    }
    auto payload = makeShared<BytesChunk>(bytes);
    for (char c : stream.channels) {
        auto packet = new Packet("flexRayHostWrite", payload);
        auto request = packet->addTag<FlexRayReq>();
        request->setSlotId(stream.slotId);
        request->setChannel(c - 'A');
        request->setCycleRepetition(stream.cycleRepetition);
        request->setCycleOffset(stream.cycleOffset);
        auto dispatch = packet->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(packet, "flexrayOut");
    }
}

void FlexRayDemoApp::issueCommand(FlexRayHostCommand command, int channel)
{
    auto message = new Message("flexRayHostCommand");
    auto request = message->addTag<FlexRayCommandReq>();
    request->setCommand(command);
    request->setChannel(channel);
    auto dispatch = message->addTag<DispatchProtocolReq>();
    dispatch->setProtocol(&flexrayProtocol);
    dispatch->setServicePrimitive(SP_REQUEST);
    send(message, "flexrayOut");
}

void FlexRayDemoApp::writeBuffers(const char *channels, int slotId, int repetition)
{
    auto payload = makeShared<BytesChunk>(std::vector<uint8_t>{static_cast<uint8_t>(getParentModule()->getIndex()), sequence++});
    for (auto channel : std::string(channels)) {
        auto packet = new Packet("flexRayHostWrite", payload);
        auto request = packet->addTag<FlexRayReq>();
        request->setSlotId(slotId);
        request->setChannel(channel - 'A');
        request->setCycleRepetition(repetition);
        auto dispatch = packet->addTag<DispatchProtocolReq>();
        dispatch->setProtocol(&flexrayProtocol);
        dispatch->setServicePrimitive(SP_REQUEST);
        send(packet, "flexrayOut");
    }
}

} // namespace inet::flexray
