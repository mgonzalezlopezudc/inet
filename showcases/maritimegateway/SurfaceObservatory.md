# Coastal observatory surface bearers

A seabed sensor sends three salinity records acoustically to a buoy. Each run selects a surface bearer through its configuration. The buoy holds observations until local service opens at 8 s. The wired run uses the existing IPv4 UDP gateway. The VDE-TER run uses acknowledged terrestrial short data and a final wired UDP leg from the base station to shore.

The shared workload uses source ID 42, sequences 0–2 and generation times of 1, 6 and 11 s. Each 11-byte application payload occupies 34 bytes with its observation header. The shore sink has its own receipt and unique-delivery counts.

From the INET root, after activating the matching OMNeT++ and INET environments:

```sh
(cd showcases/maritimegateway && inet --debug -u Cmdenv -f surface-observatory.ini -c ObservatoryUdp -r 0)
(cd showcases/maritimegatewayvde && inet --debug -u Cmdenv -f surface-observatory.ini -c ObservatoryVdeTer -r 0)
```

In both runs expect three unique deliveries and 33 delivered application bytes at shore. The wired gateway should have three submissions and an empty final queue. The TER gateway should have three submissions, three successful completions and no queued or outstanding records at the end.

The VDE-TER INI also has two controls. `ObservatoryTerOversize` puts a 195-byte payload through the acoustic link and expects one refusal at TER admission. `ObservatoryTerUnboundShorePort` sends the receiver's final UDP datagrams to port 3001 while the sink listens on port 3000. It expects successful TER completions and zero shore deliveries.

The wired configuration uses the existing `MaritimeObservationGatewayExamples` feature. The VDE configuration uses `MaritimeVdeGatewayShowcases` and its dependencies. Both use stationary endpoints and synthetic radio configurations. See the [design and run evidence](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md).

The same files provide `AquacultureUdp` and `AquacultureVdeTer` for four dissolved-oxygen readings, and `OffshoreSurveyUdp` and `OffshoreSurveyVdeTer` for two temperature readings. Select one of these names in the corresponding command above. All pairs use a 36 s horizon. Compare final sink bytes over that horizon, delay from the receipt vector and the final queue count. The fixtures vary workload and surface bearer while holding the acoustic geometry fixed. [Measured debug comparisons](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#matched-workload-benchmarks).

## Compare freshness and deadlines

The recorded configurations keep the same workloads and bearer settings.
They capture generation at the acoustic source and successful reception
at the final shore sink. Use the same 36 s horizon and 10 s deadline for
both bearers. From the INET root, run:

```sh
result_dir=$(mktemp -d)
for workload in Observatory Aquaculture OffshoreSurvey; do
    for bearer in Udp VdeTer; do
        folder=showcases/maritimegateway
        if [ "$bearer" = VdeTer ]; then folder=showcases/maritimegatewayvde; fi
        config="Recorded$workload$bearer"
        capture="$result_dir/$config.csv"
        (cd "$folder" && inet --debug -u Cmdenv -f recorded-surface-observatory.ini \
            -c "$config" -r 0 --result-dir="$result_dir" \
            "--*.recorder.outputFile=\"$capture\"") || exit 1
        python3 examples/maritimegateway/scripts/observation_freshness.py \
            "$capture" --start 0 --horizon 36 --deadline 10 || exit 1
    done
done
```

In the matched runs, every record arrived. All the wired observations
met the deadline. The VDE-TER runs delivered 2 of 3 observatory records,
2 of 4 aquaculture records and 1 of 2 offshore survey records by their
deadlines. The other records arrived late. For a control with a full
generated cohort and no shore receipts, use `RecordedUnboundShorePort`
in the VDE-TER file. Its three TER completions yielded three missing
shore records. [Freshness evidence](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#matched-workload-freshness)
