# SOME/IP service and method checks

The branch previously lacked a SOME/IP endpoint. [SomeIpDiscovery.test](SomeIpDiscovery.test) connects two production applications over UDP, IPv4 and Ethernet. It compares transmitted application bytes with explicit vectors derived from [AUTOSAR FO R22-11 SOME/IP §4.1.2](https://www.autosar.org/fileadmin/standards/R22-11/FO/AUTOSAR_PRS_SOMEIPProtocol.pdf#page=24) and [FO R21-11 SOME/IP-SD §4.1.2 and Table 4.7](https://www.autosar.org/fileadmin/standards/R21-11/FO/AUTOSAR_PRS_SOMEIPServiceDiscoveryProtocol.pdf#page=21).

Run 0 observes FindService, OfferService, a 32-bit echo request and its matching response in order. The offer must carry the provider's actual IPv4 address and UDP port 30501. The client must use that endpoint and record a positive round-trip time. The offer expires exactly one second after receipt. The next FindService must use session 2 and occur within 100 ms of expiry. This observation window uses the configured retry interval. AUTOSAR FO R24-11 SOME/IP-SD §5.1.4.4 allows an initial wait when the client returns to searching.

Run 1 moves the provider to port 30511 and suppresses the RPC reply. The test compares the offered endpoint with the destination port of the request received at the server. A client fixed to port 30501 would fail this check. The test checks the timeout for session 1 exactly 50 ms after the offer, rejects early successful completion and checks rediscovery at the original offer expiry. Run 2 changes the provider's instance ID. It checks receipt of the initial FindService at the provider, silence at both interfaces and a second FindService at 110 ms.

Run 3 shuts the client down at 30 ms with a pending RPC and restarts it at 100 ms. The old timeout must be cancelled, discovery starts again at 110 ms, and only RPC session 2 times out. A Boolean signal observer verifies that the old offer is withdrawn at shutdown and availability returns at the time of a fresh offer received at or after 110 ms. Run 4 keeps the provider silent and raises the RPC timeout to two seconds. A timeout must occur when the one-second offer expires, followed by rediscovery within that same observation window. See the [discovery and timeout sequence](../../../examples/automotive/someip/README.md#figure-1-discovery-call-and-expiry).

Run from the checkout root with a debug library and `Someip` enabled.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet -m debug -w '^tests/protocol/someip$' -f 'SomeIpDiscovery\.test$'
```

This checks one concrete service and one client. It cannot establish full discovery behavior or interoperability with a third-party implementation.

Runs 0 and 2 require the same Find bytes at the provider at 10.019510 ms, with a matching and mismatched instance respectively. This controls for arrival time in this unicast model. It does not expose a provider phase state machine. In runs 0, 1 and 4 the availability signal must rise on receipt of the initial offer and fall exactly one second later. A periodic Find alone cannot satisfy that check.

The wire checks use [AUTOSAR Foundation R24-11 SOME/IP-SD](https://www.autosar.org/fileadmin/standards/R24-11/FO/AUTOSAR_FO_PRS_SOMEIPServiceDiscoveryProtocol.pdf). Requirements PRS_SOMEIPSD_00351 and 00356 distinguish the Find and Offer entry types, instance and version fields. PRS_SOMEIPSD_00540 requires the unicast capability bit. A single peer pair cannot exercise separate multicast and unicast session histories (00256 and 00631).

Run 3 follows the second request by session ID through the end of observation at 170 ms. [SOME/IP R24-11](https://www.autosar.org/fileadmin/standards/R24-11/FO/AUTOSAR_FO_PRS_SOMEIPProtocol.pdf) PRS_SOMEIP_00533 requires request/response session handling. The 50 ms deadline and single timeout indication are INET configuration and behavior.
