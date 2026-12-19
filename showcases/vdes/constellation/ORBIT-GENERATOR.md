# Orbit and contact generator

Run `python3 generate_leo_pass.py --duration-s 86400 > generated.ini` and
merge the output into a configuration that supplies the showcase's remaining
settings. `--help` lists the inputs. The output sets the satellite count,
trajectory, bulletin schedule, controls, simulation epoch and ground contacts.

The optional `--policy quality --quality-csv rates.csv` ranks visible
satellites by predicted rate in each complete minute. The CSV header is
`satellite,minute_start_s,rate_bps` with a zero-based satellite index.
Supply one finite nonnegative rate for every satellite and minute. Ties
favor the lower index. These are forecasts supplied by the experimenter.
When every visible satellite has zero predicted rate, no satellite is selected.
The output is still a schedule, and the simulator determines reception,
acquisition and service completion separately.

```text
  Sampled visibility ─┐
                      ├─> Select one satellite each minute ─> INET bulletin schedule
  Predicted rates ────┘                                      └─> Actual MAC and shore receipt
```

In the release control, a two-satellite 240 s quality schedule with a
constant 100 bit/s prediction delivered one observation to the shore
sink. A unit test independently switches from satellite 0 to satellite 1
when their predicted rates cross. A forecast does not change a radio's
physical bitrate or model in-flight handover.
It does not position the ships: configure them consistently with the ground
latitude and longitude used for prediction.

For a complete runnable example from this directory, with OMNeT++ active and
the release INET library built, run:

```sh
config="$(mktemp --suffix=.ini)"
printf 'include %s/omnetpp.ini\n\n[Config GeneratedPasses]\nextends = ConstellationObservation\n' "$PWD" > "$config"
python3 generate_leo_pass.py --num-sats 4 --duration-s 3600 >> "$config"
opp_run -u Cmdenv -l ../../../src/INET -n ../../../src:. -c GeneratedPasses "$config"
rm "$config"
```

The default equatorial ground coordinates match this example's ships. Its one
observation is generated at 64 s; the default sampled schedule includes a
satellite 0 window and a ground contact that permit delivery. Supplying
`--ground-contacts ''` creates no contacts, and the admitted bundle expires
without delivery. The generated windows do not adapt the observation source's
time or the satellite receiver assignment for other input scenarios.

The circular model is a two-body spherical-Earth approximation, not an
operational orbit prediction. The default phase and ascending node are simple
scenario choices. Optional `--tle-file FILE --start-utc 2026-01-01T00:00:00Z`
uses the separately installed Python `sgp4` package, one satellite per TLE pair.
Its TEME-to-Earth-fixed rotation uses GMST with UTC as an approximation for
UT1 and omits polar motion. The ground station is on a spherical Earth; it does
not use the showcase's WGS84 ellipsoid. TLE age and propagation error are not
assessed.

Visibility is sampled at `--sample-step-s`; the start and end of a sampled
pass are the first and last visible samples. Short or unsampled passes can be
missed, and visibility between samples is not established. Only full
simulation minutes contained in sampled passes can be selected. For each
minute the policy picks one satellite; ties favor the lower satellite index.
`elevation` uses the midpoint elevation, `remaining` the sampled time to pass
end, `capacity` that remaining time multiplied by the per-satellite assumed
`--rates-bps`, and `delay` the smallest assumed `--delays-s`. These values are
inputs, not link measurements. Adjacent selected minutes are combined into a
bulletin with a distinct version per satellite. A bulletin becomes eligible for
advertisement at its start, so actual reception and usable airtime depend on
the MAC's broadcast opportunities and are not guaranteed by this schedule.

The default ground-to-shore contacts are the union of selected satellite
windows, solely as a scenario assumption. This Ethernet link is independent of
satellite visibility. Use `--ground-contacts 10:20,40:90` to provide its own
simulation-time windows, or `--ground-contacts ''` for no windows. Overlaps
and touching windows are merged to meet the CLA's contact constraints.
