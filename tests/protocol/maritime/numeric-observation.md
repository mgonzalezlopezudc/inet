# Numeric observation workload

`MarineNumericObservation.test` uses production Ethernet, IPv4 and UDP to
deliver the opt-in numeric payload inside the existing v1 observation record.
The source spends one sample identity per processed row and one record identity
per transmission. The fixture checks when the two sequences diverge.

With the six-reading trace and a 1 °C threshold, sample times 1, 3 and 6 s
produce records. Maximum silence of 2 s adds time 5 s. Every-sample mode reports
all six readings. A record cap of two leaves one threshold suppression and
three cap suppressions.

Separate stop and crash runs bring the source down at 2.5 s and restart it at
4.5 s. The source skips rows 3 and 4, suppresses the 5 s reading and reports the
6 s reading with record sequence 1 and sample sequence 3.

The numeric payload is 18 bytes. Its first two bytes are version 1 and Celsius
unit 1. An eight-byte sample sequence and an eight-byte IEEE 754 value follow in
network byte order. The exact payload for sample sequence 1 and 10 °C is
`010100000000000000014024000000000000`.

The receiver gets wrong-version, wrong-unit, wrong-length and negative-zero
payloads, then the valid vector under the same record identity. The malformed
inputs must leave that identity free for the valid record. Legacy opaque
observations use the existing independent UDP gateway test.
