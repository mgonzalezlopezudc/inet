# SUMO integration checks

The reference release is Eclipse SUMO 1.25.0, packaged in Ubuntu 26.04 as
`sumo=1.25.0+dfsg1-1build2`. The user guide describes the optional features
and process requirements. [SUMO traffic](../../../doc/src/users-guide/ch-mobility.rst)

With the debug library built and `SumoShowcases` and `SumoEmbedded` enabled,
run the focused checks from the INET root.

```sh
opp_run_unit_tests --load . -p inet -m debug --no-build -f 'SumoRoadGeometry\.test'
(cd tests/misc/sumo && opp_run_opp_tests --load ../../.. -p inet -m debug --no-build \
    -f 'Sumo(TraCISession|EmbeddedSession|Synchronization|Mobility|DynamicHost|SpeedControl)\.test')
python3 -m unittest discover -s tests/misc/sumo -p 'test_buildings.py' -v
python3 tests/misc/sumo/check-followup-showcases.py /tmp/inet-sumo-checks
```

With `VisualizationOsg` enabled, run the same `opp_run_opp_tests`
command with `-f 'SumoRoadOsgVisualization\.test$'` to inspect the offline
road scene graph. Enable `SumoOsgVisualization` and use
`-f 'SumoTrafficLightOsgVisualization\.test$'` for the live signal scene.
Both checks use Cmdenv's fake GUI, so they also run on an OSG-enabled build
without Qtenv.

The network for the live showcase comes from the two authored node and edge
inputs. Generate it with Eclipse SUMO 1.25.0 in
`showcases/mobility/sumo/basic`.

```sh
netconvert --node-files road.nod.xml --edge-files road.edg.xml \
    --offset.disable-normalization true --offset.x 100 --offset.y -50 \
    --write-metadata false --output-file road.net.xml
```

From that directory, generate the standalone vehicle positions and record
the INET run. The INET configuration uses seed set 0 and SUMO seed 42.

```sh
sumo -c cars.sumocfg --seed 42 --end 21 --no-step-log true --fcd-output cars.fcd.xml
inet --debug -u Cmdenv -c General -r 0 --record-eventlog=true \
    --eventlog-file=basic.elog --cmdenv-express-mode=false '--**.cmdenv-log-level=detail'
python3 "$INET_ROOT/tests/misc/sumo/check-showcase.py" cars.fcd.xml basic.elog
```

The checker matches the first SUMO departure to the first INET traffic tick,
then compares all bound poses. It also checks the radio transmission and
reception times, UDP delivery, and the free-space link budget for each of the
two broadcasts. Supply additional event logs to compare ordered traffic and
packet records. For Qtenv, run the `General` and `NoRoadOverlay` configurations
with event logging, then include both logs in the same checker invocation.
To compare the two backends, make a second recording with
`'--*.sumoManager.backend="embedded"'` and pass both logs to the checker.

The follow-up showcase checker runs the background traffic, building
obstruction, hazard warning, and traffic light examples. For visual
inspection in Qtenv, use `BackgroundTraffic` at 1 s and after arrival,
`ViewBuilding`, and the traffic light showcase at 0.5 s, 1.2 s, and 1.8 s.
