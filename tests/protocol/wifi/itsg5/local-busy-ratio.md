# Profile 1 local channel busy ratio

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C4](../../../../plan/pending/its-g5.md#c4--itsg5-measure-local-channel-busy-ratio)

C4, **ItsG5: measure local channel busy ratio**. ETSI EN 303 797 V2.1.1 §4.6.2 and Equation 1 specify the 100 ms window and the received ITS-G5 power threshold of −85 dBm. The observer uses scalar receiver-side arrivals on the configured 10 MHz channel. It measures the union of arrival intervals whose individual power exceeds the threshold.

The scalar medium provides arrival, frequency, width and received power even when a station is transmitting. This model consequently uses that information during local transmission. The node's own signal is excluded. The initial configuration uses one fixed channel per interface and disables medium range, listening, MAC-address and radio-mode filters.

```mermaid
flowchart LR
    A["10 ms · arrival to another MAC"] --> B["20 ms · overlapping original and copy"]
    B --> W["30 ms · longer weak signal excluded"]
    W --> S["60 ms · strong control adds 256 µs"]
    S --> C["99.951 ms · third arrival during local transmission"]
    C --> D["100 ms · report 0.00917"]
    D --> E["200 ms · report 0.00207"]
    E --> F["220 ms · sleep and report unavailable"]
    F --> G["250 ms · resume observations"]
    G --> H["350 ms · report 0"]
```

[ItsG5LocalBusyRatio.test](ItsG5LocalBusyRatio.test) uses seed 0, fixed positions and 1 µs propagation. At 6 Mb/s, the first above-threshold arrival contributes 256 µs without service delivery. The second transmission and its copy overlap by 156 µs and contribute 356 µs. The third arrival contributes 49 µs before the first boundary and 207 µs afterward. The above-threshold control adds 256 µs, bringing the first window to 917 µs. A longer weak on-channel transmission and a strong off-channel transmission contribute zero. A second listener on the other channel reports zero for its first window. The test checks the immediate unavailable result and the exact recovery time.

The test passed in debug mode. The parent lacks a local busy-ratio report. The fixture covers the union, empty-window, outage and cross-boundary cases through production radio arrivals.
