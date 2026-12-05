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
and the first station publishes 178/255 on a subsequent trigger. The
deterministic arithmetic check covers high and low means, equality,
one sample, and an empty set. A second run sends twice with local
admission before the first valid global result. The 0.90 global result
defers the next packet. After a decrease in the local input, the global
value uses the preceding trigger's snapshot for one more calculation.
These checks use ETSI TS 103 836-4-2
V2.1.1, §5.3, §§6.2–6.3, and Annex A.
