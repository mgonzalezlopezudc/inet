// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/canapp/J1939App.h"

namespace inet {
namespace can {

Define_Module(J1939App);

void J1939App::initialize(int stage)
{
    CanApp::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        int priority = par("priority");
        int pgn = par("pgn");
        int source = par("sourceAddress");
        int destination = par("destinationAddress");
        if (priority < 0 || priority > 7 || pgn < 0 || pgn > 0x3ffff ||
            source < 0 || source > 255 || destination < 0 || destination > 255 ||
            frameFormat != CAN_CEFF || useIsoTp || payloadLength < 0 || payloadLength > 8 || rtr || brs)
            throw cRuntimeError("Invalid J1939 single-frame parameters");
        int format = (pgn >> 8) & 0xff;
        if (format < 240 && (pgn & 0xff) != 0)
            throw cRuntimeError("J1939 PDU1 PGN must have a zero low byte");
        if (format >= 240 && destination != 255)
            throw cRuntimeError("J1939 PDU2 does not have a destination address");
        canId = (priority << 26) | (pgn << 8) | source;
        if (format < 240)
            canId |= destination << 8;
        EV_INFO << "J1939 CAN identifier " << canId << endl;
    }
}

} // namespace can
} // namespace inet
