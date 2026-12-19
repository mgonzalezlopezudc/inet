# Time-varying signals across CAN, LIN, FlexRay and Ethernet

The [dynamic check](check_dynamic.py) sends three physical samples through
three networks. They share the same field names and values. The CAN message
uses eight bytes, while the LIN cluster splits the fields between two
publishers. The gateway preserves the eight CAN bytes on FlexRay and Ethernet.

## Reproduce the checks

Enable the `CanExamples`, `Lin` and `AutomotiveGateway` features and build
INET with debug logging. Load the OMNeT++ and INET environments and run
these commands from the repository root.

```sh
PYTHONPATH=python python3 -m unittest inet.automotive.test_dbc inet.automotive.test_runtime -v
PYTHONPATH=python python3 examples/automotive/signals/check_dynamic.py --debug
```

All simulations use run 0 and seed set 0. The checker creates a temporary
directory for the LIN schedule, CAN capture and OMNeT++ results. It reads
the receiver logs at INFO level and fails on a missing, extra or changed
record. The simulation tests need the built library. The Python tests can
run independently.

## 1. Describe the data

Both [gateway.dbc](gateway.dbc) and [body.ldf](body.ldf) become
[`Message` and `Signal` objects](../../../python/inet/automotive/dbc.py).
Each signal defines the bit positions in increasing order of significance,
its signedness, scale and offset. A physical value equals the raw integer
times the scale plus the offset. The fixtures use these boundary cases
to expose sign, scaling and bit-order errors. The values are synthetic.

| Counter | Speed (km/h) | Temperature (°C) | Status | CAN 0x100 | LIN 0x12 | LIN 0x23 |
|---:|---:|---:|---:|---|---|---|
| 1 | 123.4 | −42 | 0xabc | `01 d2 04 fe ab c0 00 00` | `d2 04` | `7e bc fa 01` |
| 2 | 0 | 87 | 0xfff | `02 00 00 7f ff f0 00 00` | `00 00` | `ff ff ff 02` |
| 3 | 6553.5 | −168 | 1 | `03 ff ff 80 00 10 00 00` | `ff ff` | `00 01 f0 03` |

For the first sample, −42 °C becomes signed −2 (`fe`) on CAN with an offset
of −40. LIN uses an unsigned field with offset −168, so it sends 126
(`7e`). The 12-bit status crosses a byte boundary in Motorola order on CAN
and in little-endian order on LIN. CAN leaves unused bits zero. In the LIN
State frame, bits 20–23 are unassigned. The encoder sets them to recessive
ones as required by [LIN 2.2A §2.3.3](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=33).
This makes the third byte `fa` for the first sample and `f0` for the initial
State payload `80 00 f0 00`.

## 2. Generate parameters and sample during simulation

```mermaid
flowchart TB
    S["Three physical samples<br/>20 ms apart"]
    S --> D["DBC layout and timed values"]
    S --> L["LDF schedule and timed response bytes"]
    D --> C["CAN run<br/>pack at each release"]
    D --> G["Gateway run<br/>pack at each release"]
    L --> B["LIN run<br/>select response at header reception"]
    C --> R["Body ECU<br/>runtime decode and SocketCAN capture"]
    G --> F["FlexRay peer<br/>slot 3 on channel A"]
    G --> E["Ethernet socket<br/>eight data bytes"]
    B --> M["Monitor<br/>Motion + State"]
    R --> V["Compare bytes to fixed vectors<br/>and decoded fields to source"]
    F --> V
    E --> V
    M --> V
```

This snippet creates parameter expressions for a CAN sender, a LIN master
and the door publisher. Use the same imports and working directory as the
checker. Supply the returned expressions to the respective modules in an
INI file or as OMNeT++ command-line overrides.

```python
from pathlib import Path
from inet.automotive import dbc, ldf, runtime

root = Path("examples/automotive/signals")
drive = dbc.parse((root / "gateway.dbc").read_text())[256]
sample = dict(Counter=1, Speed=123.4, Temperature=-42, Status=0xabc)
sender = runtime.can_parameters(drive, [(1, sample), (21, dict(sample, Speed=0))])
receiver = runtime.can_parameters(drive)
cluster = ldf.parse((root / "body.ldf").read_text())
schedule_xml = cluster.schedule_xml()
door = cluster.publisher_parameters("Motion", [(0, {"Speed": 123.4}), (20, {"Speed": 0})])
```

**CAN.** Set both application types to `inet.applications.canapp.CanSignalApp`.
The sender samples the newest complete map at or before each release time.
The sample timestamps above are absolute simulation times in milliseconds.
Changing the mutable `signalValues` map overrides the timed data until the
map is cleared. Arbitration and retransmission use the packed bytes.
A receiver with `sendCount = 0` decodes matching data frames and emits one
double signal per field, such as `signalReceivedSpeed`.

**LIN.** Write `schedule_xml` to a file, load it with `xmldoc()` in the
master's `schedule` parameter and set its bitrate to `cluster.bitrate` in
bits per second. The first schedule, `Display`, polls Motion every 20 ms
and State 8 ms later. The alternative `Poll` requests only Motion. The
importer precomputes each publisher's initial bytes and `dataUpdates`.
The publisher selects the latest response on receipt of its header.
Pairing the two frames reconstructs a sample here because the source holds
both values for 20 ms. Separate LIN frames do not guarantee atomic updates.

## 3. Verify the received data

| Run | Simulation time | Checks at the receiver |
|---|---:|---|
| [CAN](omnetpp.ini) | 60 ms | Six captured frames starting from releases at 1 ms, 24 decoded field values |
| [LIN](../lin/omnetpp.ini) | 60 ms | Three Motion and three State frames, reconstructed into three complete samples |
| [Gateway](../gateway/omnetpp.ini) | 120 ms | Six Ethernet payloads and twelve FlexRay slot payloads, with all four fields checked in each |

The gateway source starts at 60 ms and releases every 10 ms. The Ethernet
socket gets two copies of each sample. The FlexRay controller repeats its
latest value every 5 ms, giving the peer four copies of each sample. The
checker decodes the first eight bytes at each output, excluding link
padding. These counts apply to this schedule and observation window.
An initial run starting at 50 ms yielded eleven FlexRay observations because
the peer first reported slot 3 at 57.14605 ms. Moving the first release to
60 ms avoids mixing cluster startup with the steady-state comparison.

Three additional CAN runs exercise the mutable map and failure paths.
A map override of −39.9 °C with scale 0.1 and offset −40 must produce raw
byte `01`. This case exposed a rounding error when the encoder compared
raw values after subtracting the offset. It now checks the reconstructed
physical value. The other runs require an error for a missing first sample
and for a speed that would require a fractional raw value. A failed
release must leave no packet allocated.

## Supported inputs

- The [DBC subset](README.md#encode-your-own-sample) supports integer
  signals. Runtime CAN fields are 1–32 bits in Classical CAN payloads of
  1–8 bytes. DBC unit labels and declared physical limits are descriptive.
  Python validates exact representability against the raw integer range.
  The C++ encoder allows double-precision rounding error when reconstructing
  a physical value and rejects ambiguous steps.
- The [LDF importer](../../../python/inet/automotive/ldf.py) reads a bounded
  extract in the section order shown in `body.ldf`. It supports LIN 2.2
  node names and timing, unsigned scalar signals of 1–16 bits, initial
  values, unconditional frames 0–59 with 1–8 bytes, named schedules and
  optional full-range linear encodings. It checks slot duration against
  the time base, jitter and maximum frame time. See
  [LIN 2.2A §§2.2 and 2.4](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=26)
  and the [LDF grammar in §9.2](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=177).
- Unsupported LDF sections fail explicitly, including node attributes,
  diagnostics, byte arrays, sporadic and event-triggered frame definitions.
  The example binds one response per publisher to the existing LIN network.
  The importer does not construct network topology or model master jitter.
