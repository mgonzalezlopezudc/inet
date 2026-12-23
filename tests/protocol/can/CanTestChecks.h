//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CAN_TEST_CHECKS_H
#define __INET_CAN_TEST_CHECKS_H

// Evaluate each expression even when ASSERT is compiled out. Keep the debug
// invariant while making the comparison part of the test verdict in all modes.
#define CAN_CHECK(expression) do { \
    const bool canCheckResult = (expression); \
    ASSERT(canCheckResult); \
    if (!canCheckResult) \
        throw omnetpp::cRuntimeError("CAN test check failed: %s (%s:%d)", #expression, __FILE__, __LINE__); \
} while (false)

#endif
