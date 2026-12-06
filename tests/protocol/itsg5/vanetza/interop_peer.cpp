// SPDX-License-Identifier: LGPL-3.0-or-later

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

#include "vanetza/asn1/cam.hpp"
#include "vanetza/asn1/denm.hpp"
#include "vanetza/asn1/its/r2/WrappedExtensionContainers.h"
#include "vanetza/btp/header.hpp"
#include "vanetza/common/manual_runtime.hpp"
#include "vanetza/common/position_fix.hpp"
#include "vanetza/dcc/data_request.hpp"
#include "vanetza/dcc/interface.hpp"
#include "vanetza/geonet/data_confirm.hpp"
#include "vanetza/geonet/data_indication.hpp"
#include "vanetza/geonet/data_request.hpp"
#include "vanetza/geonet/dcc_field_generator.hpp"
#include "vanetza/geonet/router.hpp"
#include "vanetza/geonet/transport_interface.hpp"

using namespace vanetza;
namespace fs = std::filesystem;

namespace {

const MacAddress peerAddress {0x02, 0, 0, 0, 0, 1};
const MacAddress inetAddress {0x02, 0, 0, 0, 0, 2};
const Clock::time_point epoch {std::chrono::milliseconds(710000001234)};
constexpr uint32_t sharedDccField = 0x99000100;

void require(bool condition, const char *description)
{
    if (!condition)
        throw std::runtime_error(description);
}

ByteBuffer read(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot read " + path.string());
    return ByteBuffer(std::istreambuf_iterator<char>(input), {});
}

void write(const fs::path& path, const ByteBuffer& bytes)
{
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    if (!output)
        throw std::runtime_error("Cannot write " + path.string());
}

class Wire : public dcc::RequestInterface
{
  public:
    ByteBuffer pdu;

    void request(const dcc::DataRequest& request, std::unique_ptr<ChunkPacket> packet) override
    {
        require(request.destination == cBroadcastMacAddress, "Unexpected Vanetza next hop");
        pdu.clear();
        for (auto layer : osi_layer_range<OsiLayer::Network, OsiLayer::Application>()) {
            ByteBuffer bytes;
            packet->layer(layer).convert(bytes);
            pdu.insert(pdu.end(), bytes.begin(), bytes.end());
        }
    }
};

class Congestion : public geonet::DccFieldGenerator
{
  public:
    geonet::DccField generate_dcc_field() override { return sharedDccField; }
};

class Facilities : public geonet::TransportInterface
{
  public:
    size_t delivered = 0;

    void indicate(const geonet::DataIndication& indication, std::unique_ptr<geonet::UpPacket> packet) override
    {
        if (indication.upper_protocol == geonet::UpperProtocol::BTP_A) {
            const auto header = btp::parse_btp_a(*packet);
            require(header.destination_port.host() == 4001 && header.source_port.host() == 4321, "BTP-A ports differ");
            require(indication.transport_type == geonet::TransportType::SHB, "BTP-A was not carried by SHB");
        }
        else {
            const auto header = btp::parse_btp_b(*packet);
            auto& cohesive = boost::get<CohesivePacket>(*packet);
            const auto application = cohesive[OsiLayer::Session];
            const ByteBuffer bytes(application.begin(), application.end());
            if (header.destination_port.host() == 2001) {
                asn1::r2::Cam cam;
                require(cam.decode(bytes) && cam.encode() == bytes, "Vanetza CAM decode or encode failed");
                const auto& position = cam->cam.camParameters.basicContainer.referencePosition;
                require(header.destination_port_info.host() == 0 && indication.transport_type == geonet::TransportType::SHB &&
                        cam->header.stationId == 0x05060708 && position.latitude == 413900000 && position.longitude == 21700000,
                        "INET CAM delivery fields differ");
            }
            else {
                asn1::r2::Denm denm;
                require(denm.decode(bytes) && denm.encode() == bytes, "Vanetza DENM decode or encode failed");
                const auto& management = denm->denm.management;
                require(header.destination_port.host() == 2002 && header.destination_port_info.host() == 0 &&
                        indication.transport_type == geonet::TransportType::GBC &&
                        management.actionId.originatingStationId == 0x05060708 && management.actionId.sequenceNumber == 0 &&
                        management.eventPosition.latitude == 413900000 && management.eventPosition.longitude == 21700000,
                        "INET DENM delivery fields differ");
                const auto& area = boost::get<geonet::Area>(indication.destination);
                require(boost::get<geonet::Circle>(area.shape).r == 100.0 * units::si::meters, "INET circle radius differs");
            }
        }
        ++delivered;
    }
};

template<typename Header>
std::unique_ptr<geonet::DownPacket> packet(const Header& header, const ByteBuffer& payload)
{
    std::ostringstream stream(std::ios::binary);
    OutputArchive archive(stream);
    btp::serialize(archive, header);
    const auto bytes = stream.str();
    auto packet = std::make_unique<geonet::DownPacket>();
    packet->layer(OsiLayer::Transport) = ByteBuffer(bytes.begin(), bytes.end());
    packet->layer(OsiLayer::Session) = ByteBuffer(payload);
    return packet;
}

void emitFrames(geonet::Router& router, Wire& wire, const fs::path& directory)
{
    auto camBytes = read(directory / "cam.uper");
    auto denmBytes = read(directory / "denm.uper");
    asn1::r2::Cam cam;
    asn1::r2::Denm denm;
    require(cam.decode(camBytes) && cam.encode() == camBytes, "Vanetza disagrees with the ETSI CAM bytes");
    require(denm.decode(denmBytes) && denm.encode() == denmBytes, "Vanetza disagrees with the ETSI DENM bytes");
    asn1::r2::Cam vehicle;
    const auto vehicleBytes = read(directory / "cam-vehicle.uper");
    require(vehicle.decode(vehicleBytes) && vehicle.encode() == vehicleBytes, "Vanetza disagrees with the ETSI vehicle CAM bytes");
    auto& containers = asn1::allocate_optional(vehicle->cam.camParameters.extensionContainers);
    auto entry = asn1::allocate<Vanetza_ITS2_WrappedExtensionContainer_t>();
    entry->containerId = 3;
    entry->containerData.present = Vanetza_ITS2_WrappedExtensionContainer__containerData_PR_VeryLowFrequencyContainer;
    require(ASN_SEQUENCE_ADD(&containers.list, entry) == 0, "Failed to add a CAM extension container");
    write(directory / "peer-cam-vlf.uper", vehicle.encode());

    geonet::ShbDataRequest shb(router.get_mib());
    shb.maximum_lifetime.set(geonet::Lifetime::Base::One_Second, 1);
    shb.traffic_class.tc_id(2);
    auto a = btp::HeaderA {host_cast(uint16_t(4001)), host_cast(uint16_t(4321))};
    shb.upper_protocol = geonet::UpperProtocol::BTP_A;
    require(router.request(shb, packet(a, ByteBuffer{1, 2, 3})).accepted(), "Vanetza BTP-A request rejected");
    write(directory / "peer-btp-a.bin", wire.pdu);

    auto b = btp::HeaderB {host_cast(uint16_t(2001)), host_cast(uint16_t(0x1234))};
    shb.upper_protocol = geonet::UpperProtocol::BTP_B;
    require(router.request(shb, packet(b, camBytes)).accepted(), "Vanetza CAM request rejected");
    write(directory / "peer-cam.bin", wire.pdu);

    geonet::GbcDataRequest gbc(router.get_mib());
    gbc.upper_protocol = geonet::UpperProtocol::BTP_B;
    gbc.maximum_lifetime.set(geonet::Lifetime::Base::One_Second, 1);
    gbc.traffic_class.tc_id(0);
    geonet::Circle circle;
    circle.r = 100.0 * units::si::meters;
    gbc.destination.shape = circle;
    gbc.destination.position = {41.39 * units::degree, 2.17 * units::degree};
    gbc.destination.angle = units::Angle{};
    b = {host_cast(uint16_t(2002)), host_cast(uint16_t(0x4567))};
    require(router.request(gbc, packet(b, denmBytes)).accepted(), "Vanetza DENM request rejected");
    write(directory / "peer-denm.bin", wire.pdu);
}

void receiveFrames(geonet::Router& router, const fs::path& directory)
{
    Facilities facilities;
    router.set_transport_handler(geonet::UpperProtocol::BTP_A, &facilities);
    router.set_transport_handler(geonet::UpperProtocol::BTP_B, &facilities);
    for (const auto& name : {"inet-btp-a.bin", "inet-cam.bin", "inet-denm.bin"}) {
        auto bytes = read(directory / name);
        if (std::string(name) != "inet-denm.bin") {
            require(bytes.size() > 40 && bytes[36] == 153 && bytes[37] == 0 && bytes[38] == 1 && bytes[39] == 0,
                    "INET SHB CBR or EIRP bytes differ");
        }
        router.indicate(std::make_unique<geonet::UpPacket>(CohesivePacket(bytes, OsiLayer::Network)),
                inetAddress, cBroadcastMacAddress);
    }
    require(facilities.delivered == 3, "Vanetza did not deliver all INET PDUs");
}

}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    const std::string operation = argv[1];
    if (operation != "emit" && operation != "receive")
        return 2;
    const bool emit = operation == "emit";
    ManualRuntime runtime(epoch + std::chrono::milliseconds(emit ? 0 : 800));
    geonet::ManagementInformationBase mib;
    mib.itsGnSecurity = false;
    mib.vanetzaDisableBeaconing = true;
    Wire wire;
    Congestion congestion;
    geonet::Router router(runtime, mib);
    geonet::Address address;
    address.mid(peerAddress);
    address.station_type(geonet::StationType::RSU);
    router.set_address(address);
    PositionFix position;
    position.timestamp = runtime.now();
    position.latitude = 41.39 * units::degree;
    position.longitude = 2.17 * units::degree;
    position.confidence.semi_major = 1.0 * units::si::meters;
    position.confidence.semi_minor = 1.0 * units::si::meters;
    router.update_position(position);
    router.set_access_interface(&wire);
    router.set_dcc_field_generator(&congestion);
    if (emit)
        emitFrames(router, wire, argv[2]);
    else
        receiveFrames(router, argv[2]);
    std::cout << "Vanetza " << argv[1] << " verified BTP-A, CAM SHB, and DENM GBC\n";
}
