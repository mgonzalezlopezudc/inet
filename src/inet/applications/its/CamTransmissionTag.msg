//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;
import inet.common.geometry.Geometry;

namespace inet;

//
// Internal tag recording the quantized kinematics encoded in an outgoing CAM.
//
// Attached by ~CamService when generating a ~CamPacket so the radio
// `transmissionStarted` listener can update the motion-triggering reference
// state only when the CAM actually begins PHY transmission.
//
// @see ~CamService, ~CamPacket
//
class CamTransmissionTag extends TagBase
{
    Coord position; // Scene position in meters reconstructed from the encoded CAM reference position.
    double heading; // Quantized heading clockwise from true north in degrees encoded in the CAM.
    double speed; // Quantized horizontal ground speed in m/s encoded in the CAM.
}
