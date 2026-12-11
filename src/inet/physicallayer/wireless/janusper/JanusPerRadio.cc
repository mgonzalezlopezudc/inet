// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/janusper/JanusPerRadio.h"

#include "inet/physicallayer/wireless/janusper/JanusPerReceiver.h"
#include "inet/physicallayer/wireless/janusper/JanusPerTransmitter.h"

namespace inet::physicallayer {

Define_Module(JanusPerRadio);

bool JanusPerRadio::hasCompatiblePerComponents() const
{
    return dynamic_cast<const JanusPerTransmitter *>(transmitter) &&
           dynamic_cast<const JanusPerReceiver *>(receiver);
}

void JanusPerRadio::encapsulate(Packet *packet) const
{
    Radio::encapsulate(packet);
}

void JanusPerRadio::decapsulate(Packet *packet) const
{
    Radio::decapsulate(packet);
}

} // namespace inet::physicallayer
