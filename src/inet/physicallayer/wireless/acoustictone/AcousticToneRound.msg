// SPDX-License-Identifier: LGPL-3.0-or-later

namespace inet::physicallayer;

enum AcousticToneRoundOutcome
{
    ACOUSTIC_TONE_QUIET = 0;
    ACOUSTIC_TONE_BUSY = 1;
    ACOUSTIC_TONE_INCOMPLETE = 2;
}

message AcousticToneRoundRequest
{
    bool transmitTone = true;
}

message AcousticToneRoundResult
{
    AcousticToneRoundOutcome outcome;
    simtime_t startTime;
    int contenderCount = 0;
}
