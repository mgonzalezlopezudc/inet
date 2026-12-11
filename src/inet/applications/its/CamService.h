//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CAMSERVICE_H
#define __INET_CAMSERVICE_H

#include "inet/common/SimpleModule.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class Packet;

class INET_API CamService : public SimpleModule, public cListener, public BtpSocket::ICallback
{
  protected:
    static const simsignal_t camGeneratedSignal;
    static const simsignal_t camTransmittedSignal;
    static const simsignal_t camReceivedSignal;

    ItsPosition *position = nullptr;
    BtpSocket socket;
    opp_component_ptr<cModule> radio;
    opp_component_ptr<cModule> congestionSource;
    cMessage *checkTimer = nullptr;
    uint32_t stationId = 0;
    uint8_t trafficClass = 0;
    bool roadsideUnit = false;
    simtime_t checkInterval;
    simtime_t nextMotionCheck;
    simtime_t configuredDccMinimumInterval;
    simtime_t dccMinimumInterval;
    simtime_t generationInterval;
    simtime_t lastGeneration;
    unsigned int consecutiveIntervalTriggers = 0;
    bool generated = false;
    simtime_t lastLowFrequency = -1;
    simtime_t lastVeryLowFrequency = -1;
    long lastTransmittedTreeId = -1;
    Coord lastTransmittedPosition;
    double lastTransmittedHeading = 0;
    double lastTransmittedSpeed = 0;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;

    void updateDccMinimumInterval(double ratio);
    void checkGeneration();
    void generate(const ItsPositionSample& sample);
    bool moved(const ItsPositionSample& sample) const;
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

  public:
    virtual ~CamService();
};

} // namespace inet

#endif
