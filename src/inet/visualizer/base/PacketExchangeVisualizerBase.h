//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_PACKETEXCHANGEVISUALIZERBASE_H
#define __INET_PACKETEXCHANGEVISUALIZERBASE_H

#include <deque>

#include "inet/common/packet/PacketFilter.h"
#include "inet/visualizer/base/VisualizerBase.h"
#include "inet/visualizer/util/NetworkNodeFilter.h"

namespace inet {
namespace visualizer {

class INET_API PacketExchangeVisualizerBase : public VisualizerBase, public cListener
{
  protected:
    struct Submission {
        msgid_t treeId;
        int originId;
        simtime_t time;
        std::string name;
        int64_t bitLength;
    };

    simsignal_t startSignal = SIMSIGNAL_NULL;
    simsignal_t endSignal = SIMSIGNAL_NULL;
    cPatternMatcher moduleFilter;
    NetworkNodeFilter senderFilter;
    NetworkNodeFilter receiverFilter;
    PacketFilter packetFilter;
    size_t maxSubmissions = 0;
    size_t maxExchanges = 0;
    simtime_t fadeOutTime;
    std::deque<Submission> submissions;
    int64_t submitted = 0;
    int64_t received = 0;

    virtual void initialize(int stage) override;
    virtual void preDelete(cComponent *root) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void recordDelivery(const Submission& submission, cModule *origin, cModule *receiver) = 0;
};

} // namespace visualizer
} // namespace inet

#endif
