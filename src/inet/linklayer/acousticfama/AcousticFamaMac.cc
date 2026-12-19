// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/linklayer/acousticfama/AcousticFamaMac.h"

#include <limits>

#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/acoustic/AcousticSlotTiming.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"

namespace inet {

using namespace physicallayer;

Define_Module(AcousticFamaMac);

namespace {

const auto reservationSucceededSignal = cComponent::registerSignal("reservationSucceeded");
const auto reservationFailedSignal = cComponent::registerSignal("reservationFailed");
const auto backoffSlotsSignal = cComponent::registerSignal("backoffSlots");
const auto corruptGrantIdentitySignal = cComponent::registerSignal("corruptGrantIdentity");
const B HEADER_LENGTH(22);
const B TRAILER_LENGTH(4);

int64_t ceilQuotient(simtime_t duration, simtime_t divisor)
{
    return duration.raw() / divisor.raw() + (duration.raw() % divisor.raw() != 0);
}

bool validUnicast(const MacAddress& address)
{
    return !address.isMulticast() && !address.isUnspecified();
}

} // namespace

AcousticFamaMac::~AcousticFamaMac()
{
    unsubscribeAll();
    cancelAndDelete(serviceTimer);
}

void AcousticFamaMac::initialize(int stage)
{
    MacProtocolBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        address = parseMacAddressParameter(par("address").stringValue());
        const auto configuredMtu = par("mtu").intValue();
        const auto historyCapacity = par("historyCapacity").intValue();
        const auto bitrate = par("bitrate").doubleValue();
        const auto retries = par("maxRetries").intValue();
        const auto window = par("backoffWindow").intValue();
        const auto rng = par("backoffRng").intValue();
        epoch = AcousticSlotTiming::readTime(par("epoch"));
        slotDuration = AcousticSlotTiming::readTime(par("slotDuration"));
        maxPropagation = AcousticSlotTiming::readTime(par("maxPropagation"));
        guard = AcousticSlotTiming::readTime(par("guard"));
        controlDuration = AcousticSlotTiming::readTime(par("controlDuration"));
        maxDataDuration = AcousticSlotTiming::readTime(par("maxDataDuration"));
        maxExchangeAge = AcousticSlotTiming::readTime(par("maxExchangeAge"));
        protectedIdentity = par("protectedIdentity");
        negativeAcknowledgments = par("negativeAcknowledgments");
        allowBroadcast = par("allowBroadcast");
        waitForGrantExpiry = par("waitForGrantExpiry");
        if (negativeAcknowledgments && !protectedIdentity)
            throw cRuntimeError("Acoustic FAMA negative acknowledgments require protected identity");
        if (!validUnicast(address) || configuredMtu < 68 || configuredMtu > UINT16_MAX ||
            historyCapacity <= 0 || !std::isfinite(bitrate) || bitrate <= 0 ||
            retries < 0 || retries > INT_MAX || window <= 0 || window > INT_MAX || rng < 0 || rng > INT_MAX ||
            epoch < SIMTIME_ZERO || slotDuration <= SIMTIME_ZERO || maxPropagation < SIMTIME_ZERO ||
            guard < SIMTIME_ZERO || controlDuration <= SIMTIME_ZERO || maxDataDuration < controlDuration ||
            maxExchangeAge <= SIMTIME_ZERO || controlDuration > slotDuration ||
            maxPropagation > slotDuration - controlDuration ||
            guard > slotDuration - controlDuration - maxPropagation)
            throw cRuntimeError("Invalid acoustic FAMA link or slot parameters");
        mtu = configuredMtu;
        maxHistory = historyCapacity;
        maxRetries = retries;
        backoffWindow = window;
        backoffRng = rng;
        getRNG(backoffRng);
        dataWindowSlots = ceilQuotient(maxDataDuration + maxPropagation, slotDuration);
        slotTime(terminalSlot(0));
        auto radioModule = gate(lowerLayerOutGateId)->getPathEndGate()->getOwnerModule();
        radio = check_and_cast<IRadio *>(radioModule);
        radioModule->subscribe(IRadio::receptionStateChangedSignal, this);
        radioModule->subscribe(IRadio::transmissionStateChangedSignal, this);
        radioModule->subscribe(transmissionStartedSignal, this);
        txQueue = getQueue(gate(upperLayerInGateId));
        serviceTimer = new cMessage("acoustic FAMA service");
        // Radio events and their upward packet deliveries use priority zero.
        serviceTimer->setSchedulingPriority(1);
    }
    else if (stage == INITSTAGE_LINK_LAYER) {
        const auto transmitter = check_and_cast<const GenericTransmitter *>(radio->getTransmitter());
        const auto fixedBitrate = transmitter->getBitrate();
        if (fixedBitrate != bps(par("bitrate").doubleValue()))
            throw cRuntimeError("Acoustic FAMA radio and MAC bitrates differ");
        const auto phyTime = transmitter->getPreambleDuration() + (transmitter->getHeaderLength() / fixedBitrate).get<s>();
        const auto overhead = HEADER_LENGTH + TRAILER_LENGTH;
        const auto dataOverhead = overhead + (protectedIdentity ? TRAILER_LENGTH : B(0));
        if (phyTime + (b(overhead) / fixedBitrate).get<s>() != controlDuration ||
            phyTime + (b(dataOverhead + B(mtu)) / fixedBitrate).get<s>() > maxDataDuration)
            throw cRuntimeError("Acoustic FAMA airtime disagrees with the radio framing");
        stopping = !isUp();
        if (!stopping) {
            radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
            acquirePacket();
        }
    }
}

void AcousticFamaMac::configureNetworkInterface()
{
    networkInterface->setDatarate(par("bitrate").doubleValue());
    networkInterface->setMacAddress(address);
    networkInterface->setInterfaceToken(address.formInterfaceIdentifier());
    networkInterface->setMtu(mtu);
    // INET uses this flag to apply IPv4 next-hop address resolution.
    // The MAC still refuses broadcast frames and needs an out-of-band resolver.
    networkInterface->setBroadcast(true);
    networkInterface->setMulticast(false);
}

simtime_t AcousticFamaMac::slotTime(int64_t index) const
{
    return AcousticSlotTiming::timeOf(epoch.raw(), slotDuration.raw(), index);
}

int64_t AcousticFamaMac::ceilSlot(simtime_t time) const
{
    return ceilQuotient(std::max(time, epoch) - epoch, slotDuration);
}

std::optional<int64_t> AcousticFamaMac::arrivalSlot(simtime_t start) const
{
    if (start < epoch)
        return std::nullopt;
    const auto offset = (start - epoch).raw();
    if (offset % slotDuration.raw() > maxPropagation.raw())
        return std::nullopt;
    return offset / slotDuration.raw();
}

simtime_t AcousticFamaMac::senderDeadline() const
{
    return slotTime(senderPhase == SenderPhase::WAIT_CTS || senderPhase == SenderPhase::RTS_PENDING
                    ? attemptSlot + 2 : terminalSlot(attemptSlot));
}

bool AcousticFamaMac::radioListeningIdle() const
{
    return !transmitting && !carrierEpisode && radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER &&
           radio->getReceptionState() == IRadio::RECEPTION_STATE_IDLE;
}

void AcousticFamaMac::handleUpperPacket(Packet *packet)
{
    const auto mac = packet->findTag<MacAddressReq>();
    const auto protocol = packet->findTag<PacketProtocolTag>();
    const auto etherType = protocol ? ProtocolGroup::getEthertypeProtocolGroup()->findProtocolNumber(protocol->getProtocol()) : -1;
    const auto length = packet->getDataLength();
    const bool oversized = length > B(mtu);
    const bool destAllowed = validUnicast(mac->getDestAddress()) || (allowBroadcast && mac->getDestAddress().isBroadcast());
    if (currentTxFrame || !mac || !destAllowed || mac->getDestAddress() == address ||
        (!mac->getSrcAddress().isUnspecified() && mac->getSrcAddress() != address) ||
        etherType <= 0 || etherType > UINT16_MAX || oversized || length.get<b>() % 8 != 0 ||
        packet->hasBitError()) {
        PacketDropDetails details;
        details.setReason(oversized ? PACKET_TOO_BIG : OTHER_PACKET_DROP);
        emit(packetDroppedSignal, packet, &details);
        delete packet;
        return;
    }
    currentTxFrame = packet;
    if (nextSequence > UINT32_MAX)
        throw cRuntimeError("Acoustic FAMA exchange sequence exhausted");
    pendingSequence = nextSequence++;
    pendingEtherType = etherType;
    attemptsMade = 0;
    accessNotBefore = simTime();
    pendingDestination = mac->getDestAddress();
    pendingExpiry = simTime() + maxExchangeAge;
    rescheduleService();
}

bool AcousticFamaMac::sendFrame(AcousticFamaFrameType type, const MacAddress& destination, uint32_t sequence)
{
    if (!radioListeningIdle())
        return false;
    radio->setRadioMode(IRadio::RADIO_MODE_TRANSMITTER);
    if (radio->getRadioMode() != IRadio::RADIO_MODE_TRANSMITTER ||
        radio->getTransmissionState() != IRadio::TRANSMISSION_STATE_IDLE)
        throw cRuntimeError("Acoustic FAMA requires instantaneous radio switching");
    auto packet = std::unique_ptr<Packet>(type == ACOUSTIC_FAMA_DATA ? currentTxFrame->dup() : new Packet("FAMA control"));
    auto header = makeShared<AcousticFamaHeader>();
    header->setFrameType(type);
    header->setSourceAddress(address);
    header->setDestinationAddress(destination);
    header->setExchangeSequence(sequence);
    if (type == ACOUSTIC_FAMA_DATA) {
        if (protectedIdentity)
            header->setVersion(2);
        header->setPayloadLength(packet->getDataLength().get<B>());
        header->setEtherType(pendingEtherType);
    }
    packet->insertAtFront(header);
    appendAcousticFamaFcs(*packet);
    packet->removeTagIfPresent<SignalBitrateReq>();
    packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&acousticFamaProtocol);
    auto indication = packet->addTagIfAbsent<MacAddressInd>();
    indication->setSrcAddress(address);
    indication->setDestAddress(destination);
    sendDown(packet.release());
    return true;
}

void AcousticFamaMac::finishPending(bool success, bool expired)
{
    ASSERT(currentTxFrame);
    senderPhase = SenderPhase::IDLE;
    if (success) {
        emit(reservationSucceededSignal, currentTxFrame);
        deleteCurrentTxFrame();
    }
    else {
        emit(reservationFailedSignal, currentTxFrame);
        if (!expired)
            emit(linkBrokenSignal, currentTxFrame);
        PacketDropDetails details;
        details.setReason(expired ? LIFETIME_EXPIRED : RETRY_LIMIT_REACHED);
        dropCurrentTxFrame(details);
    }
    acquirePacket();
}

void AcousticFamaMac::retryOrFail(simtime_t reservationEnd)
{
    if (attemptsMade > static_cast<uint64_t>(maxRetries)) {
        finishPending(false);
        return;
    }
    const auto slots = backoffWindow == 1 ? 1 : 1 + intrand(backoffWindow, backoffRng);
    emit(backoffSlotsSignal, static_cast<intval_t>(slots));
    const auto slotsLeft = (pendingExpiry - reservationEnd).raw() / slotDuration.raw();
    if (slotsLeft < slots || slotsLeft - slots < 3 + dataWindowSlots) {
        finishPending(false, true);
        return;
    }
    accessNotBefore = slotTime(ceilSlot(reservationEnd) + slots);
    senderPhase = SenderPhase::IDLE;
}

void AcousticFamaMac::acquirePacket()
{
    if (acquiring || stopping)
        return;
    acquiring = true;
    while (!currentTxFrame && canDequeuePacket())
        handleUpperPacket(dequeuePacket());
    acquiring = false;
}

void AcousticFamaMac::rescheduleService()
{
    if (stopping)
        return;
    const auto now = simTime();
    auto when = std::optional<simtime_t>();
    auto consider = [&](simtime_t candidate) {
        ASSERT(candidate >= now);
        if (!when || candidate < *when)
            when = candidate;
    };
    if (closeEpisode)
        consider(now);
    if (grant) {
        if (grant->ctsScheduled)
            consider(slotTime(grant->rtsSlot + 1));
        if (grant->dataOpen)
            consider(slotTime(terminalSlot(grant->rtsSlot) - 1));
        if (grant->responseSlot)
            consider(slotTime(*grant->responseSlot));
        consider(slotTime(terminalSlot(grant->rtsSlot)));
    }
    if (currentTxFrame) {
        consider(pendingExpiry);
        if (senderPhase == SenderPhase::DATA_SCHEDULED)
            consider(slotTime(attemptSlot + 2));
        if (senderPhase != SenderPhase::IDLE)
            consider(senderDeadline());
        else if (!grant && radioListeningIdle())
            consider(slotTime(ceilSlot(std::max({now, deferredUntil, accessNotBefore}))));
    }
    if (serviceTimer->isScheduled()) {
        if (when && serviceTimer->getArrivalTime() == *when)
            return;
        cancelEvent(serviceTimer);
    }
    if (when)
        scheduleAt(*when, serviceTimer);
}

void AcousticFamaMac::serviceGrant()
{
    if (!grant)
        return;
    const auto now = simTime();
    const auto terminal = terminalSlot(grant->rtsSlot);
    if (now == slotTime(terminal)) {
        grant.reset();
        return;
    }
    if (grant->ctsScheduled && now == slotTime(grant->rtsSlot + 1)) {
        grant->ctsScheduled = false;
        if (!sendFrame(ACOUSTIC_FAMA_CTS, grant->peer, grant->sequence))
            grant.reset();
        return;
    }
    if (grant->responseSlot && now == slotTime(*grant->responseSlot)) {
        grant->responseSlot.reset();
        sendFrame(grant->responseType, grant->peer, grant->sequence);
    }
    if (grant->dataOpen && now == slotTime(terminal - 1))
        grant->dataOpen = false;
}

void AcousticFamaMac::serviceSender()
{
    if (!currentTxFrame)
        return;
    const auto now = simTime();
    if (now == pendingExpiry) {
        finishPending(false, true);
        return;
    }
    if (senderPhase != SenderPhase::IDLE && now == senderDeadline()) {
        // A missing CTS may be a lost reply to a request the receiver accepted.
        const auto retryBase = waitForGrantExpiry && senderPhase == SenderPhase::WAIT_CTS
                ? slotTime(terminalSlot(attemptSlot)) : now;
        retryOrFail(retryBase);
        return;
    }
    if (senderPhase == SenderPhase::DATA_SCHEDULED && now == slotTime(attemptSlot + 2)) {
        senderPhase = SenderPhase::DATA_PENDING;
        if (!sendFrame(ACOUSTIC_FAMA_DATA, pendingDestination, pendingSequence))
            senderPhase = SenderPhase::DATA_MISSED;
    }
    else if (senderPhase == SenderPhase::IDLE && !grant && radioListeningIdle() && deferredUntil <= now &&
             accessNotBefore <= now && now == slotTime(ceilSlot(now))) {
        attemptSlot = ceilSlot(now);
        if (pendingDestination.isBroadcast()) {
            const auto slotsNeeded = dataWindowSlots;
            if (slotsNeeded > (pendingExpiry - now).raw() / slotDuration.raw()) {
                finishPending(false, true);
                return;
            }
            senderPhase = SenderPhase::BROADCAST_PENDING;
            attemptsMade++;
            sendFrame(ACOUSTIC_FAMA_DATA, pendingDestination, pendingSequence);
            return;
        }
        const auto slotsNeeded = 3 + dataWindowSlots;
        if (slotsNeeded > (pendingExpiry - now).raw() / slotDuration.raw()) {
            finishPending(false, true);
            return;
        }
        senderPhase = SenderPhase::RTS_PENDING;
        attemptsMade++;
        sendFrame(ACOUSTIC_FAMA_RTS, pendingDestination, pendingSequence);
    }
}

void AcousticFamaMac::handleSelfMessage(cMessage *message)
{
    ASSERT(message == serviceTimer);
    if (closeEpisode) {
        if (!decodedEpisode) {
            const auto deadline = slotTime(ceilSlot(simTime()) + 2 + dataWindowSlots);
            deferredUntil = std::max(deferredUntil, deadline);
        }
        carrierEpisode = closeEpisode = decodedEpisode = false;
    }
    serviceGrant();
    serviceSender();
    rescheduleService();
}

void AcousticFamaMac::deferForForeignFrame(const AcousticFamaHeader& header, std::optional<int64_t> slot)
{
    simtime_t end;
    switch (header.getFrameType()) {
        case ACOUSTIC_FAMA_RTS:
            if (slot)
                end = slotTime(*slot + 3);
            break;
        case ACOUSTIC_FAMA_CTS:
            if (slot && *slot >= 1)
                end = slotTime(terminalSlot(*slot - 1));
            break;
        case ACOUSTIC_FAMA_DATA:
            end = slot && *slot >= 2 ? slotTime(terminalSlot(*slot - 2)) : simTime() + slotDuration + maxPropagation;
            break;
        default:
            break;
    }
    deferredUntil = std::max(deferredUntil, end);
}

bool AcousticFamaMac::admitData(Packet& packet, const AcousticFamaHeader& header)
{
    packet.popAtFront<AcousticFamaHeader>(HEADER_LENGTH);
    if (header.getVersion() == 2)
        packet.popAtFront<AcousticFamaTrailer>(TRAILER_LENGTH);
    packet.popAtBack<AcousticFamaTrailer>(TRAILER_LENGTH);
    const auto payload = packet.peekDataAsBytes();
    const auto identity = std::make_pair(header.getSourceAddress(), header.getExchangeSequence());
    for (auto it = history.begin(); it != history.end();) {
        if (it->second.expiry <= simTime())
            it = history.erase(it);
        else
            ++it;
    }
    const auto previous = history.find(identity);
    if (previous != history.end()) {
        const bool duplicate = previous->second.etherType == header.getEtherType() &&
                               previous->second.payload->getBytes() == payload->getBytes();
        if (duplicate) {
            grant->dataOpen = false;
            grant->responseSlot = ceilSlot(simTime());
        }
        return false;
    }
    if (history.size() >= maxHistory)
        return false;
    history.emplace(identity, ReceivedData{payload, header.getEtherType(), simTime() + maxExchangeAge + maxPropagation + maxDataDuration});
    grant->dataOpen = false;
    grant->responseSlot = ceilSlot(simTime());
    auto addresses = packet.addTagIfAbsent<MacAddressInd>();
    addresses->setSrcAddress(header.getSourceAddress());
    addresses->setDestAddress(header.getDestinationAddress());
    packet.addTagIfAbsent<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());
    auto protocol = ProtocolGroup::getEthertypeProtocolGroup()->getProtocol(header.getEtherType());
    packet.addTagIfAbsent<DispatchProtocolReq>()->setProtocol(protocol);
    packet.addTagIfAbsent<PacketProtocolTag>()->setProtocol(protocol);
    return true;
}

void AcousticFamaMac::handleLowerPacket(Packet *incoming)
{
    std::unique_ptr<Packet> packet(incoming);
    const auto protocol = packet->findTag<PacketProtocolTag>();
    if (!protocol || protocol->getProtocol() != &acousticFamaProtocol)
        return;
    const auto header = readAcousticFamaFrame(*packet);
    const auto time = packet->findTag<SignalTimeInd>();
    if (protectedIdentity && packet->hasBitError() && time && time->getEndTime() == simTime() &&
        time->getStartTime() >= SIMTIME_ZERO && time->getStartTime() < time->getEndTime() &&
        packet->getDataLength() <= B(mtu) + HEADER_LENGTH + TRAILER_LENGTH + TRAILER_LENGTH &&
        time->getEndTime() - time->getStartTime() <= maxDataDuration && grant && grant->dataOpen) {
        const auto identity = packet->findTag<AcousticFamaIdentityInd>();
        const auto slot = arrivalSlot(time->getStartTime());
        if (identity && identity->getDestinationAddress() == address &&
            identity->getSourceAddress() == grant->peer && identity->getExchangeSequence() == grant->sequence &&
            slot && *slot == grant->rtsSlot + 2 && simTime() <= slotTime(terminalSlot(grant->rtsSlot) - 1)) {
            emit(corruptGrantIdentitySignal, packet.get());
            if (negativeAcknowledgments) {
                grant->dataOpen = false;
                grant->responseSlot = ceilSlot(simTime());
                grant->responseType = ACOUSTIC_FAMA_NACK;
                rescheduleService();
            }
        }
    }
    if (!header || !time || time->getStartTime() < SIMTIME_ZERO || time->getEndTime() != simTime() ||
        time->getStartTime() >= time->getEndTime() || header->getSourceAddress() == address)
        return;
    if (header->getFrameType() == ACOUSTIC_FAMA_NACK && !negativeAcknowledgments)
        return;
    const auto duration = time->getEndTime() - time->getStartTime();
    if (header->getFrameType() == ACOUSTIC_FAMA_DATA
        ? duration > maxDataDuration || header->getPayloadLength() > mtu ||
            (header->getVersion() == 2) != protectedIdentity
        : duration != controlDuration)
        return;
    if (carrierEpisode)
        decodedEpisode = true;
    const auto slot = arrivalSlot(time->getStartTime());
    if (header->getDestinationAddress().isBroadcast()) {
        if (allowBroadcast && header->getFrameType() == ACOUSTIC_FAMA_DATA) {
            packet->popAtFront<AcousticFamaHeader>(HEADER_LENGTH);
            if (header->getVersion() == 2)
                packet->popAtFront<AcousticFamaTrailer>(TRAILER_LENGTH);
            packet->popAtBack<AcousticFamaTrailer>(TRAILER_LENGTH);
            auto addresses = packet->addTagIfAbsent<MacAddressInd>();
            addresses->setSrcAddress(header->getSourceAddress());
            addresses->setDestAddress(header->getDestinationAddress());
            packet->addTagIfAbsent<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());
            auto proto = ProtocolGroup::getEthertypeProtocolGroup()->getProtocol(header->getEtherType());
            packet->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(proto);
            packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(proto);
            sendUp(packet.release());
        }
        deferForForeignFrame(*header, slot);
    }
    else if (header->getDestinationAddress() != address)
        deferForForeignFrame(*header, slot);
    else if (slot) {
        const auto type = header->getFrameType();
        const auto peer = header->getSourceAddress();
        const auto sequence = header->getExchangeSequence();
        if (type == ACOUSTIC_FAMA_RTS && senderPhase == SenderPhase::IDLE && !grant &&
            deferredUntil <= simTime() && !transmitting)
            grant = Grant{peer, sequence, *slot, true, false, std::nullopt};
        else if (type == ACOUSTIC_FAMA_DATA && grant && grant->dataOpen && grant->peer == peer &&
                 grant->sequence == sequence && *slot == grant->rtsSlot + 2 &&
                 simTime() <= slotTime(terminalSlot(grant->rtsSlot) - 1)) {
            if (admitData(*packet, *header))
                sendUp(packet.release());
        }
        else if (currentTxFrame && pendingDestination == peer && pendingSequence == sequence) {
            if (type == ACOUSTIC_FAMA_CTS && senderPhase == SenderPhase::WAIT_CTS && *slot == attemptSlot + 1 &&
                simTime() <= slotTime(attemptSlot + 2))
                senderPhase = SenderPhase::DATA_SCHEDULED;
            else if (senderPhase == SenderPhase::WAIT_ACK && *slot >= firstAckSlot &&
                     *slot < terminalSlot(attemptSlot) && simTime() <= senderDeadline()) {
                if (type == ACOUSTIC_FAMA_ACK)
                    finishPending(true);
                else if (type == ACOUSTIC_FAMA_NACK) {
                    const auto reservationEnd = senderDeadline();
                    deferredUntil = std::max(deferredUntil, reservationEnd);
                    retryOrFail(reservationEnd);
                }
            }
        }
    }
    rescheduleService();
}

void AcousticFamaMac::receiveSignal(cComponent *, simsignal_t id, cObject *object, cObject *)
{
    Enter_Method("Acoustic FAMA transmission started");
    if (stopping || id != transmissionStartedSignal)
        return;
    transmitting = true;
    auto transmission = check_and_cast<const ITransmission *>(object);
    if (senderPhase == SenderPhase::RTS_PENDING)
        senderPhase = SenderPhase::WAIT_CTS;
    else if (senderPhase == SenderPhase::DATA_PENDING) {
        firstAckSlot = attemptSlot + 2 + ceilQuotient(transmission->getDuration(), slotDuration);
        senderPhase = SenderPhase::WAIT_ACK;
    }
    else if (grant && transmission->getStartTime() == slotTime(grant->rtsSlot + 1))
        grant->dataOpen = true;
    rescheduleService();
}

void AcousticFamaMac::receiveSignal(cComponent *, simsignal_t id, intval_t value, cObject *)
{
    Enter_Method("Acoustic FAMA radio state change");
    if (stopping)
        return;
    if (id == IRadio::receptionStateChangedSignal) {
        if (value == IRadio::RECEPTION_STATE_BUSY || value == IRadio::RECEPTION_STATE_RECEIVING) {
            carrierEpisode = true;
            closeEpisode = false;
        }
        else if (carrierEpisode && value == IRadio::RECEPTION_STATE_IDLE)
            closeEpisode = true;
    }
    else if (id == IRadio::transmissionStateChangedSignal && transmitting && value == IRadio::TRANSMISSION_STATE_IDLE) {
        transmitting = false;
        radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
        if (senderPhase == SenderPhase::BROADCAST_PENDING)
            finishPending(true);
    }
    rescheduleService();
}

queueing::IPassivePacketSource *AcousticFamaMac::getProvider(const cGate *gate)
{
    return gate->getId() == upperLayerInGateId ? txQueue.get() : nullptr;
}

void AcousticFamaMac::handleCanPullPacketChanged(const cGate *)
{
    Enter_Method("Acoustic FAMA queue ready");
    acquirePacket();
}

void AcousticFamaMac::handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful)
{
    throw cRuntimeError("Acoustic FAMA does not use streamed packet pulls");
}

void AcousticFamaMac::clearAccessState()
{
    stopping = true;
    cancelEvent(serviceTimer);
    senderPhase = SenderPhase::IDLE;
    carrierEpisode = closeEpisode = decodedEpisode = transmitting = false;
    deferredUntil = SIMTIME_ZERO;
    accessNotBefore = SIMTIME_ZERO;
    grant.reset();
    history.clear();
}

void AcousticFamaMac::handleStartOperation(LifecycleOperation *operation)
{
    MacProtocolBase::handleStartOperation(operation);
    stopping = false;
    radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
    acquirePacket();
}

void AcousticFamaMac::handleStopOperation(LifecycleOperation *operation)
{
    clearAccessState();
    MacProtocolBase::handleStopOperation(operation);
}

void AcousticFamaMac::handleCrashOperation(LifecycleOperation *operation)
{
    clearAccessState();
    MacProtocolBase::handleCrashOperation(operation);
}

} // namespace inet
