//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/can/CanPhy.h"

#include <cstdlib>

#include "inet/common/packet/Packet.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet {
namespace physicallayer {

using namespace inet::can;

Define_Module(CanPhy);

void CanPhy::initialize()
{
    nominalBitrate = bps(par("nominalBitrate"));
    fdDataBitrate = bps(par("fdDataBitrate"));
    xlDataBitrate = bps(par("xlDataBitrate"));
    stuffingMode = CanBitTiming::parseStuffingMode(par("stuffingMode"));
    bitErrorRate = par("bitErrorRate");

    errorFrameIndices.clear();
    cStringTokenizer tok(par("errorFrameSchedule"), ", ");
    while (tok.hasMoreTokens()) {
        int idx = std::atoi(tok.nextToken());
        if (idx > 0)
            errorFrameIndices.insert(idx);
    }
}

bool CanPhy::shouldInjectError()
{
    ++txAttemptCount;
    if (errorFrameIndices.count(txAttemptCount) > 0)
        return true;
    if (bitErrorRate > 0.0 && uniform(0.0, 1.0) < bitErrorRate)
        return true;
    return false;
}

void CanPhy::handleMessage(cMessage *msg)
{
    if (msg->arrivedOn("upperLayerIn")) {
        if (auto sig = dynamic_cast<CanSignal *>(msg)) {
            sig->setNominalBitrate(nominalBitrate);
            sig->setFdDataBitrate(fdDataBitrate);
            sig->setXlDataBitrate(xlDataBitrate);
            if (sig->getSignalType() == CAN_SIG_ARB_BID) {
                auto pkt = check_and_cast<Packet *>(sig->getEncapsulatedPacket());
                const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
                std::vector<uint8_t> payloadBytes;
                b hdrLen = hdr->getChunkLength();
                if (!hdr->getRtr() && pkt->getDataLength() > hdrLen) {
                    auto raw = pkt->peekDataAt<BytesChunk>(hdrLen, pkt->getDataLength() - hdrLen);
                    payloadBytes = raw->getBytes();
                }
                auto timing = CanBitTiming::computeFrameDuration(
                    *hdr, payloadBytes, nominalBitrate, fdDataBitrate, xlDataBitrate, stuffingMode);
                sig->setFrameDuration(timing.duration);
                sig->setIfsDuration(SimTime(3.0 / nominalBitrate.get()));
                if (shouldInjectError())
                    sig->setBitErrorInjected(true);
            }
            send(sig, "phys$o");
        }
        else {
            delete msg;
        }
    }
    else {
        // From CanBus -> forward up to CanMac
        send(msg, "upperLayerOut");
    }
}

} // namespace physicallayer
} // namespace inet
