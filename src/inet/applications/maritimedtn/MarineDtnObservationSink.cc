// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/BundleRequest_m.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationSink.h"
#include "inet/applications/maritime/MarineObservationTiming.h"

namespace inet {

using namespace dtn;

/**
 * @ingroup maritime_observations
 *
 * Receives observations delivered to a registered local bundle service and checks their time
 * constraints.
 */
class MarineDtnObservationSink : public MarineObservationSink
{
  private:
    enum class Registration { INACTIVE, REGISTERING, ACTIVE, DEREGISTERING };
    Registration registration = Registration::INACTIVE;
    BundleProtocolAgent *agent = nullptr;
    std::string endpoint;
    simtime_t maxRecordAge;
    bool restartBlocked = false;
    int64_t expiredAtDestination = 0;
    int64_t invalidDestinationExpiry = 0;

    void setRegistration(bool active);
    void handleRegistration(const BundleRegistrationResult& result);
    void receiveBundle(const BundleDelivery& delivery);
    bool stopsAgent(const LifecycleOperation& operation) const;

  protected:
    virtual void initialize(int stage) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void finish() override;
};

Define_Module(MarineDtnObservationSink);

static const simsignal_t expiredAtDestinationSignal = cComponent::registerSignal("expiredAtDestination");
static const simsignal_t invalidDestinationExpirySignal = cComponent::registerSignal("invalidDestinationExpiry");
static const simsignal_t malformedSignal = cComponent::registerSignal("malformed");

void MarineDtnObservationSink::initialize(int stage)
{
    MarineObservationSink::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto configuredEndpoint = BundleEncoding::normalizeEndpoint(par("serviceEid").stringValue(), false);
        maxRecordAge = marineobservation::readDuration(par("maxRecordAge"));
        if (!configuredEndpoint || maxRecordAge <= SIMTIME_ZERO)
            throw cRuntimeError("A DTN observation sink needs a supported service EID and positive maxRecordAge");
        endpoint = *configuredEndpoint;
        const auto requestGate = gate("registrationOut")->getPathEndGate();
        const auto resultGate = gate("bundleIn")->getPathStartGate();
        agent = dynamic_cast<BundleProtocolAgent *>(requestGate->getOwnerModule());
        if (!agent || resultGate->getOwnerModule() != agent ||
            std::string(requestGate->getBaseName()) != "registrationIn" ||
            std::string(resultGate->getBaseName()) != "consumerOut" ||
            requestGate->getIndex() != resultGate->getIndex())
            throw cRuntimeError("Connect the DTN observation sink to matching local BPA registration and consumer gates");
    }
}

void MarineDtnObservationSink::setRegistration(bool active)
{
    registration = active ? Registration::REGISTERING : Registration::DEREGISTERING;
    auto request = new BundleRegistration("observation bundle registration");
    request->setEndpoint(endpoint.c_str());
    request->setActive(active);
    send(request, "registrationOut");
}

void MarineDtnObservationSink::handleStartOperation(LifecycleOperation *)
{
    if (restartBlocked)
        throw cRuntimeError("A crashed DTN sink needs its BPA binding to be cleared before restart");
    setRegistration(true);
}

bool MarineDtnObservationSink::stopsAgent(const LifecycleOperation& operation) const
{
    auto root = operation.getRootModule();
    return root == agent || root->containsModule(agent);
}

void MarineDtnObservationSink::handleStopOperation(LifecycleOperation *operation)
{
    accepting = false;
    if (stopsAgent(*operation))
        registration = Registration::INACTIVE;
    else if (registration != Registration::INACTIVE) {
        if (registration == Registration::ACTIVE)
            setRegistration(false);
        delayActiveOperationFinish(par("stopOperationTimeout"));
    }
}

void MarineDtnObservationSink::handleCrashOperation(LifecycleOperation *operation)
{
    accepting = false;
    restartBlocked = registration != Registration::INACTIVE && !stopsAgent(*operation);
    registration = Registration::INACTIVE;
}

void MarineDtnObservationSink::handleMessageWhenUp(cMessage *message)
{
    const std::unique_ptr<cMessage> owned(message);
    if (!message->arrivedOn("bundleIn"))
        throw cRuntimeError("Unexpected DTN observation sink message");
    if (const auto result = dynamic_cast<const BundleRegistrationResult *>(message))
        handleRegistration(*result);
    else if (accepting)
        receiveBundle(*check_and_cast<BundleDelivery *>(message));
}

void MarineDtnObservationSink::handleMessageWhenDown(cMessage *message)
{
    if (message->arrivedOn("bundleIn"))
        delete message;
    else
        MarineObservationSink::handleMessageWhenDown(message);
}

void MarineDtnObservationSink::handleRegistration(const BundleRegistrationResult& result)
{
    if (result.getEndpoint() != endpoint || !result.getAccepted())
        throw cRuntimeError("BPA refused the DTN observation sink registration change");
    if (registration == Registration::REGISTERING) {
        registration = Registration::ACTIVE;
        if (operationalState == State::STOPPING_OPERATION)
            setRegistration(false);
        else
            accepting = true;
    }
    else if (registration == Registration::DEREGISTERING) {
        registration = Registration::INACTIVE;
        finishActiveOperation();
    }
    else
        throw cRuntimeError("Unexpected DTN observation sink registration result");
}

void MarineDtnObservationSink::receiveBundle(const BundleDelivery& delivery)
{
    const auto length = delivery.getAduArraySize();
    if (delivery.getDestination() != endpoint ||
        length > static_cast<size_t>(MarineObservationCodec::HEADER_BYTES + maxPayloadBytes)) {
        malformed++;
        emit(malformedSignal, 1L);
        return;
    }
    std::vector<uint8_t> bytes(length);
    for (size_t i = 0; i < length; ++i)
        bytes[i] = delivery.getAdu(i);
    auto packet = std::make_unique<Packet>("DTN observation", makeShared<BytesChunk>(std::move(bytes)));
    simtime_t created;
    if (MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), created)) {
        if (maxRecordAge > SimTime::getMaxTime() - created) {
            invalidDestinationExpiry++;
            emit(invalidDestinationExpirySignal, 1L);
            return;
        }
        if (simTime() >= created + maxRecordAge) {
            expiredAtDestination++;
            emit(expiredAtDestinationSignal, 1L);
            return;
        }
    }
    acceptObservation(packet.release());
}

void MarineDtnObservationSink::finish()
{
    MarineObservationSink::finish();
    recordScalar("expiredAtDestination", expiredAtDestination);
    recordScalar("invalidDestinationExpiry", invalidDestinationExpiry);
}

} // namespace inet
