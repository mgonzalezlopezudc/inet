// SPDX-License-Identifier: LGPL-3.0-or-later

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

#include "vanetza/asn1/cam.hpp"
#include "vanetza/asn1/denm.hpp"
#include "vanetza/btp/header.hpp"
#include "vanetza/geonet/basic_header.hpp"
#include "vanetza/geonet/common_header.hpp"
#include "vanetza/geonet/shb_header.hpp"

using namespace vanetza;

ByteBuffer read(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot read " + path);
    return ByteBuffer(std::istreambuf_iterator<char>(input), {});
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    const std::string directory = argv[1];
    auto camBytes = read(directory + "/cam.uper");
    auto denmBytes = read(directory + "/denm.uper");
    asn1::r2::Cam cam;
    asn1::r2::Denm denm;
    if (!cam.decode(camBytes) || cam.encode() != camBytes || !denm.decode(denmBytes) || denm.encode() != denmBytes)
        throw std::runtime_error("Vanetza did not round-trip the ETSI UPER vectors");
    const auto& camPosition = cam->cam.camParameters.basicContainer.referencePosition;
    const auto& management = denm->denm.management;
    if (cam->header.stationId != 0x01020304 || camPosition.latitude != 413900000 ||
        camPosition.longitude != 21700000 || management.eventPosition.latitude != 413900000 ||
        management.eventPosition.longitude != 21700000 || management.actionId.sequenceNumber != 17 ||
        management.actionId.originatingStationId != 0x01020304)
        throw std::runtime_error("Vanetza decoded unexpected facilities contents");

    geonet::BasicHeader basic(geonet::MIB{});
    basic.next_header = geonet::NextHeaderBasic::Common;
    basic.lifetime.set(geonet::Lifetime::Base::One_Second, 1);
    basic.hop_limit = 1;
    geonet::CommonHeader common;
    common.next_header = geonet::NextHeaderCommon::BTP_B;
    common.header_type = geonet::HeaderType::TSB_Single_Hop;
    common.traffic_class.tc_id(2);
    common.payload = btp::HeaderB::length_bytes + camBytes.size();
    common.maximum_hop_limit = 1;
    geonet::ShbHeader shb;
    auto& position = shb.source_position;
    position.gn_addr.mid(MacAddress{0x02, 0x00, 0x00, 0x00, 0x00, 0x01});
    position.gn_addr.station_type(geonet::StationType::RSU);
    position.position_accuracy_indicator = true;
    position.latitude = geonet::geo_angle_i32t::from_value(413900000);
    position.longitude = geonet::geo_angle_i32t::from_value(21700000);
    position.timestamp = geonet::Timestamp(geonet::Timestamp::time_type::from_value(710000001234ULL % (1ULL << 32)));
    btp::HeaderB btpHeader{host_cast(uint16_t(2001)), host_cast(uint16_t(0x1234))};
    std::ofstream output(directory + "/cam-shb.bin", std::ios::binary);
    OutputArchive archive(output);
    geonet::serialize(std::as_const(basic), archive);
    geonet::serialize(std::as_const(common), archive);
    geonet::serialize(std::as_const(shb), archive);
    btp::serialize(archive, btpHeader);
    output.write(reinterpret_cast<const char *>(camBytes.data()), camBytes.size());
    if (!output)
        throw std::runtime_error("Cannot write SHB fixture");
    std::cout << "Vanetza Release 2 CAM and DENM round-tripped the reference bytes\n";
}
