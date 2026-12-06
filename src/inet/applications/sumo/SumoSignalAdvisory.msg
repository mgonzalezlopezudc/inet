//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.base.ApplicationPacket;

namespace inet;

class SumoSignalAdvisory extends ApplicationPacket
{
    string controllerId;
    string state;
    simtime_t sampleTime;
    simtime_t nextSwitch;
}
