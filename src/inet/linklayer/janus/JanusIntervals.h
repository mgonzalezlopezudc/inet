// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSINTERVALS_H
#define __INET_JANUSINTERVALS_H

#include <optional>

#include "inet/linklayer/janus/JanusHeader_m.h"

namespace inet::janus {

/**
 * @ingroup maritime_janus
 *
 * Relates the encoded interval index to its duration and distinguishes repetition from reservation.
 */
struct JanusSchedule
{
    bool repeat;
    uint8_t index;
    simtime_t interval;
};

/**
 * @ingroup maritime_janus
 *
 * Return no value when the schedule flag is clear. Otherwise select the reservation or repetition
 * table using the encoded flag and index.
 */
INET_API std::optional<JanusSchedule> decodeJanusSchedule(const JanusHeader& header);

} // namespace inet::janus

#endif
