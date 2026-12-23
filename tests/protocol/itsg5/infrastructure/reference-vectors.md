# MAPEM and SPATEM UPER vectors

The two wrappers and three DSRC modules come from ETSI TS 103 301 V2.3.1 Annex A. The CDD is from the release's submodule at `15bcccb09717f7767929a983d36f9963659171df`. The generator verifies the six input digests before using them. The ETSI Forge release includes the schema license. [ETSI schema release](https://forge.etsi.org/rep/ITS/asn1/is_ts103301/-/tree/release2_v2.3.1), [Pinned CDD](https://forge.etsi.org/rep/ITS/asn1/cdd_ts102894_2/-/blob/15bcccb09717f7767929a983d36f9963659171df/ETSI-ITS-CDD.asn)

With `asn1tools` 0.169.0 and the named upstream files in a local directory, run from the INET root.

```sh
python3 tests/protocol/itsg5/infrastructure/generate_reference_vectors.py \
  /path/to/etsi-schemas tests/protocol/itsg5/InfrastructureReferenceVectors.h
```

The initial and revised MAPEM describe four vehicle lanes in one intersection. The revised map changes the first connection's signal group from 1 to 3. SPATEM reports two different movement phases around the UTC hour boundary and includes one observation with no timing bound. The generator round-trips the decoded values and refuses a truncated version of each packet. The protocol fixtures use these bytes to check the INET implementation independently of its encoder.

The release's `DSRC.asn` defines `TimeMark` in tenths of a second: 36000 denotes an indefinite time more than one hour away, and 36001 denotes unknown. The exact one-hour boundary in `SpatemDissemination.test` records INET's selected policy; it is not established by that greater-than-one-hour wording. Leap-second values have their own interpretation in the schema. [DSRC.asn](https://forge.etsi.org/rep/ITS/asn1/is_ts103301/-/raw/release2_v2.3.1/DSRC.asn)
