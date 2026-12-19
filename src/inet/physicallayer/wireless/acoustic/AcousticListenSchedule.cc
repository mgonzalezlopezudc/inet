// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Controls an isolated receiving radio. Times refer to command issue,
 * so a nonzero radio switching delay consumes part of each window.
 */
class AcousticListenSchedule : public SimpleModule
{
  private:
    IRadio *radio = nullptr;
    std::vector<simtime_t> commands;
    size_t next = 0;
    cMessage *timer = nullptr;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            radio = check_and_cast<IRadio *>(getModuleByPath(par("radioModule").stringValue()));
            for (const auto& field : cStringTokenizer(par("windows").stringValue()).asVector()) {
                auto time = SimTime::parse(field.c_str());
                if (time < SIMTIME_ZERO || (!commands.empty() && time <= commands.back()))
                    throw cRuntimeError("Acoustic listen commands require increasing nonnegative times");
                commands.push_back(time);
            }
            if (commands.size() % 2)
                throw cRuntimeError("Acoustic listen windows require wake and sleep pairs");
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER) {
            if (radio->getRadioMode() != IRadio::RADIO_MODE_SLEEP)
                throw cRuntimeError("A scheduled acoustic receiver must start asleep");
            if (!commands.empty()) {
                timer = new cMessage("acoustic listen command");
                scheduleAt(commands.front(), timer);
            }
        }
    }

    virtual void handleMessage(cMessage *message) override
    {
        ASSERT(message == timer);
        bool wake = next % 2 == 0;
        if (radio->getRadioMode() != (wake ? IRadio::RADIO_MODE_SLEEP : IRadio::RADIO_MODE_RECEIVER))
            throw cRuntimeError("Acoustic listen command overlaps a radio transition or another controller");
        radio->setRadioMode(wake ? IRadio::RADIO_MODE_RECEIVER : IRadio::RADIO_MODE_SLEEP);
        if (++next < commands.size())
            scheduleAt(commands[next], timer);
    }

  public:
    ~AcousticListenSchedule() override { cancelAndDelete(timer); }
};

Define_Module(AcousticListenSchedule);

} // namespace inet::physicallayer
