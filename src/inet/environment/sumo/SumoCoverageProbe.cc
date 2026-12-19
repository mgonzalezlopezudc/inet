//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/common/ModuleRefByPar.h"
#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet::physicalenvironment {

/** Measure distance and obstacle attenuation on a regular receiver grid. */
class SumoCoverageProbe : public SimpleModule
{
  private:
    static const simsignal_t receivedPowerSignal;
    ModuleRefByPar<physicallayer::IRadioMedium> medium;
    cMessage *sampleTimer = nullptr;
    Coord source;
    Coord first;
    int rows = 0;
    int columns = 0;
    double spacing = 0;
    double transmitPower = 0;
    Hz frequency;
    simtime_t interval;

  protected:
    void initialize() override
    {
        SimpleModule::initialize();
        medium.reference(this, "radioMediumModule", true);
        source = Coord(par("sourceX"), par("sourceY"), par("sourceZ"));
        first = Coord(par("firstX"), par("firstY"), par("receiverZ"));
        rows = par("rows");
        columns = par("columns");
        spacing = par("spacing");
        frequency = Hz(par("frequency").doubleValue());
        transmitPower = par("transmitPower");
        interval = par("interval");
        simtime_t start = par("startTime");
        if (!std::isfinite(source.length()) || !std::isfinite(first.length()) ||
            rows <= 0 || columns <= 0 || !std::isfinite(spacing) || spacing <= 0 ||
            !std::isfinite(frequency.get()) || frequency <= Hz(0) ||
            !std::isfinite(transmitPower) || transmitPower <= 0 ||
            interval <= SIMTIME_ZERO || start < SIMTIME_ZERO)
            throw cRuntimeError("Invalid coverage grid, timing or transmitter parameters");
        scheduleAt(start, sampleTimer = new cMessage("sampleGrid"));
    }

    void handleMessage(cMessage *message) override
    {
        if (message != sampleTimer)
            throw cRuntimeError("Unexpected coverage probe message");
        const auto speed = medium->getPropagation()->getPropagationSpeed();
        const auto obstacleLoss = medium->getObstacleLoss();
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                Coord receiver = first + Coord(column * spacing, row * spacing, 0);
                double path = medium->getPathLoss()->computeDistancePathLoss(speed, frequency, m(source.distance(receiver)));
                double obstacle = obstacleLoss ? obstacleLoss->computeObstacleLoss(frequency, source, receiver) : 1;
                if (!(path >= 0 && path <= 1 && obstacle >= 0 && obstacle <= 1))
                    throw cRuntimeError("Invalid grid loss at (%d, %d), use a distance-based path loss model", column, row);
                emit(receivedPowerSignal, transmitPower * path * obstacle);
            }
        }
        scheduleAfter(interval, sampleTimer);
    }

  public:
    ~SumoCoverageProbe() override { cancelAndDelete(sampleTimer); }
};

Define_Module(SumoCoverageProbe);

const simsignal_t SumoCoverageProbe::receivedPowerSignal = registerSignal("receivedPower");

} // namespace inet::physicalenvironment
