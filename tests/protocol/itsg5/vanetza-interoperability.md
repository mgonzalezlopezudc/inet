# Vanetza interoperability at the GeoNetworking boundary

The test replays serialized PDUs from Vanetza at
`12eb84d6fac022d1b5d942bad08707a0c9a1291a`. It also captures the bytes
emitted by INET's production router and supplies them to a separate
Vanetza Router receiver. The peer uses a manual runtime with the
710000001234 ms ITS epoch, fixed location 41.39° N, 2.17° E, and the
link address `02:00:00:00:00:01`. The INET link address is
`02:00:00:00:00:02` and the test supplies broadcast destinations.

| Fixture | Delivery checked in both directions |
|---|---|
| BTP-A SHB | Destination 4001, source 4321 |
| CAM SHB | BTP-B port 2001, position, sender station ID |
| DENM GBC | BTP-B port 2002, action ID, event position, 100 m circle |

Vanetza sends destination-port information `0x1234` on the CAM and
`0x4567` on the DENM. The production INET facilities services use the
default of zero, which the peer checks. The SHB congestion word
`99 00 08 00` carries a quantized local ratio of 153/255, one-hop
ratio zero, and 1 dBm EIRP. The peer supplies this raw word; the bit
assignment follows ETSI TS 103 836-4-2 V2.1.1 Table 3 and the
most-significant-bit-first format convention of TS 103 836-4-1 V2.2.1 §5. A separate generated vehicle CAM
vector exercises the low-frequency and very-low-frequency containers.

Both routers use unsigned GeoNetworking version 1 for the shared
exchange. The peer's older GeoNetworking and DCC implementation
does not determine INET's Release 2 relay rules or congestion
calculation. Those behaviors are exercised by the GeoBroadcast and
DCC_NET suites. [Codec evaluation and ETSI schema hashes](vanetza/codec-experiment.md)

Both invocations run the same INET fixture. The external driver checks that the Vanetza outputs match the checked-in fixtures, then points the test at the exchange directory so INET also writes its outgoing PDUs there. [INET fixture](VanetzaInteroperability.test), [external driver](vanetza/run_interop.py)

```mermaid
flowchart TB
    suite[Regular protocol suite] --> stored[Read checked-in peer fixtures]
    driver[External driver] --> emit[Generate fresh fixtures with Vanetza]
    emit --> match[Compare with checked-in fixtures]
    stored --> inet[INET fixture checks incoming delivery]
    match -->|Use exchange directory| inet
    inet -->|External run| output[Write outgoing INET PDUs]
    output --> peer[Vanetza checks delivery and decoded fields]
```

The external build used GCC 15.2.0, CMake 4.5.1, Boost 1.90.0, and
`asn1tools` 0.169.0. Use the INET debug library and a compatible
`opp_run_protocol_tests` on the path. Set `peer`, `build`, and
`exchange` to the external checkout, build, and exchange paths.

```sh
make MODE=debug -j4
python3 tests/protocol/itsg5/vanetza/run_interop.py \
  --peer "$peer" --build "$build" --exchange "$exchange" \
  --standards ../inet-standards --jobs 4
```

Pass `--boost-include` when Boost headers are installed outside the
compiler's default search path. The Python interpreter used to launch
the driver needs `asn1tools`. The protocol runner needs the INET
simulation environment. The normal protocol test reads the checked-in
fixtures and runs without a Vanetza installation.
