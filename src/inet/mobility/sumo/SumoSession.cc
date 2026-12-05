//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

std::atomic<SumoSession *> SumoSession::activeSession{nullptr};

void SumoSession::claimSession()
{
    SumoSession *expected = nullptr;
    if (!activeSession.compare_exchange_strong(expected, this))
        throw cRuntimeError("Only one SUMO session can be active in an OMNeT++ process");
}

void SumoSession::releaseSession() noexcept
{
    SumoSession *expected = this;
    activeSession.compare_exchange_strong(expected, nullptr);
}

} // namespace inet
