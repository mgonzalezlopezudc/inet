# Oriented GeoBroadcast forwarding

TS 103 836-4-1 V2.2.1 §9.8.5 carries the area's centre, half-axes and azimuth in the GBC header. The Common Header carries the shape. TS 103 899 V2.1.1 §§4–5 define the boundary in a frame aligned with the azimuth.

```mermaid
flowchart LR
    S[Source outside] -->|GREEDY unicast| R[Relay at centre]
    R -->|SIMPLE broadcast| A[Long axis: both shapes]
    R -->|SIMPLE broadcast| C[Near corner: rectangle only]
    R -->|SIMPLE broadcast| O[Outside listener: no delivery or forwarding]
```

`GeoNetworkingOrientedGbc.test` primes the relay position by a direct SHB, then sends a rectangle or ellipse with the same dimensions and 45° azimuth. The first unicast and relay broadcast retain the subtype and carry a = 40 m and b = 20 m in their extended headers. This records INET’s behavior: Table 14 defines separate a and b fields, but Table 36 sets the b field from request distance a. That conflict remains unresolved; the distinct-b check is not a claim of conformance to Table 36. Facilities delivery distinguishes the rectangle's corner from the ellipse, including after rotating the scene. With a 0.0028 km² limit the source accepts the ellipse and rejects the larger rectangle.

Separate runs alter the frame at the relay's radio. An unknown subtype produces `INCORRECTLY_RECEIVED`. A zero short axis, an out-of-range latitude, an angle of 360° or oversized axes produce `FORWARDING_DISABLED`. The relay neither delivers nor forwards these frames. `GeoNetworkingGbc.test` checks oriented buffering and expiry alongside circular forwarding. `GeoNetworkingArea_1.test` checks exact metre offsets, inclusive boundaries and the antipodal projection.
