# Smart Ocean Observatory implementation record

The reference is inet-maritime at `8ae480ada3`. Preserve the existing simplified configurations as controls. Use explicit switches for any changed forwarding, energy, or physical behavior. Treat all generated geometry, loads, deadlines and noise as synthetic. Performance and field accuracy require separate evidence.

## Scope and checks

| Work | Check |
| --- | --- |
| Constellation, TLE and scheduled contacts | Check every generated pass, zero-pass behavior, acquisitions and the missing satellite-to-ground hop with positive, expiry and missed-contact runs. |
| Optical and acoustic preparation | Check sampled orientations, obstruction and ray arrivals against independent calculations and the data validator. Distinguish replay inputs from diagnostic output. |
| Mobile collection and energy | Require actual sensor bytes through the mule with delayed forwarding and a closed-window control. Compare planning energy and charging under declared assumptions. |
| Ranging and routing | Preserve legacy forwarding by default. Exercise missing and stale fixes, duplicate reception, queue limits and withdrawal. |
| Gateway and observatory | Compare local submission with independent shore receipt. Validate full observation identity after each handoff, record timing and application deadlines. |
| AIS, VDES and JANUS | Exercise shared slots, receiver fusion and separate wake, announcement and follow-up outcomes within documented experimental profiles. |
| Reproducibility | Run paired controls, tutorial checks, release and debug builds and focused cases. Record gaps explicitly. |

## Baseline and progress

- Baseline release, Cmdenv, seed 0. Both constellation configurations decoded two short messages at the satellites, with zero ground admissions and zero shore receipts. Acquisitions were at about 62.392 and 182.392 s. The fixed topology had two satellites. The 24 h four-satellite generator detected eleven sampled passes but wrote four boards and one ground contact.
- Baseline DataMuleThermocline generated three observations independently at each of the sensor and vehicle. All six reached shore. This did not demonstrate carrying records originating elsewhere.
- The added relay composition delivered one record at shore in the positive run and zero in both missed-contact and expiry controls. Scheduled mule offload delivered three records, with all three retained in the missed-window control.
- The observation trace uses the existing version 1 serialized record. The recorder is passive. Only a sink receipt counts as delivery. A transition that cannot be observed must remain unknown.
- The integrated network delivered six of six records to shore. Wave motion caused one missed optical reception. An instantaneous link budget restored all six by selecting acoustic at 64 s. The disabled coastal path caused four queue expiries and one interrupted SAT request.
- I repeated the satellite experiment with [two allocated transfers](../../showcases/vdes/constellation/TWO-PASS.md). Two satellite handoffs gave two receipts with both contacts open and one with the second contact omitted. The generated one-hour circular schedule also delivered its sample. The TLE adapter passed the independent reference-epoch check with SGP4.
- I compared one 12 s contact and two 6 s contacts under seven opening delays. At one second late the split plan used ten submissions to deliver five records, while the single plan used six to deliver all six. This follows from retention and replay at the next contact.
- The [gateway checks](../../tests/protocol/maritime/marine-unified-gateway.md) confirmed that moving the satellite socket into an optional service preserved both captures in all nine scenarios. The joint gateway can rank four services for one queued observation and optionally prioritize the largest local freshness gain.
- The [ranging and routing checks](../../tests/protocol/underwaterrouting/adaptive-live-dbr.md) confirmed that expiring a stale pending entry frees capacity before a new arrival. The [buoy fixture](../../tests/module/OceanCurrentMobility_1.md) verified the rotational velocity of an offset antenna. The [JANUS fixture](../../tests/protocol/janus/wake-exchange.md) covered touching decoder windows and a lost follow-up. All three ran in debug and release.
- The [illustrated report](../../showcases/maritimecapstone/report/README.md) and its [offline HTML edition](../../showcases/maritimecapstone/report/index.html) include eight figures. The topology and service diagrams reuse the project's maritime SVG symbols. Firefox opened all eight figures, navigated to the nine sections and loaded all thirteen replay traces. The embedded run starts at 110.5 s with one shore receipt.

## Verification on the working tree

| Selection | Observed result |
|---|---|
| Libraries and architecture | Both release and debug libraries built. Scoped architecture checks passed in all eight changed source directories. |
| Release simulations | 105 tutorial, integration, extension, access and scaling simulations completed, followed by 14 contact-delay runs. The [runner](../../tests/maritime/README.md) records commands and library identity. |
| Observatory | All 13 summaries matched across debug and release. A separate browser export ran successfully. The analyzer cross-checks receipt times against the sink delay vector and rejects a capture with the wrong timing even if the totals match. |
| Release native tests | All 30 unit, 80 module and 232 protocol test files in the maritime selection passed. These counts include the new focused fixtures. |
| Python and loopback | 265 Python tests passed with AIS co-simulation enabled. The geographic bathymetry test passed separately with Rasterio and pyproj. All five live NMEA cases passed including multipart decoding. Two BELLHOP tests require the qualified external executable. |

## Interpretation limits

The [inventory](maritime-inventory.md) separates demonstrations, analytical models and measured evidence. The compact observatory and its companion studies exercise distinct topologies. Access policy selection, mission assignment and measured service feedback occur between runs. Ground delays, power, detector probabilities, noise and localization drift are controlled inputs. The JANUS extension uses independent baseline frames. The screened recordings fall short of the independent holdout needed for an empirical modem profile.

The release selection covers maritime features. Whole-project fingerprints, chart and statistical baselines and interactive Qtenv rendering were outside this verification. No expected results were replaced. The skill-source package validator and its test directory are absent from this INET checkout.
