// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERLINKQUALITY_H
#define __INET_VDETERLINKQUALITY_H

#include "inet/common/INETDefs.h"

namespace inet::vdes::ter {

/**
 * @ingroup maritime_ter
 *
 * Converts linear mean SNIR samples into quantized symbol quality for link feedback. The model
 * recommends Link ID 17 or 19 and preserves the current mode when no samples are available.
 */
struct INET_API VdeTerLinkQuality
{
    unsigned sum = 0;
    unsigned samples = 0;

    /**
     * Convert a positive linear mean SNIR to symbol quality using the Link ID bandwidth and
     * symbol rate.
     */
    void add(double meanSnir, uint8_t linkId);
    /** Return the rounded mean quality code, or zero before the first sample. */
    uint8_t mean() const;
    uint8_t recommendedLinkId(uint8_t currentLinkId) const;
};

} // namespace inet::vdes::ter

#endif
