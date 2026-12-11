# Maritime observation gateway

The underwater sensor sends a UDP observation to a buoy 150 m above it. The
buoy receives the record through its acoustic interface and forwards a new
UDP datagram to the shore application. Both examples use the same source,
gateway and sink applications and keep the acoustic and surface subnets
separate.

Run either configuration from this directory after setting up INET with the
`MaritimeObservationGatewayExamples` feature enabled.

```sh
inet -u Cmdenv -c AcousticToWired
inet -u Cmdenv -c AcousticToRadio
```

`AcousticToWired` connects the buoy to shore with Ethernet.
`AcousticToRadio` uses a separate unit-disk radio medium for the surface
link. The latter is an idealized range model. The acoustic link uses a 1 kbps
reference profile, a 256-byte IPv4 MTU and a 2-second ARP retry timeout. The
configured maximum observation payload is 205 bytes, accounting for the IPv4,
UDP and observation headers. The radio medium's 1500 m/s propagation speed
gives 0.1 seconds of propagation delay over the 150 m acoustic path.

The observations and link parameters are synthetic. Sink uniqueness counters
and gateway submission counters can be inspected in the scalar results. A
gateway submission records handoff to UDP, while the sink reports arrivals.
