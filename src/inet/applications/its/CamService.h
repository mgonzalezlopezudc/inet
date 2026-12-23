//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CAMSERVICE_H
#define __INET_CAMSERVICE_H

#include "inet/common/SimpleModule.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class Packet;

/**
 * ETSI Cooperative Awareness Basic Service (CA basic service) module.
 *
 * Implements ETSI TS 103 900 CAM generation rules (kinematic change thresholds,
 * DCC-constrained minimum generation intervals, low/very-low-frequency container
 * scheduling, and fixed-rate RSU mode) as well as CAM reception over BTP-B.
 */
class INET_API CamService : public SimpleModule, public cListener, public BtpSocket::ICallback
{
  protected:
    static const simsignal_t camPositionSampledSignal; ///< TimestampIts in milliseconds at each generation check.
    static const simsignal_t camGeneratedSignal;   ///< Emitted when a CAM packet is generated and submitted to BTP.
    static const simsignal_t camTransmittedSignal; ///< Emitted when a generated CAM actually begins PHY transmission.
    static const simsignal_t camReceivedSignal;    ///< Emitted when a valid CAM packet is received and decoded.

    ItsPosition *position = nullptr;                     ///< Local kinematic and geographic position provider.
    BtpSocket socket;                                    ///< BTP-B socket bound to the CAM port.
    opp_component_ptr<cModule> radio;                    ///< Local radio module monitored for PHY transmission starts.
    opp_component_ptr<cModule> congestionSource;         ///< Optional DCC module providing effective channel busy ratio.
    cMessage *checkTimer = nullptr;                      ///< Self-message timer triggering CAM generation checks.
    uint32_t stationId = 0;                              ///< Originating ITS station identifier.
    uint8_t trafficClass = 0;                            ///< GeoNetworking traffic class for outgoing CAMs.
    bool roadsideUnit = false;                           ///< True when configured in fixed-rate RSU mode.
    simtime_t checkInterval;                             ///< Periodic kinematic check interval.
    simtime_t nextMotionCheck;                           ///< Scheduled simulation time of the next periodic motion check.
    simtime_t configuredDccMinimumInterval;              ///< Baseline configured DCC minimum CAM generation interval.
    simtime_t dccMinimumInterval;                        ///< Current DCC-adjusted minimum CAM generation interval.
    simtime_t generationInterval;                        ///< Current adaptive CAM generation interval.
    simtime_t lastGeneration;                            ///< Simulation time when the most recent CAM was generated.
    unsigned int consecutiveIntervalTriggers = 0;        ///< Count of consecutive interval-triggered CAMs without motion triggers.
    bool generated = false;                              ///< True once at least one CAM has been generated.
    simtime_t lastLowFrequency = -1;                     ///< Simulation time when the LowFrequencyContainer was last included.
    simtime_t lastVeryLowFrequency = -1;                 ///< Simulation time when the VeryLowFrequency extension was last included.
    long lastTransmittedTreeId = -1;                     ///< Packet tree ID of the last CAM observed starting PHY transmission.
    Coord lastTransmittedPosition;                       ///< Scene position encoded in the last transmitted CAM.
    double lastTransmittedHeading = 0;                   ///< Heading (degrees) encoded in the last transmitted CAM.
    double lastTransmittedSpeed = 0;                     ///< Speed (m/s) encoded in the last transmitted CAM.

    /**
     * Returns the number of initialization stages required by CamService.
     *
     * @return Total number of OMNeT++ initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Configures station identity, timing parameters, BTP socket, and radio/DCC subscriptions.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Dispatches generation-check timers and incoming BTP socket messages.
     *
     * @param message Timer or BTP packet message.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Tracks actual PHY transmission start times of generated CAMs to update motion reference state.
     *
     * @param source Component emitting the transmission-started signal.
     * @param signal Signal identifier.
     * @param value Started ITransmission object.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;

    /**
     * Updates the DCC minimum generation interval from effective channel busy ratio reports.
     *
     * @param source Component emitting the busy-ratio signal.
     * @param signal Signal identifier.
     * @param value Effective channel busy ratio in [0, 1] or NaN.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;

    /**
     * Computes the DCC-imposed minimum CAM generation interval for a given channel busy ratio.
     *
     * @param ratio Effective channel busy ratio in [0, 1] or NaN.
     */
    void updateDccMinimumInterval(double ratio);

    /**
     * Evaluates CAM triggering conditions (motion thresholds or generation interval) and schedules the next check.
     */
    void checkGeneration();

    /**
     * Builds, tags, and submits a new CAM packet via BTP and GeoNetworking SHB.
     *
     * @param sample Current kinematic and geographic position sample.
     */
    void generate(const ItsPositionSample& sample);

    /**
     * Checks whether heading (> 4 deg), position (> 4 m), or speed (> 0.5 m/s) changed since the last transmitted CAM.
     *
     * @param sample Current position sample.
     * @return True if any kinematic threshold is exceeded.
     */
    bool moved(const ItsPositionSample& sample) const;

    /**
     * Validates and decodes an incoming CAM received via BTP-B.
     *
     * @param socket Receiving BTP socket.
     * @param packet Received CAM packet (ownership transferred to this callback).
     * @param indication BTP port indication metadata.
     */
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

  public:
    /**
     * Closes the BTP socket, cancels timers, and unsubscribes from radio and DCC signals.
     */
    virtual ~CamService();
};

} // namespace inet

#endif
