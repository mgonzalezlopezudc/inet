// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/MobileAcousticMobility.h"

#include <filesystem>

#include "inet/common/ModuleAccess.h"

namespace inet::physicallayer {

Define_Module(MobileAcousticMobility);

void MobileAcousticMobility::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        channelData = getModuleFromPar<AcousticChannelData>(par("channelDataModule"), this);
        endpointId = par("endpointId").stdstringValue();
        track = &channelData->requireMobileTrack(endpointId.c_str());
        const auto filename = getEnvir()->getConfig()->substituteVariables(par("traceFile"));
        std::error_code error;
        const auto supplied = std::filesystem::canonical(filename, error);
        if (error || supplied != std::filesystem::path(track->path))
            throw cRuntimeError("Mobile endpoint '%s' traceFile must match its validated dataset track", endpointId.c_str());
        if (!par("is3D").boolValue() || par("nodeId").intValue() != 0)
            throw cRuntimeError("Mobile acoustic replay requires a single 3D BonnMotion line with nodeId=0");

        // The channel dataset owns the hashed line throughout the simulation.
        // Avoid the ordinary BonnMotion filename cache and its permissive parser.
        lines = &track->playback;
        is3D = true;
        currentLine = 0;
        computeMaxSpeed();
        WATCH(currentLine);
        WATCH(maxSpeed);
    }
    LineSegmentsMobilityBase::initialize(stage);
}

void MobileAcousticMobility::move()
{
    const auto now = simTime();
    if (stationary || now == nextChange) {
        BonnMotionMobility::move();
        return;
    }

    // Recompute from the declared segment. Getter and update cadence must
    // have no effect, including when the configured position tolerance is zero.
    ASSERT(now < nextChange);
    lastPosition = track->positionAt(now);
    raiseErrorIfOutside();
}

} // namespace inet::physicallayer
