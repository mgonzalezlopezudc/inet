// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>

#include "inet/common/ModuleAccess.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerMedium.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerRadio.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerTransmission.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerTransmitter.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"
#include "inet/physicallayer/wireless/generic/GenericPhyHeader_m.h"

namespace inet::physicallayer {

Define_Module(AcousticPerRadio);

void AcousticPerRadio::initialize(int stage)
{
    GenericRadio::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        if (separateReceptionParts || separateTransmissionParts) {
            mediumModuleId = -1;
            throw cRuntimeError("Acoustic PER requires whole-signal radio operation");
        }
        if (!dynamic_cast<AcousticPerMedium *>(medium.get()) || !hasCompatiblePerComponents()) {
            mediumModuleId = -1;
            throw cRuntimeError("Acoustic PER radio, receiver, transmitter and medium must be paired");
        }
    }
}

bool AcousticPerRadio::hasCompatiblePerComponents() const
{
    return dynamic_cast<const AcousticPerReceiver *>(receiver) &&
           dynamic_cast<const AcousticPerTransmitter *>(transmitter);
}

void AcousticPerRadio::endReception(cMessage *timer)
{
    auto signal = static_cast<WirelessSignal *>(timer->getControlInfo());
    auto part = static_cast<IRadioSignal::SignalPart>(timer->getKind());
    bool eligible = std::find(attemptedReceptionTimers.begin(), attemptedReceptionTimers.end(), timer) != attemptedReceptionTimers.end() &&
        isReceiverMode(radioMode) && signal->getArrival()->getEndTime() == simTime();
    auto perMedium = check_and_cast<AcousticPerMedium *>(medium.get());
    if (eligible) {
        if (part != IRadioSignal::SIGNAL_PART_WHOLE || perMedium->authorizedRadio != nullptr)
            throw cRuntimeError("Invalid or nested acoustic PER outcome authorization");
        perMedium->authorizedRadio = this;
        perMedium->authorizedTransmission = signal->getTransmission();
    }
    try {
        if (eligible)
            perMedium->RadioMedium::getReceptionDecision(this, signal->getListening(), signal->getTransmission(), part);
    }
    catch (...) {
        if (eligible) {
            perMedium->authorizedRadio = nullptr;
            perMedium->authorizedTransmission = nullptr;
        }
        throw;
    }
    if (eligible) {
        perMedium->authorizedRadio = nullptr;
        perMedium->authorizedTransmission = nullptr;
    }
    GenericRadio::endReception(timer);
}

} // namespace inet::physicallayer
