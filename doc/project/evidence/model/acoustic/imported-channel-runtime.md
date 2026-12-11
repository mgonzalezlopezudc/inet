# Imported acoustic channel runtime

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [channel-dataset-v1.md](channel-dataset-v1.md)

## Production path

`ImportedAcousticRadioMedium` composes the existing dimensional medium
with imported propagation, imported loss and a single loaded
`AcousticChannelData` module. Propagation and attenuation select the same
directed link and the latest snapshot at or before departure. The
propagation callback resolves both antenna mobility identities and checks
the dimensional transmission's two nominal band edges before the medium
filters potential recipients. Explicit zero gain still requires valid
departure and nominal band. The returned loss object copies frequency
samples so it can be evaluated after the transmission, arrival and radios
are gone.

The first profile uses known stationary mobility, unity antenna gains,
rectangular dimensional transmission and center-frequency attenuation.
The delay applies equally to both ends of a signal. Frequency-dependent
gain samples are interpolated in linear power at the center frequency.
The medium keeps its regular interference history and removes each
transmission after its latest arrival end plus the maximum transmission
duration. It disables distance and obstacle filters where those models
would contradict the imported channel. The declared delay spread is
diagnostic metadata.

The startup bound reserves a full transmission of configured maximum
duration and the declared maximum delay after the last valid departure
tick. Cache retention reserves another maximum transmission duration.
The cache timestamp must fit in `SimTime`. The arrival end must also be
strictly below the rectangular dimensional function's upper time bound,
which is half the maximum simulation time. This interpretation includes
the last legal departure tick and allows reception to complete past the
last snapshot or the manifest validity interval.

## Verification

Working tree on `inet-maritime` based on `f3c7037508`, OMNeT++ 6.5.0,
production-linked debug build with the importer, Mobility, GenericRadio
and JANUS. Native `opp_test` tests used `--check-signals=true` and
fixed configuration sweeps. All nine selected files passed in both
debug and release. Logs and generated test trees are retained under
`/tmp/inet-u3-integrated.TmadDK` and `/tmp/inet-u3-release.d9GT5m`.

| Test | Result |
| --- | --- |
| [AcousticChannelJsonQualification_1](../../../../../tests/unit/AcousticChannelJsonQualification_1.test) and [AcousticChannelData_1](../../../../../tests/unit/AcousticChannelData_1.test) | The strict grammar and dataset tests passed. |
| [AcousticChannelBinding_1](../../../../../tests/module/AcousticChannelBinding_1.test) | Valid stationary binding passed. Six configurations produced the expected binding failures. |
| [ImportedAcousticMedium_1](../../../../../tests/module/ImportedAcousticMedium_1.test) | Five accepted scenarios and five matched rejection cases. The valid cases observe directional gain, snapshot choice, no delivery at zero gain, direct-path comparison, purge and immutable gain after purge. Both wide-band failures and the out-of-validity failure occur before a peer can receive. |
| [ImportedAcousticOverlap_1](../../../../../tests/module/ImportedAcousticOverlap_1.test) | Three cases passed. The valid-only and zero-gain overlap cases each delivered the wanted frame with a minimum SNIR of 180. Across a delay snapshot change, departures at 1.0 and 1.1 s arrived in reverse order at 1.4 and 1.2 s. The receiver delivered the earlier arrival, and the medium retained both overlapping signals through both arrival ends. Their minimum SNIR was 180/181. All transmissions were gone one tick after the last retention deadline. |
| [AcousticChannelTimeBounds_1](../../../../../tests/unit/AcousticChannelTimeBounds_1.test) | Cache-limit equality passed. One extra tick and a separate 9.4 s retention timestamp at attosecond resolution were rejected. |
| [ImportedAcousticHorizon_1](../../../../../tests/module/ImportedAcousticHorizon_1.test) | At attosecond resolution the live frame ended one tick below the dimensional ceiling and was purged 250 ms later. The next declared arrival-end tick was rejected at startup. The run used INFO logging except on the radios. Their existing INFO format can overflow when converting simulation durations at this resolution. |
| [AcousticMedium_1](../../../../../tests/module/AcousticMedium_1.test) | Five built-in direct-path cases passed. |
| [JanusImportedChannel](../../../../../tests/protocol/janus/JanusImportedChannel.test) | Four direct-path and imported protocol cases passed. The competing signal advanced the first energy-busy observation by 100 ms. The official protocol selector also passed this test and all 40 existing JanusIdleAccess scenarios. |

The example and showcase configurations `ImportedDirectPath`,
`TimeIndexedChannel`, `AnalyticReplay` and `ImportedReplay` delivered
1, 3, 3 and 3 packets at repetition 0. The figure's observations and
reproduction command are in the [showcase](../../../../../showcases/acousticchannels/README.md).

## Feature isolation

The private build at `/opt/workspace-opt/inet-u3-importer-only.LJcRfe`
enabled `AcousticChannelImport` and its four dependencies, with
`GenericRadio`, `Janus` and `Vdes` disabled. After a clean debug build,
the native data, strict JSON and time-bound tests linked to the isolated
library and passed. A radio-free NED instance loaded the shared synthetic
dataset, then raised the expected endpoint-binding error at startup.
The successful three-radio binding and runtime cases use the full-feature
build, which provides their radio prerequisites.

An independent NED package-discovery check applied the exclusions from
each feature selection to the integrated debug library. With only the
importer example feature and its dependencies enabled, the imported
example and showcase ran while the analytical example and showcase
network types were absent. Enabling only the analytical example feature
and its dependencies reversed those results. Logs are retained under
`/opt/workspace-opt/inet-u3-importer-only.LJcRfe/example-matrix`.

## Frequency-resolved replay

Before the scoped repair, a native debug probe of
the production approximation class and strict imported gain function
accepted a point query at exactly 13600 Hz. The ten-interval partition of
the valid nominal band [9441, 13600] Hz attempted a sample at 14015.9 Hz
and triggered the imported range check. The original replay composition used
center-frequency attenuation. [External formats](external-channel-formats.md)
have independent release gates. The synthetic runtime exercises
effective-path delay, loss and receive-side occupancy.

A follow-up debug probe used the same production approximation and imported
gain lookup with a linear gain from 0.1 at 9440 Hz to 0.3 at 13600 Hz. The
aligned control [9440, 13600] Hz produced ten intervals, stayed within the
dataset, and integrated to 832 Hz in linear gain units. On [9441, 13600] Hz,
the lookup at the upper endpoint still returned 0.3, and partitioning
requested 14015.9 Hz. A separate ten-cell calculation using integer cell
indices and an explicit upper endpoint never sampled outside the dataset.
It integrated to 831.899976 Hz, matching the analytical integral within
`1e-10` Hz. The probe is in `sampler/ImportedSamplerFollowup.test` in the
closeout run directory.

`ImportedAcousticRadioMedium` now defaults to the imported analog model.
When `analogModel.attenuateWithCenterFrequency` is false, that model
divides the validated band into ten equal-width, half-open cells. It
integrates the piecewise-linear gain from the selected reception snapshot
at its breakpoints within each cell and divides the result by the cell
width. At the upper edge it uses the exact sampled gain. Outside the band
it uses the cached edge gains so multiplication by the zero-power spectrum
can partition normally. The nominal signal band remains subject
to the strict dataset range check at arrival creation. Existing dimensional
media continue to use their existing sampler.

The production [module fixture](../../../../../tests/module/ImportedAcousticSpectrum_1.test)
sent a 204-bit GenericRadio packet on each tested band. Before the repair,
the off-grid transmission requested 14015.9 Hz during real receive-power
partitioning. The repaired receiver matched the independent linear-profile
power and mean SNIR, including an exact upper-edge and fixed cell-boundary
query. Both revisions rejected [9440, 13601] Hz at departure. The
[overlap fixture](../../../../../tests/module/ImportedAcousticOverlap_1.test)
passed in both center-frequency and frequency-resolved modes, covering
arrival reordering, zero-gain interference, nonzero overlap, and purge.

| Fixture | Independent gain integral (Hz) | Cell-end average (Hz) | Integrated cell mean (Hz) |
| --- | ---: | ---: | ---: |
| Linear, 9440–13600 Hz | 832 | 832 | 832 |
| Linear, 9441–13600 Hz | 831.899976 | 831.899976 | 831.899976 |
| 200 Hz triangular peak on a 0.1 base, 9440–13600 Hz | 456 | 582.4 | 456 |
| 100 Hz triangular notch on a 0.1 base, 9441–13600 Hz | 411.4 | 415.9 | 411.4 |

The peak adds `200 × 0.4 / 2` and the notch subtracts `100 × 0.09 / 2`
from their respective baseline integrals. The production fixture verified
received power and mean SNIR against these integrals for a flat
transmitted spectrum. Minimum SNIR is computed from the cell means. In the
notch case the minimum cell gain was about `0.08918`, compared with the
point minimum of `0.01`. The model preserves band-integrated power for a
flat spectrum while averaging narrow frequency-local changes across the
cell. A non-flat spectrum can weight the variations within a cell.

Both builds and eight focused module files passed per mode, including
the existing direct-path frequency-loss and center-frequency controls.
Three JANUS protocol files also passed per mode. In both builds the sink
count was one for `ImportedDirectPath`, three for `TimeIndexedChannel`,
and one for `FrequencyResolvedChannel`. The closeout directory is
`/opt/workspace-opt/inet-maritime-spectrum.V3V4k1/`.
The integrated-cell follow-up passed the same eight module files, three
JANUS files and three examples in both modes. It also passed the strict
dataset, time bounds and dimensional math unit fixtures. The checkpoint
run reproduced both the peak and notch power errors using the new fixture.
Reproduction and follow-up logs are in
`/opt/workspace-opt/inet-maritime-cell-mean.H3ih1w/`.
