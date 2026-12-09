//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYEVENTRECORDER_H
#define __INET_FLEXRAYEVENTRECORDER_H

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "inet/applications/flexray/FlexRayApplicationEvent.h"
#include "inet/common/SimpleModule.h"
#include "inet/linklayer/flexray/FlexRayBufferEvent.h"

namespace inet::flexray {

class INET_API FlexRayEventRecorder : public SimpleModule, public cListener
{
  protected:
    bool enabled = false;
    std::filesystem::path outputDirectory;
    std::string outputPrefix;

    std::ofstream applicationStream;
    std::ofstream bufferStream;
    std::vector<std::string> applicationSourcePaths;
    std::vector<std::string> bufferSourcePaths;
    std::vector<std::string> rejectionSourcePaths;
    std::map<std::string, std::map<std::string, long>> frameRejections;
    std::vector<std::pair<opp_component_ptr<cModule>, simsignal_t>> subscriptions;

    simsignal_t applicationEventSignal = -1;
    simsignal_t bufferEventSignal = -1;
    simsignal_t frameRejectedSignal = -1;

    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override;
    void finish() override;

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override;
    void receiveSignal(cComponent *source, simsignal_t signal, const char *value, cObject *details) override;

    void subscribeSources(const char *paramName, simsignal_t signal, std::vector<std::string>& outPaths);
    void checkNoOverwrite(const std::filesystem::path& path) const;
    void writeApplicationEvent(cComponent *source, const FlexRayApplicationEvent& event);
    void writeBufferEvent(cComponent *source, const FlexRayBufferEvent& event);
    void writeManifest() const;

  public:
    ~FlexRayEventRecorder() override;
};

} // namespace inet::flexray

#endif
