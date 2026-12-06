//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/contract/btp/BtpProtocol.h"

#include "inet/common/ProtocolGroup.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

const Protocol BtpProtocol::btpA("btpA", "BTP-A", Protocol::TransportLayer);
const Protocol BtpProtocol::btpB("btpB", "BTP-B", Protocol::TransportLayer);

ProtocolGroup *BtpProtocol::getBtpBPortProtocolGroup()
{
    static int handle = cSimulationOrSharedDataManager::registerSharedVariableName("inet::BtpProtocol::btpBPorts");
    return &getSimulationOrSharedDataManager()->getSharedVariable<ProtocolGroup>(handle, "btpBPorts", ProtocolGroup::Protocols{});
}

EXECUTE_PRE_NETWORK_SETUP(
    auto group = GeoNetworking::getNextHeaderProtocolGroup();
    const auto existingA = group->findProtocol(GEO_NETWORKING_BTP_A);
    const auto existingB = group->findProtocol(GEO_NETWORKING_BTP_B);
    if ((existingA && existingA != &BtpProtocol::btpA) || (existingB && existingB != &BtpProtocol::btpB))
        throw cRuntimeError("GeoNetworking next-header numbers for BTP are already registered");
    if (!existingA)
        group->addProtocol(GEO_NETWORKING_BTP_A, &BtpProtocol::btpA);
    if (!existingB)
        group->addProtocol(GEO_NETWORKING_BTP_B, &BtpProtocol::btpB);
)

} // namespace inet
