// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSPERRADIO_H
#define __INET_JANUSPERRADIO_H

#include "inet/physicallayer/wireless/acousticper/AcousticPerRadio.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_janus
 *
 * Pairs baseline JANUS timing with whole-packet error decisions on a dedicated acoustic medium.
 */
class INET_API JanusPerRadio : public AcousticPerRadio
{
  protected:
    virtual bool hasCompatiblePerComponents() const override;
    virtual void encapsulate(Packet *packet) const override;
    virtual void decapsulate(Packet *packet) const override;
};

} // namespace inet::physicallayer

#endif
