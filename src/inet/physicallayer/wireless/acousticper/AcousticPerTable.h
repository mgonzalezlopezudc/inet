// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERTABLE_H
#define __INET_ACOUSTICPERTABLE_H

#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

// Linear interpolation in dB. The flag identifies extrapolative endpoint use.
class INET_API AcousticPerTable
{
  private:
    std::vector<std::pair<double, double>> points;

  public:
    explicit AcousticPerTable(const char *fileName);
    std::pair<double, bool> lookup(double linearSnir) const;
};

} // namespace inet::physicallayer

#endif
