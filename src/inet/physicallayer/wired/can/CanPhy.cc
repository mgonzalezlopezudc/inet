//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/can/CanPhy.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "inet/common/packet/Packet.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet {
namespace physicallayer {

using namespace inet::can;

Define_Module(CanPhy);

simsignal_t CanPhy::canDynamicStuffBitsSignal = registerSignal("canDynamicStuffBits");
simsignal_t CanPhy::canFixedStuffBitsSignal = registerSignal("canFixedStuffBits");
simsignal_t CanPhy::canInjectedErrorTypeSignal = registerSignal("canInjectedErrorType");
simsignal_t CanPhy::canInjectedErrorBitPosSignal = registerSignal("canInjectedErrorBitPos");

CanPhy::~CanPhy()
{
    cancelAndDelete(overloadBurstTimer);
}

static void parseIndexSchedule(const char *str, std::set<int>& out)
{
    out.clear();
    cStringTokenizer tok(str, ", ");
    while (tok.hasMoreTokens()) {
        int idx = std::atoi(tok.nextToken());
        if (idx > 0)
            out.insert(idx);
    }
}

CanPhy::FaultModel CanPhy::parseFaultModel(const char *str)
{
    if (strcmp(str, "none") == 0)
        return FaultModel::NONE;
    if (strcmp(str, "ber") == 0)
        return FaultModel::BER;
    if (strcmp(str, "burst") == 0)
        return FaultModel::BURST;
    throw cRuntimeError("Invalid CanPhy faultModel '%s' (expected none|ber|burst)", str);
}

CanErrorType CanPhy::parseErrorType(const char *str)
{
    if (strcmp(str, "bit") == 0 || strcmp(str, "eof") == 0 || strcmp(str, "eofPenultimate") == 0)
        return CAN_ERR_BIT;
    if (strcmp(str, "stuff") == 0)
        return CAN_ERR_STUFF;
    if (strcmp(str, "crc") == 0)
        return CAN_ERR_CRC;
    if (strcmp(str, "pcrc") == 0)
        return CAN_ERR_PCRC;
    if (strcmp(str, "form") == 0)
        return CAN_ERR_FORM;
    if (strcmp(str, "ack") == 0)
        return CAN_ERR_ACK;
    throw cRuntimeError("Invalid CanPhy injectedErrorType '%s'", str);
}

void CanPhy::initialize()
{
    nominalBitrate = bps(par("nominalBitrate"));
    fdDataBitrate = bps(par("fdDataBitrate"));
    xlDataBitrate = bps(par("xlDataBitrate"));
    stuffingMode = CanBitTiming::parseStuffingMode(par("stuffingMode"));
    frameErrorRate = par("frameErrorRate");
    faultModel = parseFaultModel(par("faultModel"));
    nominalBitErrorRate = par("nominalBitErrorRate");
    dataBitErrorRate = par("dataBitErrorRate");
    burstGoodToBadProb = par("burstGoodToBadProb");
    burstBadToGoodProb = par("burstBadToGoodProb");
    burstGoodBitErrorRate = par("burstGoodBitErrorRate");
    burstBadBitErrorRate = par("burstBadBitErrorRate");
    injectedErrorType = parseErrorType(par("injectedErrorType"));
    injectFinalEofBit = strcmp(par("injectedErrorType").stringValue(), "eof") == 0;
    injectPenultimateEofBit = strcmp(par("injectedErrorType").stringValue(), "eofPenultimate") == 0;
    const char *scopeStr = par("faultScope");
    if (strcmp(scopeStr, "bus") == 0)
        localFaultOnly = false;
    else if (strcmp(scopeStr, "local") == 0)
        localFaultOnly = true;
    else
        throw cRuntimeError("Invalid CanPhy faultScope '%s' (expected bus|local)", scopeStr);

    overloadBurstCount = par("overloadBurstCount");
    enableBitTimingCheck = par("enableBitTimingCheck");
    timeQuanta = par("timeQuanta");
    propSeg = par("propSeg");
    phaseSeg1 = par("phaseSeg1");
    phaseSeg2 = par("phaseSeg2");
    sjw = par("sjw");
    oscillatorTolerance = par("oscillatorTolerance");
    sampleAlignedBrs = par("sampleAlignedBrs");
    fdDataSamplePoint = par("fdDataSamplePoint");
    transceiverLoopDelay = par("transceiverLoopDelay");
    enableTransmitterDelayCompensation = par("enableTransmitterDelayCompensation");
    fdSspOffset = par("fdSspOffset");
    xlSspOffset = par("xlSspOffset");
    if (transceiverLoopDelay < SIMTIME_ZERO || fdSspOffset < -1 || xlSspOffset < -1)
        throw cRuntimeError("Invalid CAN transceiver loop delay or secondary sample offset");
    if ((sampleAlignedBrs || enableTransmitterDelayCompensation || transceiverLoopDelay > SIMTIME_ZERO) &&
        (timeQuanta <= 0 || phaseSeg2 <= 0 || phaseSeg2 >= timeQuanta ||
        fdDataSamplePoint <= 0 || fdDataSamplePoint >= 1))
        throw cRuntimeError("CAN nominal and FD data sample points must be inside the bit time");

    parseIndexSchedule(par("errorFrameSchedule"), errorFrameIndices);
    parseIndexSchedule(par("rxErrorFrameSchedule"), rxErrorFrameIndices);
    parseIndexSchedule(par("overloadFrameSchedule"), overloadFrameIndices);

    overloadBurstTimer = new cMessage("canOverloadBurst");

    if (!rxErrorFrameIndices.empty() || (localFaultOnly && faultModel != FaultModel::NONE) || enableBitTimingCheck) {
        auto cfg = new CanSignal();
        cfg->setSignalType(CAN_SIG_PORT_CONFIG);
        cfg->setNominalBitrate(nominalBitrate);
        cfg->setFdDataBitrate(fdDataBitrate);
        cfg->setXlDataBitrate(xlDataBitrate);
        cfg->setFdDataSamplePoint(fdDataSamplePoint);
        cfg->setHasRxFaultSchedule(!rxErrorFrameIndices.empty() || (localFaultOnly && faultModel != FaultModel::NONE));
        cfg->setBitTimingCheckEnabled(enableBitTimingCheck);
        cfg->setTimeQuanta(timeQuanta);
        cfg->setPropSeg(propSeg);
        cfg->setPhaseSeg1(phaseSeg1);
        cfg->setPhaseSeg2(phaseSeg2);
        cfg->setSjw(sjw);
        cfg->setOscillatorTolerance(oscillatorTolerance);
        send(cfg, "phys$o");
    }
}

simtime_t CanPhy::getTxBitErrorOffset(const CanFrameBitstream& wire, bool xl)
{
    const bps dataRate = xl ? xlDataBitrate : fdDataBitrate;
    const double nominalSamplePoint = 1.0 - static_cast<double>(phaseSeg2) / timeQuanta;
    const double dataSamplePoint = xl ? nominalSamplePoint : fdDataSamplePoint;
    const auto normalOffset = SimTime(dataSamplePoint / dataRate.get());
    const int end = static_cast<int>(wire.bits.size());
    std::vector<simtime_t> bitStarts;
    bitStarts.reserve(end + 1);
    for (int i = 0; i <= end; ++i)
        bitStarts.push_back(CanBitTiming::computeBitOffsetTime(wire, i, nominalBitrate, dataRate,
            sampleAlignedBrs, nominalSamplePoint, fdDataSamplePoint));

    simtime_t sampleOffset = normalOffset;
    if (enableTransmitterDelayCompensation) {
        // The local loop is a pure delay. The dominant res or resXL edge
        // reaches the input at the first minimum time quantum at or after the delay.
        const auto quantum = SimTime(1.0 / (dataRate.get() * timeQuanta)); // data prescaler m = 1
        if (quantum <= SIMTIME_ZERO)
            throw cRuntimeError("Simulation time resolution is too coarse for CAN transmitter delay compensation");
        const auto delay = transceiverLoopDelay.raw();
        const auto tq = quantum.raw();
        const auto measuredQuanta = delay / tq + (delay % tq > 0);
        const int offsetQuanta = xl ? xlSspOffset : fdSspOffset;
        const auto configuredOffset = offsetQuanta < 0 ? normalOffset : quantum * offsetQuanta;
        sampleOffset = quantum * measuredQuanta + configuredOffset;
    }

    // This offset is relative to each data-bit start; sampling is analytical.
    static const simsignal_t sampleOffsetSignal = registerSignal("canTxSampleOffset");
    if (hasListeners(sampleOffsetSignal))
        emit(sampleOffsetSignal, sampleOffset);

    // The CRC delimiter sample still belongs to the FD data phase.
    const auto dataEnd = bitStarts.back() + (xl ? SIMTIME_ZERO : normalOffset);
    for (int i = wire.dataPhaseStart; i < end; ++i) {
        const auto sample = bitStarts[i] + sampleOffset;
        if (sample > dataEnd || (xl && sample == dataEnd))
            break;
        const auto inputTime = sample - transceiverLoopDelay;
        const auto after = std::upper_bound(bitStarts.begin(), bitStarts.end(), inputTime);
        const auto received = after == bitStarts.begin() || after == bitStarts.end() ? 1 :
            wire.bits[after - bitStarts.begin() - 1];
        if (received == wire.bits[i])
            continue;

        int detectionBit = i;
        if (enableTransmitterDelayCompensation) {
            // A mismatch at the SSP is detected at the next normal sample.
            while (detectionBit <= end && bitStarts[detectionBit] + normalOffset <= sample)
                ++detectionBit;
        }
        if (xl) {
            if (detectionBit < end)
                return bitStarts[detectionBit + 1]; // switch rates at the end of the detection bit
            return bitStarts.back() + SimTime(1.0 / nominalBitrate.get()); // detected at DAH
        }
        if (detectionBit <= end) {
            const auto nominalPhaseSeg2 = SimTime((1.0 - nominalSamplePoint) / nominalBitrate.get());
            return bitStarts[detectionBit] + normalOffset + nominalPhaseSeg2;
        }
        return CanBitTiming::computeBitOffsetTime(wire, end + 2, nominalBitrate, dataRate,
            sampleAlignedBrs, nominalSamplePoint, fdDataSamplePoint);
    }
    return SimTime(-1);
}

void CanPhy::sendOverloadSignal()
{
    auto ov = new CanSignal();
    ov->setSignalType(CAN_SIG_OVERLOAD_FRAME);
    ov->setNominalBitrate(nominalBitrate);
    ov->setActiveErrorFlag(true);
    send(ov, "phys$o");
}

int CanPhy::sampleBurstFirstError(int totalBits)
{
    int cursor = 0;
    int remaining = totalBits;
    while (remaining > 0) {
        double pExit = burstInBadState ? burstBadToGoodProb : burstGoodToBadProb;
        double ber = burstInBadState ? burstBadBitErrorRate : burstGoodBitErrorRate;

        int runLen;
        if (pExit <= 0.0)
            runLen = remaining;
        else if (pExit >= 1.0)
            runLen = 1;
        else {
            double u = std::max(1e-15, uniform(0.0, 1.0));
            runLen = 1 + static_cast<int>(std::floor(std::log(u) / std::log(1.0 - pExit)));
            runLen = std::min(runLen, remaining);
        }

        if (ber > 0.0) {
            int firstErrOffset;
            if (ber >= 1.0)
                firstErrOffset = 0;
            else {
                double u = std::max(1e-15, uniform(0.0, 1.0));
                firstErrOffset = static_cast<int>(std::floor(std::log(u) / std::log(1.0 - ber)));
            }
            if (firstErrOffset < runLen)
                return cursor + firstErrOffset;
        }

        cursor += runLen;
        remaining -= runLen;
        if (remaining > 0)
            burstInBadState = !burstInBadState;
    }
    return -1;
}

bool CanPhy::evaluateFault(int nNomBits, int nDataBits, int& outBitPos, bool isTx)
{
    outBitPos = -1;
    if (isTx) {
        if (errorFrameIndices.count(txAttemptCount) > 0)
            return true;
        if (frameErrorRate > 0.0 && uniform(0.0, 1.0) < frameErrorRate)
            return true;
    }

    if (faultModel == FaultModel::BER) {
        double pNom = (nominalBitErrorRate > 0.0 && nNomBits > 0)
            ? 1.0 - std::pow(1.0 - nominalBitErrorRate, nNomBits) : 0.0;
        double pData = (dataBitErrorRate > 0.0 && nDataBits > 0)
            ? 1.0 - std::pow(1.0 - dataBitErrorRate, nDataBits) : 0.0;
        bool nomHit = (pNom > 0.0 && uniform(0.0, 1.0) < pNom);
        bool dataHit = (pData > 0.0 && uniform(0.0, 1.0) < pData);
        // Nominal phase precedes data phase; if both trigger, the earlier nominal error wins
        if (nomHit) {
            int preDataNom = std::max(1, nNomBits - 13);
            outBitPos = intuniform(0, preDataNom - 1);
            return true;
        }
        if (dataHit) {
            int preDataNom = std::max(1, nNomBits - 13);
            outBitPos = preDataNom + intuniform(0, std::max(0, nDataBits - 1));
            return true;
        }
        return false;
    }

    if (faultModel == FaultModel::BURST) {
        int totalBits = std::max(0, nNomBits + nDataBits);
        int pos = sampleBurstFirstError(totalBits);
        if (pos >= 0) {
            outBitPos = pos;
            return true;
        }
        return false;
    }

    return false;
}

void CanPhy::handleMessage(cMessage *msg)
{
    if (msg == overloadBurstTimer) {
        if (pendingOverloadBurst > 0) {
            --pendingOverloadBurst;
            sendOverloadSignal();
            if (pendingOverloadBurst > 0)
                scheduleAfter(14 * SimTime(1.0 / nominalBitrate.get()), overloadBurstTimer);
        }
        return;
    }

    if (msg->arrivedOn("upperLayerIn")) {
        if (auto sig = dynamic_cast<CanSignal *>(msg)) {
            sig->setNominalBitrate(nominalBitrate);
            sig->setFdDataBitrate(fdDataBitrate);
            sig->setXlDataBitrate(xlDataBitrate);
            if (sig->getSignalType() == CAN_SIG_PORT_CONFIG) {
                errorSignalling = sig->getErrorSignalling();
                if (!rxErrorFrameIndices.empty() || (localFaultOnly && faultModel != FaultModel::NONE))
                    sig->setHasRxFaultSchedule(true);
                sig->setBitTimingCheckEnabled(enableBitTimingCheck);
                sig->setFdDataSamplePoint(fdDataSamplePoint);
                sig->setTimeQuanta(timeQuanta);
                sig->setPropSeg(propSeg);
                sig->setPhaseSeg1(phaseSeg1);
                sig->setPhaseSeg2(phaseSeg2);
                sig->setSjw(sjw);
                sig->setOscillatorTolerance(oscillatorTolerance);
            }
            else if (sig->getSignalType() == CAN_SIG_ARB_BID) {
                auto pkt = check_and_cast<Packet *>(sig->getEncapsulatedPacket());
                const auto& hdr = pkt->peekAtFront<CanFrameHeader>();
                std::vector<uint8_t> payloadBytes;
                b hdrLen = hdr->getChunkLength();
                if (!hdr->getRtr() && pkt->getDataLength() > hdrLen) {
                    auto raw = pkt->peekDataAt<BytesChunk>(hdrLen, pkt->getDataLength() - hdrLen);
                    payloadBytes = raw->getBytes();
                }
                auto timing = CanBitTiming::computeFrameDuration(
                    *hdr, payloadBytes, nominalBitrate, fdDataBitrate, xlDataBitrate, stuffingMode, sampleAlignedBrs);
                auto wire = CanBitTiming::buildFrameBitstream(*hdr, payloadBytes, true);
                sig->setFrameDuration(timing.duration);
                sig->setIfsDuration(SimTime(3.0 / nominalBitrate.get()));
                if (sampleAlignedBrs && hdr->getBrs()) {
                    sig->setSampleAlignedBrs(true);
                    sig->setNominalSamplePoint(1.0 - static_cast<double>(phaseSeg2) / timeQuanta);
                    sig->setFdDataSamplePoint(fdDataSamplePoint);
                }
                if (errorSignalling && (wire.fdRateSwitch || hdr->getXlf()) &&
                    (enableTransmitterDelayCompensation || transceiverLoopDelay > SIMTIME_ZERO)) {
                    if (stuffingMode != CanStuffingMode::EXACT || (wire.fdRateSwitch && !sampleAlignedBrs))
                        throw cRuntimeError("CAN transmitter data-phase monitoring requires exact frame timing and sample-aligned BRS");
                    sig->setTxBitErrorOffset(getTxBitErrorOffset(wire, hdr->getXlf()));
                }
                int dynStuff = timing.stuffBitsNominal + (hdr->getXlf() ? 0 : timing.stuffBitsData);
                emit(canDynamicStuffBitsSignal, static_cast<long>(dynStuff));
                emit(canFixedStuffBitsSignal, static_cast<long>(timing.fixedStuffBits));
                ++txAttemptCount;
                int bitPos = -1;
                int activeNomBits = std::max(0, timing.nominalBits - 3);
                if (evaluateFault(activeNomBits, timing.dataBits, bitPos, true)) {
                    if (injectedErrorType == CAN_ERR_PCRC && hdr->getXlf() && !localFaultOnly)
                        wire.bits[wire.dataPhaseStart + 3] ^= 1U; // SDT MSB, before the first fixed stuff bit
                    else if (injectFinalEofBit)
                        sig->setDominantFinalEofBit(true);
                    else if (injectPenultimateEofBit)
                        sig->setDominantPenultimateEofBit(true);
                    else
                        sig->setBitErrorInjected(true);
                    sig->setErrorType(injectedErrorType);
                    sig->setErrorBitPosition(bitPos);
                    sig->setLocalFaultOnly(localFaultOnly);
                    emit(canInjectedErrorTypeSignal, static_cast<long>(injectedErrorType));
                    emit(canInjectedErrorBitPosSignal, static_cast<long>(bitPos));
                }
                sig->setWireBitsArraySize(wire.bits.size());
                for (size_t i = 0; i < wire.bits.size(); ++i)
                    sig->setWireBits(i, wire.bits[i]);
            }
            send(sig, "phys$o");
        }
        else {
            delete msg;
        }
    }
    else {
        // From CanBus
        auto sig = check_and_cast<CanSignal *>(msg);
        if (sig->getSignalType() == CAN_SIG_FRAME_START) {
            ++rxStartCount;
            bool rxScheduleHit = (rxErrorFrameIndices.count(rxStartCount) > 0);
            bool rxModelHit = false;
            if (!rxScheduleHit && localFaultOnly && faultModel != FaultModel::NONE) {
                int dummyPos = -1;
                // Use nominal frame length estimate when triggered on RX
                rxModelHit = evaluateFault(44, 0, dummyPos, false);
            }
            if (rxScheduleHit || rxModelHit) {
                auto rxErr = new CanSignal();
                rxErr->setSignalType(CAN_SIG_RX_ERROR_IND);
                rxErr->setNominalBitrate(nominalBitrate);
                rxErr->setErrorType(rxScheduleHit ? CAN_ERR_BIT : injectedErrorType);
                send(rxErr, "upperLayerOut");
            }
            delete sig;
            return;
        }
        bool triggerOverload = (sig->getSignalType() == CAN_SIG_DATA_FRAME)
            && overloadFrameIndices.count(++rxCompleteCount) > 0;
        const auto remainingFrameDuration = sig->getRemainingFrameDuration();
        send(sig, "upperLayerOut");
        if (triggerOverload && overloadBurstCount > 0) {
            pendingOverloadBurst = overloadBurstCount;
            cancelEvent(overloadBurstTimer);
            scheduleAfter(remainingFrameDuration, overloadBurstTimer);
        }
    }
}

} // namespace physicallayer
} // namespace inet
