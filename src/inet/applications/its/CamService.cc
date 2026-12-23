//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/CamService.h"

#include <algorithm>

#include "inet/applications/its/CamPacket_m.h"
#include "inet/applications/its/CamTransmissionTag_m.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"

namespace inet {

Define_Module(CamService);

const simsignal_t CamService::camPositionSampledSignal = registerSignal("camPositionSampled");
const simsignal_t CamService::camGeneratedSignal = registerSignal("camGenerated");
const simsignal_t CamService::camTransmittedSignal = registerSignal("camTransmitted");
const simsignal_t CamService::camReceivedSignal = registerSignal("camReceived");

CamService::~CamService()
{
    socket.close();
    cancelAndDelete(checkTimer);
    if (radio)
        radio->unsubscribe(transmissionStartedSignal, this);
    if (congestionSource)
        congestionSource->unsubscribe(ieee80211::ItsG5Dcc::effectiveChannelBusyRatioSignal, this);
}

void CamService::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        const auto id = par("stationId").intValue();
        const auto tc = par("trafficClass").intValue();
        if (id < 0 || id > UINT32_MAX || tc < 0 || tc > 3)
            throw cRuntimeError("Invalid CAM station ID or traffic class");
        stationId = id;
        trafficClass = tc;
        roadsideUnit = par("roadsideUnit");
        checkInterval = par("checkInterval");
        dccMinimumInterval = configuredDccMinimumInterval = par("dccMinimumInterval");
        generationInterval = roadsideUnit ? SimTime(par("roadsideInterval")) : SimTime(1);
        if (checkInterval <= SIMTIME_ZERO || checkInterval > SimTime(0.1) ||
            dccMinimumInterval < SimTime(0.1) || dccMinimumInterval > SimTime(1) ||
            (roadsideUnit && generationInterval < SimTime(0.5)))
            throw cRuntimeError("Invalid CAM timing parameters");
        if (par("generationEnabled"))
            checkTimer = new cMessage("checkCamGeneration");
        WATCH_EXPR("generationInterval", generationInterval);
        WATCH_EXPR("nextGenerationCheck", checkTimer && checkTimer->isScheduled() ? checkTimer->getArrivalTime().str() : "unscheduled");
        WATCH_EXPR("lastGeneration", generated ? lastGeneration.str() : "unavailable");
        WATCH_EXPR("lastTransmittedPosition", lastTransmittedTreeId != -1 ? lastTransmittedPosition.str() : "unavailable");
    }
    else if (stage == INITSTAGE_LAST) {
        socket.setOutputGate(gate("lowerLayerOut"));
        socket.setCallback(this);
        socket.bind(its::Cam::port);
        if (checkTimer) {
            radio = getModuleFromPar<cModule>(par("radioModule"), this);
            radio->subscribe(transmissionStartedSignal, this);
            if (!roadsideUnit && !par("congestionSourceModule").stdstringValue().empty()) {
                const auto source = getModuleFromPar<ieee80211::ItsG5Dcc>(par("congestionSourceModule"), this);
                congestionSource = source;
                source->subscribe(ieee80211::ItsG5Dcc::effectiveChannelBusyRatioSignal, this);
                updateDccMinimumInterval(source->getEffectiveChannelBusyRatio());
            }
            scheduleAfter(uniform(0, checkInterval.dbl()) + (roadsideUnit ? generationInterval.dbl() : 0), checkTimer);
            nextMotionCheck = checkTimer->getArrivalTime();
        }
    }
}

void CamService::receiveSignal(cComponent *, simsignal_t, double value, cObject *)
{
    Enter_Method_Silent();
    updateDccMinimumInterval(value);
}

void CamService::updateDccMinimumInterval(double ratio)
{
    // The interpolation is a simulation policy for the interval allowed by TS 103 900, 6.1.2.
    constexpr double threshold = 0.62;
    const auto fraction = std::isfinite(ratio) ? std::clamp((ratio - threshold) / (1 - threshold), 0.0, 1.0) : 0.0;
    dccMinimumInterval = configuredDccMinimumInterval + (SimTime(1) - configuredDccMinimumInterval) * fraction;
}

void CamService::handleMessage(cMessage *message)
{
    if (message == checkTimer)
        checkGeneration();
    else
        socket.processMessage(message);
}

void CamService::checkGeneration()
{
    const auto sample = position->sample();
    emit(camPositionSampledSignal, static_cast<intval_t>(sample.timestamp));
    if (roadsideUnit) {
        generate(sample);
        scheduleAfter(generationInterval, checkTimer);
        return;
    }
    // ETSI TS 103 900 V2.3.1, 6.1.2. The generation interval runs from
    // submission, while the motion thresholds use the last transmitted CAM.
    const bool motionCheck = simTime() == nextMotionCheck;
    if (motionCheck)
        nextMotionCheck += checkInterval;
    const auto elapsed = simTime() - lastGeneration;
    if (elapsed >= dccMinimumInterval) {
        if (motionCheck && lastTransmittedTreeId >= 0 && moved(sample)) {
            EV_DETAIL << "CAM motion threshold reached after " << elapsed << " s\n";
            generationInterval = elapsed;
            consecutiveIntervalTriggers = 0;
            generate(sample);
        }
        else if (elapsed >= generationInterval) {
            EV_DETAIL << "CAM generation interval elapsed after " << elapsed << " s\n";
            if (++consecutiveIntervalTriggers == 3) {
                generationInterval = SimTime(1);
                consecutiveIntervalTriggers = 0;
            }
            generate(sample);
        }
    }
    auto nextCheck = nextMotionCheck;
    // An interval deadline can wake the service between periodic motion checks.
    if (generated)
        nextCheck = std::min(nextCheck, lastGeneration + std::max(generationInterval, dccMinimumInterval));
    scheduleAt(nextCheck, checkTimer);
}

bool CamService::moved(const ItsPositionSample& sample) const
{
    const auto headingDifference = std::abs(std::remainder(sample.heading - lastTransmittedHeading, 360.0));
    return headingDifference > 4 || sample.scenePosition.distance(lastTransmittedPosition) > 4 ||
        std::abs(sample.speed - lastTransmittedSpeed) > 0.5;
}

void CamService::generate(const ItsPositionSample& sample)
{
    const auto now = simTime();
    its::Cam cam;
    cam.stationId = stationId;
    cam.stationType = roadsideUnit ? 15 : 5;
    cam.generationDeltaTime = static_cast<uint16_t>(sample.timestamp);
    cam.position = its::ReferencePosition::fromGeographic(sample.geographicPosition);
    cam.heading = std::lround(sample.heading * 10) % 3600;
    cam.speed = std::lround(std::min(sample.speed, 163.82) * 100);
    if (!roadsideUnit) {
        cam.lowFrequency = !generated || now - lastLowFrequency >= SimTime(0.5);
        cam.veryLowFrequency = generated &&
            (lastVeryLowFrequency < SIMTIME_ZERO || (!cam.lowFrequency && now - lastVeryLowFrequency >= SimTime(10)));
        if (cam.lowFrequency)
            lastLowFrequency = now;
        if (cam.veryLowFrequency)
            lastVeryLowFrequency = now;
    }
    auto packet = new Packet("CAM", makeShared<its::CamPacket>(cam));
    auto motion = packet->addTag<CamTransmissionTag>();
    motion->setPosition(position->toScene(GeoCoord(deg(cam.position.latitude * 1e-7),
            deg(cam.position.longitude * 1e-7), m(cam.position.altitude * 0.01))));
    motion->setHeading(cam.heading / 10.0);
    motion->setSpeed(cam.speed / 100.0);
    socket.prepareDatagram(packet, its::Cam::port);
    auto geo = packet->addTag<GeoNetworkingReq>();
    geo->setLifetime(SimTime(1));
    geo->setTrafficClass(trafficClass);
    lastGeneration = now;
    generated = true;
    EV_INFO << "Generated CAM treeId=" << packet->getTreeId() << " stationId=" << cam.stationId
            << " generationDeltaTime=" << cam.generationDeltaTime << " ms, speed=" << motion->getSpeed() << " m/s\n";
    emit(camGeneratedSignal, packet);
    socket.send(packet);
}

void CamService::receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *)
{
    Enter_Method_Silent();
    const auto transmission = check_and_cast<const physicallayer::ITransmission *>(value);
    const auto packet = transmission->getPacket();
    const auto motion = packet->findTag<CamTransmissionTag>();
    if (motion && packet->getTreeId() != lastTransmittedTreeId) {
        lastTransmittedTreeId = packet->getTreeId();
        lastTransmittedPosition = motion->getPosition();
        lastTransmittedHeading = motion->getHeading();
        lastTransmittedSpeed = motion->getSpeed();
        EV_INFO << "Started CAM transmission treeId=" << lastTransmittedTreeId << " stationId=" << stationId << "\n";
        emit(camTransmittedSignal, packet);
    }
}

void CamService::socketDataArrived(BtpSocket *, Packet *packet, const BtpInd& btp)
{
    const auto geo = packet->findTag<GeoNetworkingInd>();
    if (!btp.getInteractive() && btp.getDestinationPort() == its::Cam::port && geo && !geo->getGeoBroadcast()) {
        bool decoded = false;
        try {
            const auto cam = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
            EV_INFO << "Received CAM treeId=" << packet->getTreeId() << " stationId=" << cam.stationId
                    << " generationDeltaTime=" << cam.generationDeltaTime << " ms\n";
            decoded = true;
        }
        catch (const cRuntimeError& error) {
            EV_WARN << "Dropping CAM treeId=" << packet->getTreeId() << ": " << error.what() << "\n";
        }
        if (decoded)
            emit(camReceivedSignal, packet);
    }
    delete packet;
}

} // namespace inet
