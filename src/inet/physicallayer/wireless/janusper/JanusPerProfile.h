// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSPERPROFILE_H
#define __INET_JANUSPERPROFILE_H

#include "inet/physicallayer/wireless/acousticper/AcousticPerProfile.h"
#include "inet/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_janus
 *
 * Require a phased 64-bit baseline profile with matching center frequency, bandwidth and burst
 * timing.
 */
inline void validateJanusPerProfile(const AcousticPerProfile& profile, Hz centerFrequency, Hz bandwidth)
{
    if (!profile.phasedTiming || profile.payloadBits != 64 || profile.frameBits != 64 ||
        profile.centerFrequencyHz != centerFrequency.get() || profile.bandwidthHz != bandwidth.get() ||
        profile.preambleDuration != janus::janusChipDuration(bandwidth, janus::preambleChips) ||
        profile.headerDuration != SIMTIME_ZERO ||
        profile.dataDuration != janus::janusChipDuration(bandwidth, janus::encodedDataChips))
        throw cRuntimeError("Acoustic PER profile does not match the JANUS baseline frame, band or timing");
}

} // namespace inet::physicallayer

#endif
