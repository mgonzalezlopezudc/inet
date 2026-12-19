//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SOMEIPMESSAGE_H
#define __INET_SOMEIPMESSAGE_H

#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"

namespace inet::someip {

/**
 * Wire codec for the application's four supported message shapes.
 * The decoder rejects other sizes before reading each fixed-size section.
 */
struct SomeIpMessage
{
    enum Kind { FIND, OFFER, REQUEST, RESPONSE };

    Kind kind = FIND;
    uint16_t service = 0;
    uint16_t instance = 0;
    uint16_t method = 0;
    uint16_t client = 0;
    uint16_t session = 0;
    uint32_t argument = 0;
    uint32_t ttl = 0;
    Ipv4Address endpoint;
    uint16_t port = 0;
    bool reboot = true;

    std::vector<uint8_t> encode() const
    {
        MemoryOutputStream out;
        bool discovery = kind == FIND || kind == OFFER;
        bool offer = kind == OFFER;
        // AUTOSAR FO R22-11 SOME/IP 4.1.2. Length starts at Request ID.
        out.writeUint16Be(discovery ? 0xFFFF : service);
        out.writeUint16Be(discovery ? 0x8100 : method);
        out.writeUint32Be(discovery ? (offer ? 48 : 36) : 12);
        out.writeUint16Be(discovery ? 0 : client);
        out.writeUint16Be(session);
        out.writeUint8(1);
        out.writeUint8(1);
        out.writeUint8(discovery ? 0x02 : (kind == RESPONSE ? 0x80 : 0));
        out.writeUint8(0);
        if (!discovery)
            out.writeUint32Be(argument);
        else {
            // AUTOSAR FO R21-11 SOME/IP-SD 4.1.2.2–5. One exact service
            // entry, version 1.0, with one endpoint option on offers only.
            out.writeUint8(reboot ? 0xC0 : 0x40);
            out.writeUint24Be(0);
            out.writeUint32Be(16);
            out.writeUint8(offer ? 1 : 0);
            out.writeUint16Be(0);
            out.writeUint8(offer ? 0x10 : 0);
            out.writeUint16Be(service);
            out.writeUint16Be(instance);
            out.writeUint8(1);
            out.writeUint24Be(ttl);
            out.writeUint32Be(0);
            out.writeUint32Be(offer ? 12 : 0);
            if (offer) {
                // PRS_SOMEIPSD_00307, IPv4 Endpoint Option for UDP.
                out.writeUint16Be(9);
                out.writeUint8(4);
                out.writeUint8(0);
                out.writeIpv4Address(endpoint);
                out.writeUint8(0);
                out.writeUint8(17);
                out.writeUint16Be(port);
            }
        }
        return out.getData();
    }

    bool decode(const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() != 20 && bytes.size() != 44 && bytes.size() != 56)
            return false;
        MemoryInputStream in(bytes);
        service = in.readUint16Be();
        method = in.readUint16Be();
        if (in.readUint32Be() != bytes.size() - 8)
            return false;
        client = in.readUint16Be();
        session = in.readUint16Be();
        if (session == 0 || in.readUint8() != 1 || in.readUint8() != 1)
            return false;
        auto type = in.readUint8();
        if (in.readUint8() != 0)
            return false;
        if (bytes.size() == 20) {
            if (type != 0 && type != 0x80)
                return false;
            kind = type == 0 ? REQUEST : RESPONSE;
            argument = in.readUint32Be();
            return true;
        }
        if (type != 2 || service != 0xFFFF || method != 0x8100 || client != 0)
            return false;
        bool offer = bytes.size() == 56;
        kind = offer ? OFFER : FIND;
        reboot = (in.readUint8() & 0x80) != 0;
        if (in.readUint24Be() != 0 || in.readUint32Be() != 16 || in.readUint8() != (offer ? 1 : 0) ||
            in.readUint16Be() != 0 || in.readUint8() != (offer ? 0x10 : 0))
            return false;
        service = in.readUint16Be();
        instance = in.readUint16Be();
        if (in.readUint8() != 1)
            return false;
        ttl = in.readUint24Be();
        if (ttl == 0 || ttl == 0xFFFFFF || in.readUint32Be() != 0 || in.readUint32Be() != (offer ? 12 : 0))
            return false;
        if (!offer)
            return true;
        if (in.readUint16Be() != 9 || in.readUint8() != 4 || in.readUint8() != 0)
            return false;
        endpoint = in.readIpv4Address();
        if (in.readUint8() != 0 || in.readUint8() != 17)
            return false;
        port = in.readUint16Be();
        return port != 0;
    }
};

} // namespace inet::someip

#endif
