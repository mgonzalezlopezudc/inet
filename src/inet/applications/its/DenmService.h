//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_DENMSERVICE_H
#define __INET_DENMSERVICE_H

#include <map>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/Ptr.h"
#include "inet/common/SimpleModule.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class ItsPosition;
class Packet;

namespace its { class DenmPacket; }

class INET_API DenmService : public SimpleModule, public BtpSocket::ICallback
{
  public:
    struct Event
    {
        its::ReferencePosition position;
        GeoNetworkingCircularArea area;
        std::vector<its::RelativePosition> approachingPath;
        uint32_t validityDuration = its::Denm::defaultValidity;
        bool storeCarryForward = false;
        simtime_t repetitionInterval;
        simtime_t repetitionDuration;
    };

  protected:
    struct OriginatedAction
    {
        its::Denm denm;
        GeoNetworkingCircularArea area;
        bool storeCarryForward = false;
        simtime_t expiration;
        simtime_t repeatUntil;
        simtime_t nextRepeat;
        simtime_t repetitionInterval;
        Ptr<const its::DenmPacket> pdu;
    };

    struct ReceivedAction
    {
        its::Denm denm;
        simtime_t expiration;
    };

    static const simsignal_t denmSubmittedSignal;
    static const simsignal_t denmReceivedSignal;
    static const simsignal_t denmExpiredSignal;
    ItsPosition *position = nullptr;
    BtpSocket socket;
    cMessage *actionTimer = nullptr;
    uint32_t stationId = 0;
    uint16_t nextSequenceNumber = 0;
    uint8_t stationType = 5;
    uint8_t trafficClass = 0;
    std::map<its::DenmActionId, OriginatedAction> originated;
    std::map<its::DenmActionId, ReceivedAction> received;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    void submit(const OriginatedAction& action);
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;
    void processExpiredActions();
    void scheduleNextAction();
    void configureRepetition(OriginatedAction& action, simtime_t interval, simtime_t duration);
    void setEvent(OriginatedAction& action, const Event& event);
    OriginatedAction& findActiveOriginated(const its::DenmActionId& actionId);

  public:
    virtual ~DenmService();
    its::DenmActionId trigger(const Event& event);
    void update(const its::DenmActionId& actionId, const Event& event);
    void cancel(const its::DenmActionId& actionId, simtime_t repetitionInterval = SIMTIME_ZERO,
            simtime_t repetitionDuration = SIMTIME_ZERO);
};

} // namespace inet

#endif
