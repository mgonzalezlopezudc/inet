# Import a FlexRay transmit schedule

The [FIBEX example](passive.fibex.xml) assigns slot 3 to the sender every
cycle and slot 87 to the responder every eighth cycle. The importer resolves
the output ports by ID, checks that key slots 1 and 2 have owners in every
cycle, and writes the four transmit buffers used by the
[passive cluster](../../flexray/README.md).

```mermaid
flowchart LR
    P["ECU output port"] -->|trigger reference| T["Frame triggering"]
    C["Channel"] --> T
    T -->|frame reference| F["Frame length"]
    T --> S["Slot, base cycle and repetition"]
    F --> B["Transmit buffer and header CRC"]
    S --> B
    X["Cluster template<br/>geometry and key slots"] --> B
    B --> I["INET cluster XML"]
```

Run from the INET root in a configured environment with a debug library
and the FlexRay and FlexRayExamples features enabled.

```sh
output="$(mktemp -d)"
PYTHONPATH=python python3 -m inet.automotive.fibex \
    examples/automotive/fibex/passive.fibex.xml examples/flexray/passive.xml \
    "$output/imported.xml" --channel bus A --ecu sender 'node[0]' \
    --ecu responder 'node[1]' --ecu listener 'node[2]'
PYTHONPATH=python python3 -m unittest inet.automotive.test_fibex -v
(
    cd examples/flexray
    inet --debug -u Cmdenv -c PassiveBus -r 0 --result-dir="$output/reference"
    inet --debug -u Cmdenv -c PassiveBus -r 0 --result-dir="$output/imported" \
        "--**.configuration.schedule=xmldoc(\"$output/imported.xml\")"
)
```

The second run overrides the original `passive.xml` assignment. Cmdenv
reports that assignment as unused. Compare the `receivedOnA` vectors of
`node[2].host` in the two runs. At 240 ms with seed set 0 the reference and
imported schedules both delivered 36 frames in slot 3 and five in slot 87.

## What the importer reads

Supply one `--channel ID A` or `--channel ID B` per channel and one
`--ecu ID NODE` per ECU, including receive-only ECUs. Each ID comes from
the XML `ID` attribute. The [importer](../../../python/inet/automotive/fibex.py)
follows each complete-frame output port's triggering reference to its
channel, absolute timings and referenced frame length. See
[Öztürk, §3.3.3, figures 3-14 through 3-17](https://etd.lib.metu.edu.tr/upload/12615568/index.pdf#page=47)
for the XML relationships. For each timing, slot ID, base cycle and cycle
repetition select the transmit opportunities. A base of 3 and repetition
of 8 select cycles 3, 11, 19 and so on until the cycle counter wraps.

The INET template supplies the physical channels, timing geometry, key
slots and controller settings. All template transmit entries are replaced.
Use even byte lengths up to 254, matching the template payload length in
static slots. The importer computes the header CRC using the key-slot
flags set by [FlexRayController](../../../src/inet/linklayer/flexray/FlexRayController.cc)
and the [FlexRay v3.0.1 protocol](../../../standards/flexray-sources.md)
§§4.2.8 and 4.5.2, PDF pages 114 and 119.

This is a schedule excerpt, without a complete FIBEX project or schema
validation. Use one FlexRay cluster, a single output port per triggering,
explicit base cycle and repetition, and continuous transmit mode.
The importer ignores receiver filtering, controller descriptions, signal
coding and PDU content. Keep host writes in the INI aligned with the
imported buffer keys. INET checks the cluster geometry at initialization.
