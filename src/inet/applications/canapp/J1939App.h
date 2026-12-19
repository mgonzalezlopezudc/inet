// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_J1939APP_H
#define __INET_J1939APP_H

#include "inet/applications/canapp/CanApp.h"

namespace inet {
namespace can {

class INET_API J1939App : public CanApp
{
  protected:
    virtual void initialize(int stage) override;
};

} // namespace can
} // namespace inet
#endif
