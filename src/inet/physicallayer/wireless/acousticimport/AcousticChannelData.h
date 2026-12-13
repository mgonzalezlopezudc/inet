// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICCHANNELDATA_H
#define __INET_ACOUSTICCHANNELDATA_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <variant>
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
 * @ingroup maritime_acoustic
 *
 * Validated effective-path data for fixed endpoints or prepared tracks.
 *
 * A snapshot is selected at transmission departure and used for both
 * propagation and attenuation.
 */
class INET_API AcousticChannelData : public cSimpleModule, public cListener
{
  public:
    /** Gives the linear power gain at one frequency in hertz. */
    struct FrequencySample {
        double frequencyHz;
        double powerGain;
    };

    /** Describes effective delay and spectral power gain for a directed path at one sample time. */
    struct Snapshot {
        simtime_t time;
        simtime_t delay;
        std::optional<simtime_t> delaySpread;
        std::vector<FrequencySample> samples;

        /** Interpolate linear power gain between frequency samples. Extrapolation raises an error. */
        double interpolateGain(double frequencyHz) const;
    };

    /** Refers to a stored snapshot or owns an interpolated value. */
    using SnapshotSelection = std::variant<const Snapshot *, Snapshot>;

    /** Keeps playback coordinates and exact simulation times for one moving endpoint. */
    struct Track {
        std::string path; // Canonical filename, after containment validation
        std::vector<double> playback; // BonnMotion time/x/y/z quadruples
        std::vector<simtime_t> times;

        Coord positionAt(simtime_t time) const;
    };

    /** Bounds data volume and the number of rows, endpoints and links accepted during import. */
    struct LoadLimits {
        size_t bytes = 64 * 1024 * 1024;
        size_t rows = 1000000;
        size_t endpoints = 128;
        size_t links = 16384;
    };

    /**
     * Binds endpoint geometry, time and frequency limits to snapshots indexed by directed
     * transmitter and receiver pairs.
     */
    struct Dataset {
        std::string id;
        std::string frameId;
        std::map<std::string, Coord> endpoints;
        std::map<std::string, Track> mobileTracks;
        double positionToleranceM;
        double lowFrequencyHz;
        double highFrequencyHz;
        double referenceFrequencyHz;
        simtime_t start;
        simtime_t end;
        simtime_t maxDelay;
        simtime_t maxPacketDuration;
        simtime_t maxSnapshotAge;
        std::map<std::pair<std::string, std::string>, std::vector<Snapshot>> links;
        std::map<std::pair<std::string, std::string>, std::set<simtime_t>> interpolationStarts;

        /** Use the latest sample at or before departure. The dataset end time is exclusive. */
        const Snapshot& lookup(const std::string& tx, const std::string& rx, simtime_t departure) const;
        /**
         * Interpolate only inside a validated interval when requested. Otherwise return a pointer
         * to the stored sample selected by lookup(). Keep the dataset alive while using it.
         */
        SnapshotSelection selectSnapshot(const std::string& tx, const std::string& rx,
                simtime_t departure, bool interpolate) const;
        /** Reject frequencies outside the dataset band before sampling the selected path. */
        double gainAt(const Snapshot& snapshot, double frequencyHz) const;
    };

  protected:
    Dataset dataset;
    bool datasetLoaded = false;
    std::map<const IMobility *, std::string> endpointByMobility;
    std::set<const IRadio *> boundRadios;
    const IRadioMedium *medium = nullptr;

    void ensureDatasetLoaded();
    void validateLookup(const ITransmission *transmission, const std::string& tx, const std::string& rx) const;

  protected:
    virtual int numInitStages() const override;
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, cObject *value, cObject *details) override;

  public:
    virtual ~AcousticChannelData() { unsubscribeAll(); }
    /** Read and validate a fixed-endpoint acoustic dataset from the given directory. */
    static Dataset readDataset(const std::string& directory);
    /** Load the version 2 dataset and its tracks subject to the supplied resource limits. */
    static Dataset readMobileDataset(const std::string& directory, const LoadLimits& limits);
    /** Resolve the track by endpoint identifier for mobility replay. */
    const Track& requireMobileTrack(const char *id);
    const Dataset& getDataset() const { return dataset; }
    const Snapshot& lookup(const ITransmission *transmission, const IMobility *receiverMobility) const;
    SnapshotSelection selectSnapshot(const ITransmission *transmission, const IMobility *receiverMobility) const;
    /** Check the transmitter and receiver positions against the selected dataset at departure. */
    void validateDepartureGeometry(const ITransmission *transmission, const IMobility *receiverMobility,
            const Coord& receiverPosition) const;
    void validateRadios() const;
    const std::string& getEndpoint(const IMobility *mobility) const;
};

} // namespace physicallayer
} // namespace inet

#endif
