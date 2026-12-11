# Maritime underwater integration verification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [underwater programme](../../../../../plan/pending/README.md)

The integrated working tree starts from `f3c7037508d3de6118de629f0e7204e58796ce07`. The builds and test runners used OMNeT++ 6.5.0 and the installed opp_repl environment. The counts below are selected files or simulation runs as indicated.

| Selection | Mode | Result |
|---|---|---|
| Acoustic, dimensional, JANUS and observation-format unit files | Debug and release | 13 files passed per mode before the optional U2-C3 receiver was added |
| Acoustic, imported-channel, JANUS, gateway, BonnMotion and AIS track module files | Debug and release | 25 files passed per mode, including a focused release serializer rerun after fixing a side effect inside an assertion |
| Acoustic, JANUS, maritime, AIS and VDES protocol suites | Release | All 175 files passed |
| Same protocol suites | Debug | 154 files passed in the full selection. The remaining 21 stopped at NED loading during the U5 package relocation and each passed a focused rerun after the relocation. |
| Underwater examples and showcases | Release | All 41 selected smoke runs passed after relocating U5 |
| Existing JANUS example fingerprints | Release | All three `tplx` entries and both `~tND` entries passed after the single approved MobileNodes update |
| Existing JANUS example statistics | Release | All three runs passed against resolved baseline `d270d7a166bbde26a50fc5f300839da715a5da2c` |
| VDE gateway chart | Release | One 24 s run and one comparison passed with the approved first reference in the isolated local media checkout at `f6c26aec1810660fb8a1f4ebdfe98f336dd7f000` |

The official unit and module runners used `--load . -p inet --no-build`, with mode `debug` or `release`. Unit files matched `(Acoustic.*|Janus.*|MarineObservationFormat|Dimensional.*)_1\.test$` and module files matched `(Acoustic.*|Janus.*|MarineGateway.*|ImportedAcoustic.*|BonnMotion.*|UnderwaterTrack.*|AisImportedTracks)_1\.test$`. The protocol directory selector was `^tests/protocol/(acoustic|janus|maritime|ais|vdes)$`. Smoke tests used `^(examples|showcases)/(acoustic[^/]*|janus|maritimegateway[^/]*|underwatermobility)$`. The logs are in `/opt/workspace-opt/inet-maritime-integrated.gJSfqD/`. The statistical and chart logs are in `/opt/workspace-opt/inet-maritime-pinned-check.wiE1am/`.

The [source and timing comparison](bonnmotion-playback-design.md) attributes the one fingerprint movement. The [charted gateway](gateway-results.md) also matched debug and release across 20 runs per mode, and matched Qtenv with Cmdenv on one animated seed-0 run. The [VDE gateway](vde-gateway-design.md) records the first local chart image and its comparison. The active media checkout remains on its original files.

Independent debug checks passed for [JANUS](../janus/estimator-design.md), [importer-only](imported-channel-runtime.md), [acoustic networking](slotted-access-design.md) and [underwater playback](environment-results.md) selections. Feature-off discovery was also checked for the analytical, imported and gateway variants. The full project test universe and publication gates remain open. The document seal checker reports the existing missing header on `doc/project/evidence/model/vdes/r2-verification.md`. The new source paths passed the source sealing check, and the changed model packages passed the scoped architecture checks.

The generic and JANUS PER bindings also linked in debug and release. The final PER-focused selections passed three unit, four module and five JANUS protocol files in each mode. The nine generic receiver scenarios include measured zero received power, zero and infinite SNIR, late observation and cancellation. The seven JANUS scenarios exercise 64-bit framing with the 1.1 s modeled duration, CRC-valid delivery, reservations and error drops, one seeded draw, identity mismatch, a local overlapping transmission, and late interference. See the [generic PER evidence](per-receiver.md) and [JANUS protocol fixture](../../../../../tests/protocol/janus/per-reception.md).

The integrated validation runner passed the three 10,000-attempt synthetic probability checks in both mode selections and all three existing maritime propagation controls in release. An isolated JANUS debug build also passed the 7 PER, 9 adaptive and 40 fixed scenarios with AIS, VDES and channel import disabled. Its matching feature-off row passed all 49 adaptive and fixed scenarios. The independent U3 Python selection passed all 21 parser, BELLHOP and Watermark tests.

## Release closeout

The committed source compiled in debug and release. A fresh run passed 14
unit, 27 module and 176 protocol files in each mode, plus all 41 selected
release smoke runs. The three synthetic PER cases passed per mode and the
three maritime propagation controls passed in release. All three existing
JANUS statistical controls passed against `d270d7a166bbde26a50fc5f300839da715a5da2c`.
The new `AdaptiveBackground` example passed its smoke run, and the protocol
fixture covered adaptive sensing. The example has no stored statistical
reference. The focused JANUS fingerprints passed with `tplx` and `~tND`
against the one approved stored update.

Fingerprint map `781649630ed12f7d49b526ce4fb6436bd2f8d441` selected
3,216 of 3,216 ingredient checks under R11 because `.oppfeatures` changed.
The selection ignored differences in OMNeT++, opp_repl, the feature set
and Python packages. The broad release run found a 2D startup-event
regression, which was corrected and verified against the existing
[BonnMotion fingerprints](bonnmotion-playback-design.md). The focused
comparison reproduced the same unrelated visual mismatch on the starting
revision and the repaired revision.

The VDE chart passed against the committed first reference at
`23f8fed9f34560b58da2545f2c531964ce24a604` in the media fork. The baseline
merge check confirmed that its one commit applies to the upstream media
master. The mechanical series gates passed. The full-tree architecture,
naming, interface and document-seal scans produced the same findings as
the starting revision after correcting the new image filename. The scoped
C++ scan covered 25 changed translation units and reported lint warnings.
The source seal check passed.

Closeout logs and the [follow-up sampler probe](imported-channel-runtime.md)
are under `/opt/workspace-opt/inet-maritime-closeout.FRgUsV/`.
