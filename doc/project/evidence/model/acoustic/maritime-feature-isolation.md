# Maritime reduced-feature verification

> **Kind:** report · **Status:** snapshot, 2026-12-11 · **Seal:** none · **Owns:** — · **Stands on:** [U7–U16 programme](../../../../../plan/pending/maritime-u7-u16.md)

The four profiles used independent exports of
`64bf63415c0e2645c48ea055d1d353fb0fa417d1`, OMNeT++ 6.5.0 and native
debug and release builds. Test counts are fixture files. A multi-run fixture counts
once and must pass all of its configured runs.

| Profile | Enabled roots | Fixture selection | Debug | Release |
|---|---|---|---|---|
| Bundle Protocol | `BundleProtocolResearch Ppp Queueing` | `BundleEncoding_1`, `BundleStore_1`, `BundleAgent_1` and all three files in `tests/protocol/dtn` | 6/6 | 6/6 |
| Optical networking | `OpticalNetworking Ethernet PhysicalLayerWiredCommon` | `OpticalPathLoss_1` and all three optical module fixtures | 4/4 | 4/4 |
| Underwater forwarding | `UnderwaterForwarding Ethernet PhysicalLayerWiredCommon` | All four files in `tests/protocol/underwaterrouting` | 4/4 | 4/4 |
| Slotted FAMA | `AcousticReservationMac` | `AcousticFamaFrame_1`, `AcousticFamaPhyFraming_1` and both files in `tests/protocol/acousticfama` | 4/4 | 4/4 |

All four profiles disable AIS, VDES and JANUS. The optical and Bundle
Protocol profiles also disable acoustic networking. The forwarding and
FAMA profiles enable acoustic networking and can each run with the
other feature disabled. Ethernet and the common wired PHY support the
wired controls in the optical and forwarding fixtures.

The initial Bundle Protocol build used only `BundleProtocolResearch`
and `Ppp` as roots. The codec, store and local agent files passed.
All three protocol files stopped during initialization because
`PppInterface` needs the NED type `OmittedTrafficConditioner`, which
`Queueing` supplies. The expanded fixture profile enables `Queueing`
explicitly. [PPP NED composition](../../../../../src/inet/linklayer/ppp/PppInterface.ned) · [Omitted traffic conditioner](../../../../../src/inet/queueing/shaper/OmittedTrafficConditioner.ned).

For each profile, export the revision with `git archive`, copy
`.oppfeaturestate.default` to `.oppfeaturestate` and
`.nedexclusions.default` to `.nedexclusions`. Disable all features
with `opp_featuretool disable -f all`, enable the listed roots with
`opp_featuretool enable -r` and run `make MODE=debug -j 2`. Generate the
selected fixtures with `opp_test gen` into an existing work directory.
From that directory, create and build the fixture binary with
`opp_makemake -f --deep -o ProfileTests -I"$checkout/src" -L"$checkout/src" -lINET_dbg`
and `make MODE=debug -j 2`.

Run native `opp_test run` with that binary, `-n ".:$checkout/src"` and
the semicolon-separated contents of `.nedexclusions` as the `-x`
argument. The native wrapper passes arguments through a shell, so quote
the exclusion value within the argument as well. The tested command was
`opp_test run -w "$work" -p "$work/ProfileTests_dbg" -a -n ".:$checkout/src" -x "'$exclusions'" -- "${files[@]}"`,
where `files` contains absolute fixture paths. For release, use
`MODE=release`, link with `-lINET`, and run `ProfileTests` from a
separate generated work directory. Each test executable resolves its mode's
INET library from its own profile.

The build logs, test outputs, effective feature lists and generated
make options are under `/opt/workspace-opt/inet-maritime-matrix.ZBS09z`.

## Bulk and allocated SAT closeout

The published revision `320d22eb0a83893f403803c175632c6f151e704f`
also builds in debug and release with only `MaritimeVdeGatewayShowcases`
requested as a feature root. Power was disabled. The independent
profile passed four native protocol test files in both modes.
They cover bulk reassembly, the three-bearer selector, the SAT-to-shore
adapter and the legacy TER gateway.

The three bulk TER showcase configurations passed at seed zero in both
modes. Both segments completed TER service and reached the shore bridge
in every run. The ordinary run reconstructed 320 B. The expiry and
unbound-port controls reconstructed zero objects. The [showcase
instructions](../../../../../showcases/maritimegatewayvde/README.md#bulk-observatory)
give the configuration names and result counters.

The existing `VdeTer` release chart exported from a fresh seed-zero
simulation matched all 1050 × 480 pixels in the reference from media
revision `23f8fed9f34560b58da2545f2c531964ce24a604`. The rendering and
comparison used temporary files. Native and showcase results are in
`/tmp/inet-maritime-release-profile.1TSOnR`. Chart results are in
`/tmp/inet-vde-release-chart.e8H4KC`.
