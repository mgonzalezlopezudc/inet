//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;

namespace inet::isotp;

enum IsoTpResult
{
    ISOTP_N_OK           = 0;
    ISOTP_N_TIMEOUT_A    = 1;
    ISOTP_N_TIMEOUT_BS   = 2;
    ISOTP_N_TIMEOUT_CR   = 3;
    ISOTP_N_WRONG_SN     = 4;
    ISOTP_N_INVALID_FS   = 5;
    ISOTP_N_WFT_OVRN     = 6;
    ISOTP_N_BUFFER_OVFLW = 7;
};

class IsoTpReq extends TagBase
{
    uint32_t txCanId = 0;
    uint32_t rxCanId = 0;
    bool extendedAddressing = false;
    uint8_t targetAddress = 0;
    bool functional = false;
}

class IsoTpInd extends TagBase
{
    uint32_t rxCanId = 0;
    bool extendedAddressing = false;
    uint8_t targetAddress = 0;
}

class IsoTpErrorInd extends TagBase
{
    IsoTpResult result = ISOTP_N_OK;
    uint32_t canId = 0;
}
