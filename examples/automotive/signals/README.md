# Send automotive signals

Use the [time-varying signal example](dynamic.md) to compare physical
samples across CAN, LIN, FlexRay and Ethernet. It imports a DBC message and
a LIN description file (LDF), then checks payloads observed at the receivers.

## Send a fixed DBC sample over Classical CAN

The powertrain ECU publishes one sample to the body and diagnostic ECUs.
The check encodes signal values with the [DBC fixture](vehicle.dbc),
passes the bytes to `CanDataApp` and decodes the SocketCAN capture at the
body ECU. It also checks that the receiving `CanApp` accepted one packet.

```mermaid
flowchart LR
    V["Speed, temperature<br/>and status"] --> E["Python DBC encoder"]
    E -->|"payloadBytes"| P["Powertrain ECU<br/>CanDataApp"]
    P -->|"CAN ID 0x100"| B["500 kbit/s bus"]
    B --> D["Diagnostic ECU"]
    B --> R["Body ECU"]
    R --> A["CanApp<br/>reception count"]
    R --> C["SocketCAN capture"]
    C --> F["Python DBC decoder"]
    F -->|"compare values"| V
```

Enable `CanExamples`, build INET and load the OMNeT++ and INET environments.
From the repository root, run the two-sample check and the codec tests.

```sh
PYTHONPATH=python python3 examples/automotive/signals/check.py --debug
PYTHONPATH=python python3 -m unittest inet.automotive.test_dbc -v
```

Each check runs the three-ECU [CAN example](../../can/CanBusExample.ned)
for 5 ms, run 0, seed set 0. Transmission starts at 1 ms. The two samples
exercise signed conversion and boundary values. The last four padding
bytes in each fixed-size SocketCAN data area are outside the payload.

| Speed (km/h) | Temperature (°C) | Status | Expected payload (hex) |
|---:|---:|---:|---|
| 123.4 | −42 | 9 | `d2 04 fe 09` |
| 0 | 87 | 15 | `00 00 7f 0f` |

To keep a capture of the first sample, run
`inet --debug -u Cmdenv -c Vehicle -r 0` from this directory. The receiver
writes `results/received.pcap`. The two-sample check uses temporary files.

## Encode your own sample

`python/inet/automotive/dbc.py` reads ordinary integer `BO_` and `SG_`
definitions and converts physical values to and from payload bytes. Set
`PYTHONPATH=python` from the repository root.

```python
from pathlib import Path
from inet.automotive.dbc import parse

messages = parse(Path('examples/automotive/signals/vehicle.dbc').read_text())
vehicle = messages[256]
payload = vehicle.encode({'Speed': 123.4, 'Temperature': -42, 'Status': 9})
assert payload == bytes.fromhex('d204fe09')
assert vehicle.decode(payload)['Speed'] == 123.4
print(vehicle.can_parameters(vehicle.decode(payload)))
```

The codec supports signed and unsigned integers, Intel and Motorola bit
ordering, and linear scaling. Values must be exactly representable and within
the integer signal's range. It rejects overlapping signals, multiplexing and
floating-point signal declarations. Other DBC records, including declared
physical limits and units, are not enforced. Message identifiers are kept as
the integers written in the file, including any DBC extended-frame flag.
For `can_parameters()`, bit 31 selects the 29-bit frame format and is
removed from the CAN identifier. The fixed sender `CanDataApp` accepts up to
eight bytes and reuses the same sample on each transmission. Select
`CanSignalApp` for runtime packing and decoding. See [CAN application profiles](protocol-profiles.md)
for the J1939 identifier and UDS request examples.
