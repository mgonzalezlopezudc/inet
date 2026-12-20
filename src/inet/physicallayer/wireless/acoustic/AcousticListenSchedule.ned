// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.common.SimpleModule;

// Issues timed receive and sleep commands to a dedicated acoustic receiver.
// The radio owns switching delays and any interruption of reception.
// Use a radio initially in sleep mode without another mode controller.
simple AcousticListenSchedule extends SimpleModule
{
    parameters:
        string radioModule; // Path of the controlled radio.
        string windows; // Increasing wake and sleep command pairs with time units, e.g. "1s 2s 6s 7s". Empty keeps the radio asleep.
        @class(AcousticListenSchedule);
        @display("i=maritime/duty_cycle");
}
