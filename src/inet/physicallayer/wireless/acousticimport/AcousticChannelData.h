// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICCHANNELDATA_H
#define __INET_ACOUSTICCHANNELDATA_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "inet/common/INETDefs.h"
#include "inet/common/geometry/common/Coord.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {
namespace physicallayer {

class IRadio;
class IRadioMedium;
class ITransmission;

/**
 * Validated fixed-endpoint effective-path channel samples.
 *
 * A snapshot is selected at transmission departure. The receiver and
 * propagation use the same immutable dataset and endpoint identities.
 */
class INET_API AcousticChannelData : public cSimpleModule, public cListener
{
  public:
    struct FrequencySample {
        double frequencyHz;
        double powerGain;
    };

    struct Snapshot {
        simtime_t time;
        simtime_t delay;
        std::optional<simtime_t> delaySpread;
        std::vector<FrequencySample> samples;

        double interpolateGain(double frequencyHz) const;
    };

    struct Dataset {
        std::string id;
        std::map<std::string, Coord> endpoints;
        double positionToleranceM;
        double lowFrequencyHz;
        double highFrequencyHz;
        double referenceFrequencyHz;
        simtime_t start;
        simtime_t end;
        simtime_t maxDelay;
        std::map<std::pair<std::string, std::string>, std::vector<Snapshot>> links;

        const Snapshot& lookup(const std::string& tx, const std::string& rx, simtime_t departure) const;
        double gainAt(const Snapshot& snapshot, double frequencyHz) const;
    };

  protected:
    Dataset dataset;
    std::map<const IMobility *, std::string> endpointByMobility;
    std::set<const IRadio *> boundRadios;
    const IRadioMedium *medium = nullptr;

  protected:
    virtual int numInitStages() const override;
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, cObject *value, cObject *details) override;

  public:
    virtual ~AcousticChannelData() { unsubscribeAll(); }
    static Dataset readDataset(const std::string& directory);
    const Dataset& getDataset() const { return dataset; }
    const Snapshot& lookup(const ITransmission *transmission, const IMobility *receiverMobility) const;
    void validateRadios() const;
    const std::string& getEndpoint(const IMobility *mobility) const;
};

} // namespace physicallayer
} // namespace inet

#endif
