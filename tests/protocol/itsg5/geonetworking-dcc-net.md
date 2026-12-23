# GeoNetworking congestion exchange

The three stations are 60 m apart in a line. Test sources publish local busy
ratios of 0.60, 0.70, and 0.90. The end stations send SHBs at 110 ms and
130 ms, and the middle station sends at 240 ms. Between the end stations
there is no direct delivery.

The middle station receives local octets 153 and 229. Their mean,
191/255, is above the 0.62 target, so the middle station sends one-hop
value 229 and local value 178. The first station receives global value
229/255 on a subsequent 100 ms trigger. The known power of 1.26 mW and
isotropic antenna give an EIRP field of 1 dBm. The test compares stored
RSSI with the radio's received-power indication and checks the original
position timestamp against the later local update timestamp.

The farther report expires one second after reception. The position
entry is still present. The middle station sends another SHB at 1.25 s
and the first station publishes 178/255 on a subsequent trigger.

The sequence for run 0 shows how the last station's report reaches the first station through the middle station's one-hop estimate. The times on the arrows are SHB submission times. [GeoNetworkingDccNet.test](GeoNetworkingDccNet.test)

```mermaid
sequenceDiagram
    participant F as First station at 0 m
    participant M as Middle station at 60 m
    participant L as Last station at 120 m
    F->>M: 110 ms SHB, local 153
    L->>M: 130 ms SHB, local 229
    Note over M: Select 229 as one-hop estimate
    M->>F: 240 ms SHB, local 178 and one-hop 229
    Note over F: Next verified global ratio is 229/255
    Note over M: At 1.140 s, last report gone and location retained
    M->>F: 1.250 s SHB after peer reports expire
    Note over F: Next verified global ratio is 178/255
```

The deterministic arithmetic check covers high and low means, equality,
one sample, and an empty set. A second run sends twice with local
admission before the first valid global result. The 0.90 global result
defers the next packet. After a decrease in the local input, the global
value uses the preceding trigger's snapshot for one more calculation.
These checks use ETSI TS 103 836-4-2
V2.1.1, §5.3, §§6.2–6.3, and Annex A.

The test rejects a finite global value before 99 ms and counts three outgoing test payloads through 400 ms. These observations constrain the update timing and offered traffic.
