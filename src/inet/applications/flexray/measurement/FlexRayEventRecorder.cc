//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/flexray/measurement/FlexRayEventRecorder.h"

#include <sstream>

namespace omnetpp {
extern cConfigOption *CFGID_SEED_SET;
}

namespace inet::flexray {

Define_Module(FlexRayEventRecorder);

namespace {

const char *appEventKindName(FlexRayApplicationEvent::Kind kind)
{
    switch (kind) {
        case FlexRayApplicationEvent::Kind::GENERATED: return "generated";
        case FlexRayApplicationEvent::Kind::RECEIVED: return "received";
        case FlexRayApplicationEvent::Kind::ACCEPTED: return "accepted";
        case FlexRayApplicationEvent::Kind::REJECTED: return "rejected";
    }
    return "unknown";
}

const char *bufferEventKindName(FlexRayBufferEvent::Kind kind)
{
    switch (kind) {
        case FlexRayBufferEvent::Kind::BUFFER_UPDATED: return "bufferUpdated";
        case FlexRayBufferEvent::Kind::BUFFER_INVALIDATED: return "bufferInvalidated";
        case FlexRayBufferEvent::Kind::SNAPSHOT_SELECTED: return "snapshotSelected";
        case FlexRayBufferEvent::Kind::SNAPSHOT_RESOLVED: return "snapshotResolved";
        case FlexRayBufferEvent::Kind::BUFFER_CLEARED: return "bufferCleared";
        case FlexRayBufferEvent::Kind::WRITE_REJECTED: return "writeRejected";
    }
    return "unknown";
}

std::string jsonEscape(const std::string& input)
{
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char ch : input) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (ch < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", ch);
                    out += buf;
                }
                else
                    out.push_back(static_cast<char>(ch));
                break;
        }
    }
    return out;
}

std::string jsonStringArray(const std::vector<std::string>& items)
{
    std::ostringstream os;
    os << "[";
    for (size_t i = 0; i < items.size(); i++) {
        if (i > 0)
            os << ", ";
        os << "\"" << jsonEscape(items[i]) << "\"";
    }
    os << "]";
    return os.str();
}

} // namespace

FlexRayEventRecorder::~FlexRayEventRecorder()
{
    for (const auto& [modulePtr, signal] : subscriptions) {
        if (modulePtr != nullptr)
            modulePtr->unsubscribe(signal, this);
    }
    subscriptions.clear();
    if (applicationStream.is_open())
        applicationStream.close();
    if (bufferStream.is_open())
        bufferStream.close();
}

void FlexRayEventRecorder::checkNoOverwrite(const std::filesystem::path& path) const
{
    if (std::filesystem::exists(path))
        throw cRuntimeError("FlexRayEventRecorder refuses to overwrite existing file '%s'", path.string().c_str());
}

void FlexRayEventRecorder::subscribeSources(const char *paramName, simsignal_t signal, std::vector<std::string>& outPaths)
{
    for (const auto& token : cStringTokenizer(par(paramName).stringValue()).asVector()) {
        cModule *mod = findModuleByPath(token.c_str());
        if (mod == nullptr)
            throw cRuntimeError("FlexRayEventRecorder could not find %s module '%s'", paramName, token.c_str());
        std::string fullPath = mod->getFullPath();
        mod->subscribe(signal, this);
        subscriptions.emplace_back(opp_component_ptr<cModule>(mod), signal);
        outPaths.push_back(fullPath);
    }
}

void FlexRayEventRecorder::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        enabled = par("enabled").boolValue();
        if (!enabled)
            return;
        outputPrefix = par("outputPrefix").stdstringValue();
        if (outputPrefix.empty())
            throw cRuntimeError("FlexRayEventRecorder requires a non-empty outputPrefix when enabled");
        std::string appRaw = par("applicationSources").stdstringValue();
        std::string bufRaw = par("bufferSources").stdstringValue();
        std::string rejRaw = par("rejectionSources").stdstringValue();
        if (cStringTokenizer(appRaw.c_str()).asVector().empty() &&
                cStringTokenizer(bufRaw.c_str()).asVector().empty() &&
                cStringTokenizer(rejRaw.c_str()).asVector().empty())
            throw cRuntimeError("FlexRayEventRecorder requires at least one non-empty source list when enabled");

        std::string resolvedDir = getEnvir()->getConfig()->substituteVariables(par("outputDir").stringValue());
        outputDirectory = resolvedDir.empty() ? std::filesystem::path(".") : std::filesystem::path(resolvedDir);
        std::filesystem::create_directories(outputDirectory);

        checkNoOverwrite(outputDirectory / (outputPrefix + "-manifest.json"));
        applicationEventSignal = registerSignal("applicationEvent");
        bufferEventSignal = registerSignal("bufferEvent");
        frameRejectedSignal = registerSignal("frameRejected");

        subscribeSources("applicationSources", applicationEventSignal, applicationSourcePaths);
        subscribeSources("bufferSources", bufferEventSignal, bufferSourcePaths);
        subscribeSources("rejectionSources", frameRejectedSignal, rejectionSourcePaths);
        for (const auto& path : rejectionSourcePaths)
            frameRejections.try_emplace(path);

        if (!applicationSourcePaths.empty()) {
            auto appPath = outputDirectory / (outputPrefix + "-application-events.tsv");
            checkNoOverwrite(appPath);
            applicationStream.open(appPath, std::ios::out | std::ios::trunc);
            if (!applicationStream.is_open())
                throw cRuntimeError("FlexRayEventRecorder failed to open '%s'", appPath.string().c_str());
            applicationStream << "time\tsource\tevent\tstreamId\tsequence\tchannel\tusefulBytes\trejectionReason\n";
        }
        if (!bufferSourcePaths.empty()) {
            auto bufPath = outputDirectory / (outputPrefix + "-buffer-events.tsv");
            checkNoOverwrite(bufPath);
            bufferStream.open(bufPath, std::ios::out | std::ios::trunc);
            if (!bufferStream.is_open())
                throw cRuntimeError("FlexRayEventRecorder failed to open '%s'", bufPath.string().c_str());
            bufferStream << "time\tsource\tevent\tslotId\tchannel\tcycleRepetition\tcycleOffset\tversion\tpreviousValidVersion\tframeSent\treason\n";
        }
    }
}

void FlexRayEventRecorder::receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details)
{
    if (!enabled)
        return;
    if (signal == applicationEventSignal) {
        if (const auto *event = dynamic_cast<const FlexRayApplicationEvent *>(object))
            writeApplicationEvent(source, *event);
    }
    else if (signal == bufferEventSignal) {
        if (const auto *event = dynamic_cast<const FlexRayBufferEvent *>(object))
            writeBufferEvent(source, *event);
    }
}

void FlexRayEventRecorder::receiveSignal(cComponent *source, simsignal_t signal, const char *value, cObject *details)
{
    if (!enabled || signal != frameRejectedSignal)
        return;
    frameRejections[source->getFullPath()][value != nullptr ? value : ""]++;
}

void FlexRayEventRecorder::writeApplicationEvent(cComponent *source, const FlexRayApplicationEvent& event)
{
    if (!applicationStream.is_open())
        return;
    applicationStream << simTime().str() << '\t'
                      << source->getFullPath() << '\t'
                      << appEventKindName(event.kind) << '\t'
                      << (event.streamId ? std::to_string(*event.streamId) : "") << '\t'
                      << (event.sequence ? std::to_string(*event.sequence) : "") << '\t'
                      << (event.channel >= 0 ? std::string(1, "AB"[event.channel]) : "") << '\t'
                      << (event.usefulBytes ? std::to_string(*event.usefulBytes) : "") << '\t'
                      << event.rejectionReason << '\n';
}

void FlexRayEventRecorder::writeBufferEvent(cComponent *source, const FlexRayBufferEvent& event)
{
    if (!bufferStream.is_open())
        return;
    bufferStream << simTime().str() << '\t'
                 << source->getFullPath() << '\t'
                 << bufferEventKindName(event.kind) << '\t';
    if (event.key) {
        bufferStream << event.key->slotId << '\t'
                     << "AB"[static_cast<int>(event.key->channel)] << '\t'
                     << event.key->cycleRepetition << '\t'
                     << event.key->cycleOffset << '\t';
    }
    else {
        bufferStream << "\t\t\t\t";
    }
    bufferStream << (event.version ? std::to_string(*event.version) : "") << '\t'
                 << (event.previousValidVersion ? std::to_string(*event.previousValidVersion) : "") << '\t'
                 << (event.frameSent ? (*event.frameSent ? "1" : "0") : "") << '\t'
                 << event.reason << '\n';
}

void FlexRayEventRecorder::finish()
{
    if (!enabled)
        return;
    if (applicationStream.is_open()) {
        applicationStream.flush();
        applicationStream.close();
    }
    if (bufferStream.is_open()) {
        bufferStream.flush();
        bufferStream.close();
    }
    writeManifest();
}

void FlexRayEventRecorder::writeManifest() const
{
    auto manifestPath = outputDirectory / (outputPrefix + "-manifest.json");
    checkNoOverwrite(manifestPath);
    std::ofstream out(manifestPath, std::ios::out | std::ios::trunc);
    if (!out.is_open())
        throw cRuntimeError("FlexRayEventRecorder failed to open '%s'", manifestPath.string().c_str());

    const auto *config = getEnvir()->getConfigEx();
    const char *runIdRaw = config->getVariable(CFGVAR_RUNID);
    std::string runId = runIdRaw != nullptr ? runIdRaw : "";
    std::string configName = config->getActiveConfigName() != nullptr ? config->getActiveConfigName() : "";
    int runNumber = config->getActiveRunNumber();
    long seedSet = getEnvir()->getConfig()->getAsInt(omnetpp::CFGID_SEED_SET);

    out << "{\n"
        << "  \"schemaVersion\": 1,\n"
        << "  \"completed\": true,\n"
        << "  \"runId\": \"" << jsonEscape(runId) << "\",\n"
        << "  \"configName\": \"" << jsonEscape(configName) << "\",\n"
        << "  \"runNumber\": " << runNumber << ",\n"
        << "  \"seedSet\": " << seedSet << ",\n"
        << "  \"traceStart\": \"0\",\n"
        << "  \"finishTime\": \"" << jsonEscape(simTime().str()) << "\",\n"
        << "  \"sources\": {\n"
        << "    \"application\": " << jsonStringArray(applicationSourcePaths) << ",\n"
        << "    \"buffer\": " << jsonStringArray(bufferSourcePaths) << ",\n"
        << "    \"wire\": [],\n"
        << "    \"rejection\": " << jsonStringArray(rejectionSourcePaths) << "\n"
        << "  },\n"
        << "  \"signals\": {\n"
        << "    \"application\": [\"applicationEvent\"],\n"
        << "    \"buffer\": [\"bufferEvent\"],\n"
        << "    \"wire\": [],\n"
        << "    \"rejection\": [\"frameRejected\"]\n"
        << "  },\n"
        << "  \"wireOperationalInterruptions\": {},\n"
        << "  \"frameRejections\": {";

    bool firstMod = true;
    for (const auto& [modPath, counts] : frameRejections) {
        if (!firstMod)
            out << ",";
        firstMod = false;
        out << "\n    \"" << jsonEscape(modPath) << "\": {";
        bool firstReason = true;
        for (const auto& [reason, count] : counts) {
            if (!firstReason)
                out << ", ";
            firstReason = false;
            out << "\"" << jsonEscape(reason) << "\": " << count;
        }
        out << "}";
    }
    if (!frameRejections.empty())
        out << "\n  ";
    out << "}\n}\n";
    out.flush();
    out.close();
}

} // namespace inet::flexray
