# SPDX-License-Identifier: LGPL-3.0-or-later

"""Encode small Release 2 facilities PDUs using the independent ETSI ASN.1 schemas."""

import hashlib
import json
import sys
from pathlib import Path

import asn1tools


standards = Path(sys.argv[1])
destination = Path(sys.argv[2])
schemas = [
    standards / "CAM-PDU-Descriptions-v2.3.1.asn",
    standards / "DENM-PDU-Descriptions-v2.3.1.asn",
    standards / "ETSI-ITS-CDD-v2.4.1.asn",
]
codec = asn1tools.compile_files([str(path) for path in schemas], "uper")
position = {
    "latitude": 413900000,
    "longitude": 21700000,
    "altitude": {"altitudeValue": 2500, "altitudeConfidence": "alt-001-00"},
}
cam_position = {
    **position,
    "positionConfidenceEllipse": {
        "semiMajorAxisLength": 100,
        "semiMinorAxisLength": 50,
        "semiMajorAxisOrientation": 900,
    },
}
denm_position = {
    **position,
    "positionConfidenceEllipse": {
        "semiMajorConfidence": 100,
        "semiMinorConfidence": 50,
        "semiMajorOrientation": 900,
    },
}
station_id = 0x01020304
its_time = 710000001234
messages = {
    "CAM": {
        "header": {"protocolVersion": 2, "messageId": 2, "stationId": station_id},
        "cam": {
            "generationDeltaTime": its_time % 65536,
            "camParameters": {
                "basicContainer": {"stationType": 15, "referencePosition": cam_position},
                "highFrequencyContainer": ("rsuContainerHighFrequency", {}),
            },
        },
    },
    "DENM": {
        "header": {"protocolVersion": 2, "messageId": 1, "stationId": station_id},
        "denm": {
            "management": {
                "actionId": {"originatingStationId": station_id, "sequenceNumber": 17},
                "detectionTime": its_time,
                "referenceTime": its_time + 100,
                "eventPosition": denm_position,
                "validityDuration": 30,
                "stationType": 15,
            },
            "situation": {
                "informationQuality": 7,
                "eventType": {"ccAndScc": ("stationaryVehicle94", 2)},
            },
            "location": {
                "detectionZonesToEventPosition": [[{
                    "pathPosition": {"deltaLatitude": -410, "deltaLongitude": 17, "deltaAltitude": 0}
                }]],
            },
        },
    },
}
result = {
    "encoder": f"asn1tools {asn1tools.__version__}",
    "schemaSha256": {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in schemas},
    "messages": {},
}
for name, fields in messages.items():
    encoded = codec.encode(name, fields, check_constraints=True)
    if codec.decode(name, encoded, check_constraints=True) != fields:
        raise ValueError(f"{name} did not round-trip")
    (destination / f"{name.lower()}.uper").write_bytes(encoded)
    result["messages"][name] = {"fields": fields, "uper": encoded.hex()}
print(json.dumps(result, indent=2))
