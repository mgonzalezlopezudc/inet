# Disconnected bundle collection

A synthetic source generates one opaque record at 1 s. The first UDP contact opens at 5 s. A relay stores the bundle and has a later contact to the sink from 25 s. Each contact defines local submission times. The independent physical transmission path is IPv4 over wired PPP.

Run the showcase with the `DtnCollectionShowcase` feature enabled.

```sh
cd showcases/dtncollection
inet -u Cmdenv -c Delivered
inet -u Cmdenv -c Expired
python3 summarize.py results/Delivered-#0.sca
python3 summarize.py results/Expired-#0.sca
```

In `Delivered`, the sink receives the record at 25.001752 s. The source and relay each submit a 59 B bundle. Each datagram carries 58 B of bundle overhead, 28 B of UDP and IPv4 headers and 7 B of modeled PPP framing for the 1 B application record. In `Expired`, the source still submits 59 B and the relay observes expiry before the second contact. The two retained copies expire independently. The summary distinguishes submitted bundle bytes, expired bundle bytes and peak stored bytes for each hop. With no delivery it reports zero age coverage and no numeric mean.

The summary joins the accepted and delivered identity for the configured source. It measures data age from the actual generation tick, recorded with the local request, over the covered part of the 30 s run. The accepted DTN timestamp and sequence identify the bundle. This is the bounded research profile with static routes and a local UDP convergence layer. [Profile scope and verification](../../doc/project/evidence/model/dtn/coverage.md).
