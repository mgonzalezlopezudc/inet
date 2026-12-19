# Contact uncertainty and persistent observation study

This study imports the original serialized observations from an INET
observatory capture into SQLite. It reopens the database before simulating
contacts and verifies byte identity on reconstruction. Source and sequence
identify records. Importing the same identity with different bytes, creation
time or lifetime fails.

```text
INET capture  →  SQLite  →  rank unexpired observations
                                  ↓
                 compressed batch → three coded pieces
                                  ↓
                 uncertain contacts and packet losses
                                  ↓
                 any two pieces recover original bytes
```

Run with Python 3 from this directory. The capture comes from the
[observatory runner](../../maritimecapstone/report/README.md).

```sh
python3 study.py /path/to/Observatory-0.csv --db /tmp/contact-study.sqlite --stop-after 1
python3 study.py /path/to/Observatory-0.csv --db /tmp/contact-study.sqlite
python3 -m unittest -v
```

The fixed policy sends one coded piece per contact. The adaptive policy sends
two pieces, rising to three near the deadline. Both cycle through the two
source pieces and their XOR parity. The receiver needs any two distinct
pieces. Within a contact, the ranking favors a configured anomaly source,
then earlier deadlines, then newer generation times. Each coded packet uses
12 bytes of framing. Transmission time is bytes times eight divided by the
configured bit rate. Each packet consumes one fixed-length frame slot.
Both policies see the same seeded contact openings and loss outcomes for
each contact and slot. The sample uses a 1 kbit/s link, 3 s contacts,
0.8 opening probability, 0.2 packet loss and a 150 s record lifetime.

On the six actual observation records with seed 0, both policies delivered
6/6 using five coded transmissions and 205 bytes. Both delivered their first
three records at 140.768 s. The adaptive policy delivered the other three
at 141.536 s, while the fixed policy delivered them at 170.768 s. A 100%
loss control and a zero-contact control both deliver zero. These results
are a single synthetic replay of recorded source bytes. Repeat seeds before
interpreting a performance difference.

The batch encoder aggregates up to three observations by default and enforces
the configured frame capacity. A batch uses its earliest member deadline.
SQLite preserves source bytes, partial decoding, delivered batches, and the
next contact across a process restart. A resumed run must use the same
parameters. Results for each invocation count that invocation's transmissions
and events while delivered totals include earlier invocations. The contact
process, ranking and coding model are analytical experiments. They do not
alter INET's bundle store or model BPv7 fragmentation.

To run a native campaign, first follow the observatory report instructions
to generate its configurations. Invoke this tool separately for each
`*-0.csv` capture and give each configuration and seed its own SQLite file.
Those files contain source transmissions from the native simulations. The
new contacts and loss tape are replay assumptions.
