// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICFAMAMAC_H
#define __INET_ACOUSTICFAMAMAC_H

#include <map>
#include <optional>

#include "inet/linklayer/acousticfama/AcousticFamaFrameCodec.h"
#include "inet/linklayer/base/MacProtocolBase.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Reserves the acoustic channel before sending data using the private FAMA frame format. Control
 * exchanges and propagation time affect when waiting stations can contend again.
 */
class INET_API AcousticFamaMac : public MacProtocolBase, public queueing::IActivePacketSink
{
  protected:
    enum class SenderPhase { IDLE, RTS_PENDING, WAIT_CTS, DATA_SCHEDULED, DATA_PENDING, WAIT_ACK, DATA_MISSED, BROADCAST_PENDING };

    struct Grant {
        MacAddress peer;
        uint32_t sequence;
        int64_t rtsSlot;
        bool ctsScheduled = true;
        bool dataOpen = false;
        std::optional<int64_t> responseSlot;
        AcousticFamaFrameType responseType = ACOUSTIC_FAMA_ACK;
    };

    struct ReceivedData {
        Ptr<const BytesChunk> payload;
        uint16_t etherType;
        simtime_t expiry;
    };

    physicallayer::IRadio *radio = nullptr;
    cMessage *serviceTimer = nullptr;
    MacAddress address;
    int mtu = 0;
    size_t maxHistory = 0;
    int maxRetries = 0;
    uint32_t backoffWindow = 0;
    int backoffRng = 0;
    simtime_t epoch;
    simtime_t slotDuration;
    simtime_t maxPropagation;
    simtime_t guard;
    simtime_t controlDuration;
    simtime_t maxDataDuration;
    simtime_t maxExchangeAge;
    int64_t dataWindowSlots = 0;

    bool stopping = true;
    bool acquiring = false;
    bool transmitting = false;
    bool protectedIdentity = false;
    bool negativeAcknowledgments = false;
    bool allowBroadcast = false;
    bool waitForGrantExpiry = false;
    bool carrierEpisode = false;
    bool decodedEpisode = false;
    bool closeEpisode = false;
    simtime_t deferredUntil;
    simtime_t accessNotBefore;
    SenderPhase senderPhase = SenderPhase::IDLE;
    int64_t attemptSlot = 0;
    int64_t firstAckSlot = 0;
    uint64_t nextSequence = 0;
    uint32_t pendingSequence = 0;
    uint16_t pendingEtherType = 0;
    uint64_t attemptsMade = 0;
    MacAddress pendingDestination;
    simtime_t pendingExpiry;
    std::optional<Grant> grant;
    std::map<std::pair<MacAddress, uint32_t>, ReceivedData> history;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void configureNetworkInterface() override;
    virtual void handleUpperPacket(Packet *packet) override;
    virtual void handleLowerPacket(Packet *packet) override;
    virtual void handleSelfMessage(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void receiveSignal(cComponent *source, simsignal_t id, intval_t value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t id, cObject *object, cObject *details) override;

    simtime_t slotTime(int64_t index) const;
    int64_t ceilSlot(simtime_t time) const;
    std::optional<int64_t> arrivalSlot(simtime_t start) const;
    int64_t terminalSlot(int64_t rtsSlot) const { return rtsSlot + 3 + dataWindowSlots; }
    simtime_t senderDeadline() const;
    bool radioListeningIdle() const;
    bool sendFrame(AcousticFamaFrameType type, const MacAddress& destination, uint32_t sequence);
    void finishPending(bool success, bool expired = false);
    void retryOrFail(simtime_t reservationEnd);
    void acquirePacket();
    void rescheduleService();
    void serviceGrant();
    void serviceSender();
    void deferForForeignFrame(const AcousticFamaHeader& header, std::optional<int64_t> slot);
    bool admitData(Packet& packet, const AcousticFamaHeader& header);
    void clearAccessState();

  public:
    virtual ~AcousticFamaMac();
    virtual queueing::IPassivePacketSource *getProvider(const cGate *gate) override;
    virtual void handleCanPullPacketChanged(const cGate *gate) override;
    virtual void handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful) override;
};

} // namespace inet

#endif
