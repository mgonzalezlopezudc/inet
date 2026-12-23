# OCB data exchanges

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C1](../../../../plan/pending/its-g5.md#c1--ieee80211-add-ocb-data-exchanges)

C1, **Ieee80211: add OCB data exchanges**. IEEE Std 802.11-2020 §§9.2.4.3.4, 9.3.2.1.2 and 11.18 specify direct addressing and a wildcard BSSID for OCB data. Section 10.2.7 specifies data address filtering and §10.3.2.11 specifies the immediate ACK for individual traffic and its absence for group traffic.

The parent supports ad hoc data exchange and leaves Address 3 at zero. The OCB management role sets the interface's operating mode without starting a BSS. MAC encapsulation sets Address 3 to all ones. The coordination function checks address and data format before running a recipient exchange. The DCF-only configuration supports non-QoS data. The QoS configuration accepts both modeled data subtypes.

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Receiver
    S->>R: 1 ms · group DATA, wildcard BSSID
    Note over R: Deliver payload
    S->>R: 30 ms · individual DATA, wildcard BSSID
    Note over R: Deliver payload
    R-->>S: Immediate ACK
```

[OcbDataExchange.test](OcbDataExchange.test) uses two stations 10 m apart on the same channel and a third on another channel. Seed 0 runs the OCB DCF, OCB QoS and ad hoc DCF configurations. It checks serialized RA, TA, Address 3 and DS bits, delivers two identified payloads, and counts exactly one ACK, addressed to the transmitter. The ad hoc run delivers both payloads with the parent's zero-valued Address 3.

[OcbReceiveFiltering.test](OcbReceiveFiltering.test) alters successive arrivals at the intended listener. The first has a third station's RA, the second has a non-wildcard BSSID, and the third is individually addressed with To DS set. Each reaches the receive filter. None reaches the service or causes an ACK. A mixed run also passes a QoS group frame to the DCF-only receiver and checks that it is discarded. All runs conclude with valid unicast delivery and an ACK. The check covers the data service and ordinary ACK exchange. Management services and arbitrary multicast group registration are outside the fixture.

Both files passed in debug mode with the ad hoc control in the same fixture. [WifiAssociation.test](../common/WifiAssociation.test) passed as the infrastructure control.

The receive-filter fixture recomputes the frame check sequence after editing each header. It checks the resulting value and error status at reception so a corrupt frame cannot explain the absence of an ACK.
