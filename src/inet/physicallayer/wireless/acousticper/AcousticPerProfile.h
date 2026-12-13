// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERPROFILE_H
#define __INET_ACOUSTICPERPROFILE_H

#include <string>
#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Describes the exact band, frame size and timing for which an acoustic packet error table applies.
 */
struct INET_API AcousticPerProfile
{
    std::string profileId;
    std::string statistic;
    double centerFrequencyHz = 0;
    double bandwidthHz = 0;
    double bitrate = 0;
    int payloadBits = 0;
    int frameBits = 0;
    bool phasedTiming = false;
    simtime_t preambleDuration;
    simtime_t headerDuration;
    simtime_t dataDuration;

    explicit AcousticPerProfile(const char *fileName);
};

} // namespace inet::physicallayer

#endif
