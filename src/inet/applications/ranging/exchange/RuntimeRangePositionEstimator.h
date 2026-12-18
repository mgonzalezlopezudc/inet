// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_RUNTIMERANGEPOSITIONESTIMATOR_H
#define __INET_RUNTIMERANGEPOSITIONESTIMATOR_H

#include <array>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Estimates a static 3D position from anchor ranges in one frame. Check the result status before
 * using the position because samples can expire and the geometry can be rank deficient.
 */
class INET_API RuntimeRangePositionEstimator : public ApplicationBase
{
  public:
    enum class Status { DOWN = 0, INSUFFICIENT = 1, RANK_DEFICIENT = 2, INVALID_SOLUTION = 3,
                        RESIDUAL_EXCEEDED = 4, VALID = 5, EXPIRED = 6 };
    /**
     * Reports solution status, contributing references and validity times alongside the optional
     * position and residual.
     */
    struct Result {
        Status status = Status::INSUFFICIENT;
        std::vector<std::string> references;
        std::optional<simtime_t> oldest;
        std::optional<simtime_t> newest;
        std::optional<double> residual;
        std::optional<std::array<double, 3>> position;
        std::optional<simtime_t> expiry;
    };

    /**
     * One range observation paired with the anchor position and the platform's dead-reckoned
     * position at the observation timestamp.
     */
    struct MobileObservation {
        std::array<double, 3> anchor;
        double range;
        std::array<double, 3> drPosition;
    };

  private:
    struct Sample {
        simtime_t timestamp;
        simtime_t expiry;
        double range;
        bool valid;
        bool conflict;
        std::array<double, 3> drPosition = {};
    };
    struct FusedFix {
        std::array<double, 3> position;
        std::array<double, 3> drPosition;
        simtime_t expiry;
    };
    std::string frameId;
    std::map<std::string, std::array<double, 3>> anchors;
    std::map<std::string, Sample> samples;
    simtime_t maxAge;
    double maxResidual = 0;
    bool motionCompensation = false;
    bool deadReckoningFusion = false;
    double drFusionAlpha = 1.0;
    std::array<double, 3> drVelocityBias = {};
    IMobility *mobility = nullptr;
    simtime_t drEpoch;
    std::optional<FusedFix> fusedFix;
    cMessage *expiryTimer = nullptr;
    int producerId = -1;
    Result result;
    long resultRevision = 0;
    static const simsignal_t positionEstimateChangedSignal;

    std::array<double, 3> getDeadReckonedPosition(simtime_t at) const;
    void reevaluate();
    void scheduleExpiry();
    void notifyResultChange(const Result& previous);
    void validateCaller(const cModule *caller, const cModule& producer) const;

  protected:
    void bindProducer(const cModule& producer);
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

  public:
    virtual ~RuntimeRangePositionEstimator();
    /**
     * Solve for a static position from anchor coordinates and ranges. Inspect the returned status
     * before reading the optional position and residual.
     */
    static Result solveRanges(const std::vector<std::pair<std::array<double, 3>, double>>& observations, double maxResidual);
    /**
     * Solve for the platform position at referenceDrPosition from non-simultaneous anchor ranges
     * by shifting each anchor into an equivalent virtual anchor at the reference time.
     */
    static Result solveMobileRanges(const std::vector<MobileObservation>& observations,
            const std::array<double, 3>& referenceDrPosition, double maxResidual);
    const std::string& getFrameId() const { return frameId; }
    std::vector<std::string> getAnchorIds() const;
    /**
     * Submit a nonempty group from the bound producer in the estimator's frame. Observation time
     * must be between simulation start and now.
     */
    void acceptObservationGroup(const cModule& producer, const SyntheticRangeObservationGroup& group);
    /**
     * Clear the producer's samples and reevaluate the solution, notifying listeners if the
     * result changes.
     */
    void withdraw(const cModule& producer);
    /**
     * Return a snapshot that accounts for expiry at the current tick even if the expiry timer
     * has yet to run.
     */
    Result getResult() const;
};

} // namespace inet
#endif
