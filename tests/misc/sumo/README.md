# SUMO integration checks

The reference release is Eclipse SUMO 1.25.0, packaged in Ubuntu 26.04 as
`sumo=1.25.0+dfsg1-1build2`. The user guide describes the optional features
and process requirements. [SUMO traffic](../../../doc/src/users-guide/ch-mobility.rst)

With the debug library built and `SumoShowcases` enabled, run the focused
checks from the INET root.

```sh
opp_run_unit_tests --load . -p inet -m debug --no-build -f 'SumoRoadGeometry\.test'
(cd tests/misc/sumo && opp_run_opp_tests --load ../../.. -p inet -m debug --no-build \
    -f 'Sumo(TraCISession|Synchronization|Mobility)\.test')
```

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
