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
messages["CAM-vehicle"] = {
    "header": {"protocolVersion": 2, "messageId": 2, "stationId": 0xffffffff},
    "cam": {
        "generationDeltaTime": 65535,
        "camParameters": {
            "basicContainer": {
                "stationType": 5,
                "referencePosition": {
                    "latitude": -900000000,
                    "longitude": 1800000000,
                    "altitude": {"altitudeValue": -100000, "altitudeConfidence": "unavailable"},
                    "positionConfidenceEllipse": {
                        "semiMajorAxisLength": 4095,
                        "semiMinorAxisLength": 4095,
                        "semiMajorAxisOrientation": 3601,
                    },
                },
            },
            "highFrequencyContainer": ("basicVehicleContainerHighFrequency", {
                "heading": {"headingValue": 0, "headingConfidence": 127},
                "speed": {"speedValue": 16382, "speedConfidence": 127},
                "driveDirection": "forward",
                "vehicleLength": {"vehicleLengthValue": 1023, "vehicleLengthConfidenceIndication": "noTrailerPresent"},
                "vehicleWidth": 62,
                "longitudinalAcceleration": {"value": 161, "confidence": 102},
                "curvature": {"curvatureValue": 1023, "curvatureConfidence": "unavailable"},
                "curvatureCalculationMode": "unavailable",
                "yawRate": {"yawRateValue": 32767, "yawRateConfidence": "unavailable"},
            }),
            "lowFrequencyContainer": ("basicVehicleContainerLowFrequency", {
                "vehicleRole": "default",
                "exteriorLights": (b"\x00", 8),
                "pathHistory": [],
            }),
        },
    },
}
messages["DENM-brake"] = {
    "header": messages["DENM"]["header"],
    "denm": {
        **messages["DENM"]["denm"],
        "management": {**messages["DENM"]["denm"]["management"], "stationType": 5},
        "situation": {
            "informationQuality": 7,
            "eventType": {"ccAndScc": ("dangerousSituation99", 1)},
        },
    },
}
messages["DENM-cancellation"] = {
    "header": messages["DENM"]["header"],
    "denm": {"management": {
        **messages["DENM"]["denm"]["management"],
        "referenceTime": its_time + 200,
        "termination": "isCancellation",
    }},
}
result = {
    "encoder": f"asn1tools {asn1tools.__version__}",
    "schemaSha256": {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in schemas},
    "messages": {},
}
for name, fields in messages.items():
    pdu_type = name.split("-")[0]
    encoded = codec.encode(pdu_type, fields, check_constraints=True)
    if codec.decode(pdu_type, encoded, check_constraints=True) != fields:
        raise ValueError(f"{name} did not round-trip")
    (destination / f"{name.lower()}.uper").write_bytes(encoded)
    result["messages"][name] = {"fields": fields, "uper": encoded.hex()}
print(json.dumps(result, indent=2, default=lambda value: value.hex()))
