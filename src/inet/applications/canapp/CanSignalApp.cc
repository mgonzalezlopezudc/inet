//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <set>

#include "inet/applications/canapp/CanApp.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/can/common/CanTag_m.h"

namespace inet::can {

/** Packs application signals at release time, independent of CAN arbitration and retries. */
class CanSignalApp : public CanApp
{
  protected:
    struct Field {
        std::string name;
        std::vector<unsigned int> bits;
        bool signedValue;
        double factor;
        double offset;
        simsignal_t receivedSignal;
    };

    std::vector<Field> fields;
    // Entries borrow the immutable signalUpdates parameter for the module lifetime.
    std::map<simtime_t, const cValueMap *> updates;

    void initialize(int stage) override
    {
        CanApp::initialize(stage);
        if (stage != INITSTAGE_LOCAL)
            return;
        if ((frameFormat != CAN_CBFF && frameFormat != CAN_CEFF) || payloadLength < 1 || payloadLength > 8)
            throw cRuntimeError("CanSignalApp requires a Classical CAN payload of 1 to 8 bytes");
        auto layout = check_and_cast<cValueArray *>(par("signalLayout").objectValue());
        std::set<std::string> names;
        std::set<int> occupied;
        for (int i = 0; i < layout->size(); i++) {
            auto entry = check_and_cast<cValueMap *>(layout->get(i).objectValue());
            Field field;
            field.name = entry->get("name").stringValue();
            field.signedValue = entry->get("signedValue").boolValue();
            field.factor = entry->get("factor").doubleValue();
            field.offset = entry->get("offset").doubleValue();
            auto bits = check_and_cast<cValueArray *>(entry->get("bits").objectValue());
            if (field.name.empty() || !names.insert(field.name).second || bits->size() < 1 || bits->size() > 32 ||
                    !std::isfinite(field.factor) || field.factor == 0 || !std::isfinite(field.offset))
                throw cRuntimeError("Invalid signal field '%s'", field.name.c_str());
            for (int j = 0; j < bits->size(); j++) {
                auto bit = bits->get(j).intValue();
                if (bit < 0 || bit >= 8 * payloadLength || !occupied.insert(bit).second)
                    throw cRuntimeError("Out-of-range or overlapping bits in '%s'", field.name.c_str());
                field.bits.push_back(bit);
            }
            field.receivedSignal = registerSignal(("signalReceived" + field.name).c_str());
            fields.push_back(std::move(field));
        }
        if (fields.empty())
            throw cRuntimeError("Expected at least one signal field");
        auto changes = check_and_cast<cValueArray *>(par("signalUpdates").objectValue());
        for (int i = 0; i < changes->size(); i++) {
            auto change = check_and_cast<cValueMap *>(changes->get(i).objectValue());
            simtime_t time = change->get("time").doubleValueInUnit("s");
            if (time < SIMTIME_ZERO || (!updates.empty() && time <= updates.rbegin()->first))
                throw cRuntimeError("Signal times must be nonnegative and strictly increasing");
            updates.emplace(time, check_and_cast<cValueMap *>(change->get("values").objectValue()));
        }
    }

    std::vector<uint8_t> buildPayloadBytes(uint16_t len, CanFrameFormat fmt, uint16_t dlc) override
    {
        ASSERT(len == payloadLength && fmt == frameFormat);
        const auto *values = check_and_cast<cValueMap *>(par("signalValues").objectValue());
        if (values->size() == 0) {
            auto it = updates.upper_bound(simTime());
            if (it == updates.begin())
                throw cRuntimeError("No signal sample at first CAN release");
            values = std::prev(it)->second;
        }
        if (values->size() != static_cast<int>(fields.size()))
            throw cRuntimeError("Expected exactly one physical value for each signal");
        std::vector<uint8_t> data(len);
        for (const auto& field : fields) {
            double value = values->get(field.name.c_str()).doubleValue();
            double raw = std::round((value - field.offset) / field.factor);
            int64_t modulus = int64_t(1) << field.bits.size();
            int64_t minimum = field.signedValue ? -modulus / 2 : 0;
            // Compare in physical units. Subtracting a large offset (e.g. -39.9 - -40)
            // can otherwise magnify roundoff in the raw value. Reject ambiguous steps.
            double tolerance = 4 * std::numeric_limits<double>::epsilon() *
                    std::max({std::abs(value), std::abs(field.offset), std::abs(raw * field.factor)});
            if (!std::isfinite(raw) || raw < minimum || raw >= minimum + modulus ||
                    tolerance >= std::abs(field.factor) / 2 || std::abs(raw * field.factor + field.offset - value) > tolerance)
                throw cRuntimeError("Cannot represent physical value %g in '%s'", value, field.name.c_str());
            uint32_t bits = static_cast<int64_t>(raw);
            for (auto bit : field.bits) {
                data[bit / 8] |= (bits & 1) << (bit % 8);
                bits >>= 1;
            }
        }
        return data;
    }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (auto packet = dynamic_cast<Packet *>(message)) {
            auto ind = packet->findTag<CanInd>();
            if (ind && ind->getCanId() == canId && ind->getFrameFormat() == frameFormat &&
                    !ind->getRtr() && packet->getDataLength() == B(payloadLength)) {
                const auto payload = packet->peekDataAsBytes();
                const auto& data = payload->getBytes();
                for (const auto& field : fields) {
                    int64_t raw = 0;
                    for (auto bit = field.bits.rbegin(); bit != field.bits.rend(); ++bit)
                        raw = (raw << 1) | ((data[*bit / 8] >> (*bit % 8)) & 1);
                    int64_t modulus = int64_t(1) << field.bits.size();
                    if (field.signedValue && raw >= modulus / 2)
                        raw -= modulus;
                    double value = raw * field.factor + field.offset;
                    emit(field.receivedSignal, value);
                    EV_INFO << "CAN signal " << field.name << "=" << value << endl;
                }
            }
        }
        CanApp::handleMessageWhenUp(message);
    }
};

Define_Module(CanSignalApp);

} // namespace inet::can
