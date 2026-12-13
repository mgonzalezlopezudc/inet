// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERTABLE_H
#define __INET_ACOUSTICPERTABLE_H

#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Interpolates packet error probability on a decibel axis. Queries take a linear ratio and report
 * whether the nearest endpoint was used outside the measured range.
 */
class INET_API AcousticPerTable
{
  private:
    std::vector<std::pair<double, double>> points;

  public:
    explicit AcousticPerTable(const char *fileName);
    /**
     * Return the probability and a flag that is true only for out-of-range queries. Pass a
     * nonnegative linear SNIR.
     */
    std::pair<double, bool> lookup(double linearSnir) const;
};

} // namespace inet::physicallayer

#endif
