# Standalone Vanetza codec experiment

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 codec evaluation](../../../../plan/pending/its-g5.md#vanetza-integration)

`asn1tools` 0.169.0 encoded a roadside-unit CAM and a stationary-vehicle DENM directly from the pinned ETSI schemas. The DENM includes one approaching path and uses a nonzero ITS epoch. Vanetza at `12eb84d6fac022d1b5d942bad08707a0c9a1291a` decoded the station and action identifiers and the positions, then reproduced both UPER byte strings. The same peer serialized the CAM in a BTP-B single-hop broadcast with destination port 2001 and destination-port information `0x1234`. Its Basic Header uses GeoNetworking version 1. [Vanetza revision](https://github.com/riebl/vanetza/tree/12eb84d6fac022d1b5d942bad08707a0c9a1291a)

```mermaid
flowchart TB
    asn[ETSI ASN.1 schemas and message values] -->|asn1tools| raw[Reference CAM and DENM UPER bytes]
    raw --> peer[Vanetza decodes both messages]
    peer --> verify[Check decoded fields and re-encoded bytes]
    verify -->|Use CAM bytes as BTP-B payload| shb[Serialized GeoNetworking SHB]
```

| ETSI schema | SHA-256 |
| --- | --- |
| CAM V2.3.1 | `4abce4126042b6f702c1f80ff1dfe9f9cc1248950c9f505d68f8b79dac418800` |
| DENM V2.3.1 | `c0fa1aef4cf89606582e6322064cebc9fcae4a8a702aa6d7ff6c7098b1af716f` |
| CDD V2.4.1 | `4759290c600cd2cf273849654eb49bf278564db307e480455dc8b485d5a6803b` |

Vanetza's DENM schema matches the ETSI file. Its CAM and CDD hashes are `345c70a0c226bbb976ea2e17b67f174422aa929d6eb933e8cbf8e8be7657aaf1` and `b114fc6803190502b28dcc27d61aa92a9d92c3dbce1258b8e33cace797201c55`. The two vectors show compatibility for the selected fields. The optional CAM containers and boundary values remain to be tested before choosing bindings. Vanetza's generator recipe pins the mouse07410 asn1c fork at `eefc4cfca40e5ee6e0b6506d6d8c93c24d423cec`. This experiment used Vanetza's checked-in generated files. The peer builds externally and links Vanetza under its LGPLv3 terms. [Generator recipe](https://github.com/riebl/vanetza/blob/12eb84d6fac022d1b5d942bad08707a0c9a1291a/vanetza/asn1/Dockerfile) · [Vanetza licensing](https://github.com/riebl/vanetza/blob/12eb84d6fac022d1b5d942bad08707a0c9a1291a/README.md)

Run from this directory. Set `peer` to the pinned Vanetza source, `standards` to the shared ETSI schema directory, and `build` to an external output directory. With dependencies available to CMake, including Boost date_time, build and run the standalone experiment.

```sh
cmake -S "$peer" -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --target facilities geonet btp asn1_its_r2 -j3
mkdir -p "$build/vectors"
python3 reference_vectors.py "$standards" "$build/vectors" >"$build/vectors/reference.json"
c++ -std=c++17 -I"$peer" -I"$peer/vanetza/asn1/support" peer_vectors.cpp \
    -Wl,--start-group "$build"/lib/static/libvanetza_*.a -Wl,--end-group \
    -lcrypto -pthread -o "$build/peer_vectors"
"$build/peer_vectors" "$build/vectors"
```

The peer produces `cam-shb.bin`. The reference script records the complete inputs, schema hashes and both UPER byte strings. The following values were produced by the experiment.

```text
CAM  02020102030440d200f9ca10bc0d929df400c8064708320c8c80
DENM 020101020304c100810182000894a9e9881a452a7a6209b4e5085e06c94efa0064032384190646000f078e5e020009fe65800418ce00
SHB  1100050120500200001e01003c000200000000014f4c40d218ab9ce0014b1da0800000000000000007d1123402020102030440d200f9ca10bc0d929df400c8064708320c8c80
```

This experiment exercises the peer and independent codec. Live exchange through INET's GeoNetworking and facilities paths belongs to C16.
