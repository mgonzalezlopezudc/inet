# JANUS observations to shore

The `JanusObservation` configuration has one submerged JANUS sensor at a
depth of 150 m, a stationary receiver collocated with the buoy's IP host, and
a shore sink reachable across Ethernet. The buoy maps one validated JANUS
baseline event into a local observation record, submits it to the observation
gateway over UDP loopback, and forwards it to shore from the gateway's FIFO.

The mapper assigns source ID 77 and sequences 0 and 1. The record timestamps
are the JANUS receipt times at the buoy, 3.4 s and 9.4 s. The first observation
waits in the FIFO until the wired service window opens at 4 s. The second can
be submitted immediately. The sink measures observation delay from receipt at
the buoy. The payload is the project-local event byte followed by the eight
baseline bytes.

Run `JanusObservation` using an INET build with
`MaritimeJanusGatewayShowcases` enabled. The configuration supplies five
repetitions with seeds 0 through 4. To run just the first repetition from
this directory, use `inet -u Cmdenv -c JanusObservation -r 0` after sourcing
the INET environment. The buoy gateway records ingress, admission, and
local submission. The independent shore sink records unique arrivals and
observation delay.

The [gateway design and verification](../../doc/project/evidence/model/acoustic/janus-gateway-design.md)
define the supported tuple, the timestamp origin, and the boundaries of this
stationary demonstration.
