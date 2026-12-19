// SPDX-License-Identifier: LGPL-3.0-or-later
#include <map>
#include <memory>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/packet/Packet.h"

namespace inet {

class MarineDeliveryFeedback : public cSimpleModule, public cListener
{
  private:
    using cListener::finish;
    using cListener::receiveSignal;

    std::string role;
    int sourceId = 0;
    int firstSourceId = 0;
    int secondSourceId = 0;
    simtime_t maxAge;
    std::map<std::pair<uint32_t, uint64_t>, simtime_t> seen;
    int64_t accepted = 0, duplicates = 0, expired = 0, rejected = 0;

    virtual void initialize() override
    {
        role = par("role").stdstringValue();
        sourceId = par("sourceId");
        firstSourceId = par("firstSourceId");
        secondSourceId = par("secondSourceId");
        maxAge = par("maxAge");
        if (maxAge <= SIMTIME_ZERO || (role != "origin" && role != "relay" && role != "endpoint") ||
            (role == "endpoint" && sourceId <= 0) ||
            (role == "relay" && (firstSourceId <= 0 || secondSourceId <= 0 || firstSourceId == secondSourceId)))
            throw cRuntimeError("Invalid delivery feedback configuration");
        if (role == "origin") {
            auto agent = getModuleByPath(par("agentModule"));
            if (!agent)
                throw cRuntimeError("Delivery feedback agent not found");
            agent->subscribe("deliveredBundle", this);
        }
    }

    void accept(Packet *packet)
    {
        std::unique_ptr<Packet> owner(packet);
        simtime_t creation;
        auto header = MarineObservationCodec::readHeader(*packet, MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES,
                                                         simTime(), creation);
        if (!header || (role == "endpoint" && header->getSourceId() != static_cast<uint32_t>(sourceId))) {
            ++rejected;
            return;
        }
        if (simTime() - creation >= maxAge) {
            ++expired;
            return;
        }
        for (auto it = seen.begin(); it != seen.end();)
            if (it->second <= simTime())
                it = seen.erase(it);
            else
                ++it;
        const auto key = std::make_pair(header->getSourceId(), header->getSequence());
        if (!seen.emplace(key, creation + maxAge).second) {
            ++duplicates;
            return;
        }
        if (role == "relay") {
            const auto id = header->getSourceId();
            if (id != static_cast<uint32_t>(firstSourceId) && id != static_cast<uint32_t>(secondSourceId)) {
                ++rejected;
                return;
            }
            ++accepted;
            send(owner.release(), "out", id == static_cast<uint32_t>(firstSourceId) ? 0 : 1);
        }
        else if (role == "origin") {
            ++accepted;
            send(owner.release(), "out", 0);
        }
        else
            ++accepted;
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        accept(check_and_cast<Packet *>(value)->dup());
    }
    virtual void handleMessage(cMessage *message) override { accept(check_and_cast<Packet *>(message)); }
    virtual void finish() override
    {
        recordScalar("accepted", accepted);
        recordScalar("duplicates", duplicates);
        recordScalar("expired", expired);
        recordScalar("rejected", rejected);
    }
  public:
    virtual ~MarineDeliveryFeedback() override { unsubscribeAll(); }
};

Define_Module(MarineDeliveryFeedback);

} // namespace inet
