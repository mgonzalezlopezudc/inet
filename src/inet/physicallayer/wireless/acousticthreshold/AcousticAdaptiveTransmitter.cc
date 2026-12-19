// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/Simsignals.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericPhyHeader_m.h"
#include "inet/physicallayer/wireless/generic/GenericReceiver.h"
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"

namespace inet::physicallayer {

namespace {
class AcousticModeTransmission : public GenericTransmission
{
  public:
    const bps rate;
    const W power;
    const int dataBlocks;
    template<typename... Args>
    AcousticModeTransmission(bps rate, W power, int dataBlocks, Args&&... args) :
        GenericTransmission(std::forward<Args>(args)...), rate(rate), power(power), dataBlocks(dataBlocks) {}
};
} // namespace

/**
 * @ingroup maritime_acoustic
 *
 * Applies a constant energy-per-bit requirement at fixed receiver bandwidth.
 */
class AcousticRateReceiver : public GenericReceiver
{
  protected:
    bps referenceBitrate = bps(NaN);

    virtual void initialize(int stage) override
    {
        GenericReceiver::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            referenceBitrate = bps(par("referenceBitrate"));
            if (!(referenceBitrate > bps(0)) || !std::isfinite(referenceBitrate.get()) || !(snirThreshold > 0) || !std::isfinite(snirThreshold))
                throw cRuntimeError("Acoustic reference bitrate and linear SNIR threshold must be finite and positive");
        }
    }

  public:
    double requiredSnir(bps rate) const { return snirThreshold * rate.get() / referenceBitrate.get(); }

    virtual bool computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const override
    {
        return dynamic_cast<const AcousticModeTransmission *>(reception->getTransmission()) &&
               GenericReceiver::computeIsReceptionPossible(listening, reception, part);
    }

    virtual bool computeIsReceptionSuccessful(const IListening *, const IReception *reception, IRadioSignal::SignalPart part,
                                              const IInterference *, const ISnir *snir) const override
    {
        auto transmission = check_and_cast<const AcousticModeTransmission *>(reception->getTransmission());
        const double threshold = requiredSnir(transmission->rate);
        // A later data burst must not cause an early preamble or header rejection.
        if (transmission->dataBlocks == 0 || (part != IRadioSignal::SIGNAL_PART_WHOLE && part != IRadioSignal::SIGNAL_PART_DATA))
            return snir->getMin(reception->getStartTime(part), reception->getEndTime(part)) > threshold;
        auto start = reception->getDataStartTime();
        if (part == IRadioSignal::SIGNAL_PART_WHOLE && start > reception->getStartTime() &&
            !(snir->getMin(reception->getStartTime(), start) > threshold))
            return false;
        // Ideal erasure detection. Any k of the k+1 equal-duration blocks
        // recover the payload, including the case where parity alone is lost.
        const int count = transmission->dataBlocks + 1;
        const auto duration = (reception->getDataEndTime() - start) / count;
        int erasures = 0;
        for (int i = 0; i < count; ++i) {
            auto end = start + duration;
            if (!(snir->getMin(start, end) > threshold) && ++erasures > 1)
                return false;
            start = end;
        }
        return true;
    }
};

Define_Module(AcousticRateReceiver);

/**
 * @ingroup maritime_acoustic
 *
 * Selects power and bitrate from the most recent attempt on one link.
 * Only actual radio departures consume feedback and count toward energy.
 */
class AcousticAdaptiveTransmitter : public GenericTransmitter, public cListener
{
  private:
    enum class Policy { ROBUST, FAST, ADAPTIVE };
    Policy policy = Policy::ADAPTIVE;
    bps fastBitrate = bps(NaN);
    W robustPower = W(NaN);
    W fastPower = W(NaN);
    double target = NaN;
    simtime_t lifetime;
    int dataBlocks = 0;
    simtime_t lastFeedback;
    int pendingId = -1;
    bool fastFeasible = false;
    double radiatedJoules = 0;
    simsignal_t modeSignal = SIMSIGNAL_NULL;
    simsignal_t decodedSignal = SIMSIGNAL_NULL;

  protected:
    virtual void initialize(int stage) override
    {
        GenericTransmitter::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            const auto name = par("policy").stdstringValue();
            if (name == "fast")
                policy = Policy::FAST;
            else if (name == "robust")
                policy = Policy::ROBUST;
            else if (name != "adaptive")
                throw cRuntimeError("Unknown acoustic transmitter policy");
            fastBitrate = bps(par("fastBitrate"));
            fastPower = W(par("fastPower"));
            robustPower = W(getSubmodule("analogModel")->par("power"));
            lifetime = par("feedbackLifetime");
            auto blocks = par("parityDataBlocks").intValue();
            if (blocks < 0 || blocks == 1 || blocks >= INT_MAX)
                throw cRuntimeError("parityDataBlocks must be zero or at least two with room for one parity block");
            dataBlocks = blocks;
            if (par("signalAnalogRepresentation").stdstringValue() != "dimensional" ||
                !(bitrate > bps(0) && fastBitrate > bitrate && std::isfinite(fastBitrate.get())) ||
                !(fastPower > W(0) && fastPower <= robustPower && std::isfinite(robustPower.get())) ||
                lifetime <= SIMTIME_ZERO || !(par("margin").doubleValue() >= 0))
                throw cRuntimeError("Invalid dimensional acoustic modem rates, powers, margin or feedback lifetime");
            modeSignal = registerSignal("fastMode");
            decodedSignal = registerSignal("decoded");
        }
        else if (stage == INITSTAGE_PHYSICAL_LAYER) {
            auto peer = getModuleByPath(par("feedbackRadio").stringValue());
            auto radio = check_and_cast<IRadio *>(peer);
            auto receiver = check_and_cast<const AcousticRateReceiver *>(radio->getReceiver());
            target = receiver->requiredSnir(fastBitrate) * math::dB2fraction(par("margin"));
            if (!std::isfinite(target) || peer == getParentModule())
                throw cRuntimeError("Expected a finite fast mode threshold and a separate feedback radio");
            getParentModule()->subscribe(transmissionStartedSignal, this);
            peer->subscribe(receptionEndedSignal, this);
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *details) override
    {
        if (signal == transmissionStartedSignal) {
            auto tx = check_and_cast<const AcousticModeTransmission *>(value);
            pendingId = tx->getId();
            fastFeasible = false;
            radiatedJoules += tx->power.get() * tx->getDuration().dbl();
            emit(modeSignal, tx->rate == fastBitrate);
        }
        else if (signal == receptionEndedSignal) {
            auto tx = check_and_cast<const IReception *>(value)->getTransmission();
            if (tx->getTransmitterRadio() != check_and_cast<IRadio *>(getParentModule()))
                return;
            auto packet = check_and_cast<Packet *>(details);
            emit(decodedSignal, !packet->hasBitError());
            if (tx->getId() != pendingId)
                return;
            pendingId = -1;
            lastFeedback = simTime();
            // Compare at the candidate power, not at the last packet's power.
            auto previous = check_and_cast<const AcousticModeTransmission *>(tx);
            auto snir = packet->getTag<SnirInd>()->getMinimumSnir();
            fastFeasible = !packet->hasBitError() && snir * (fastPower.get() / previous->power.get()) > target;
        }
    }

    virtual void finish() override
    {
        recordScalar("radiatedEnergy", radiatedJoules, "J");
    }

  public:
    virtual W getMaxPower() const override { return robustPower; }

    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override
    {
        if (packet->findTag<SignalBitrateReq>() || packet->findTag<SignalPowerReq>())
            throw cRuntimeError("Acoustic modem policy cannot override packet rate or power requests");
        bool fast = policy == Policy::FAST || (policy == Policy::ADAPTIVE && fastFeasible && startTime - lastFeedback < lifetime);
        auto rate = fast ? fastBitrate : bitrate;
        auto power = fast ? fastPower : robustPower;
        auto header = packet->peekAtFront<GenericPhyHeader>();
        simtime_t headerTime = (headerLength / rate).get<s>();
        auto payload = packet->getDataLength() - header->getChunkLength();
        simtime_t dataTime = (payload / rate).get<s>();
        if (dataBlocks) {
            auto bits = payload.get<b>();
            if (bits < dataBlocks)
                throw cRuntimeError("Acoustic coding requires at least one payload bit per data block");
            auto blockBits = b(bits / dataBlocks + (bits % dataBlocks != 0));
            simtime_t blockTime = (blockBits / rate).get<s>();
            if (blockTime <= SIMTIME_ZERO)
                throw cRuntimeError("Acoustic coding block is shorter than one simulation tick");
            dataTime = blockTime * (dataBlocks + 1);
        }
        auto endTime = startTime + preambleDuration + headerTime + dataTime;
        auto mobility = radio->getAntenna()->getMobility();
        auto position = mobility->getCurrentPosition();
        auto orientation = mobility->getCurrentAngularPosition();
        auto analog = getAnalogModel()->createAnalogModel(preambleDuration, headerTime, dataTime, Hz(NaN), Hz(NaN), power);
        return new AcousticModeTransmission(rate, power, dataBlocks, radio, packet, startTime, endTime, preambleDuration, headerTime, dataTime,
                position, position, orientation, orientation, nullptr, nullptr, nullptr, nullptr, analog);
    }
};

Define_Module(AcousticAdaptiveTransmitter);

} // namespace inet::physicallayer
