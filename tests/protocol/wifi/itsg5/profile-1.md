# ITS-G5 profile 1 access

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C3](../../../../plan/pending/its-g5.md#c3--itsg5-compose-the-profile-1-interface)

C3, **ItsG5: compose the profile 1 interface**. ETSI EN 303 797 V2.1.1 §§4.2–4.5 specify profile 1's 10 MHz OFDM, OCB and LLC/SNAP. IEEE Std 802.11-2020 §§17.1.1 and 17.3.8.4 cover half-clocked OFDM. The scalar mode catalog previously produced the correct duration with a 20 MHz analog signal. The prerequisite corrects the width in the SIG, DATA and complete mode definitions. [OFDM bandwidth unit test](../../../unit/Ieee80211Ofdm10MHzBandwidth_1.test)

```mermaid
sequenceDiagram
    participant A as 5.900 GHz sender
    participant B as 5.900 GHz receiver
    participant C as 5.860 GHz listener
    A->>B: 10 MHz QoS DATA, LLC/SNAP, EtherType 0x0800
    Note over B: LLC delivers the IPv4 test payload
    Note over C: No decoded packet
```

[ItsG5Profile1.test](ItsG5Profile1.test) observes the actual transmission at 3, 6 and 12 Mb/s, compares LLC/SNAP bytes, and checks delivery through the IPv4 EtherType. For a 158-byte PSDU, the independent calculation adds 16 SERVICE bits and six tail bits, rounds up to complete eight-microsecond symbols and adds 40 µs for the preamble and SIGNAL symbol. The expected durations are 472, 256 and 152 µs. A fourth run exercises the generic p-mode interface and its EPD default. The packet dissector uses the LLC representation when a typed header is available.

Run 4 receives the 6 Mb/s LLC/SNAP frame with a custom LLC that implements the original `IIeee80211Llc::getProtocol()` virtual. The earlier packet-argument replacement made this module abstract and prevented the fixture from compiling. The MAC now calls the original virtual for fixed-format LLCs and uses the optional packet-aware interface for profile 2. Run 4 checks that the original override compiles and receives the IPv4 payload through the configured MAC and LLC.

The fixture also compiles a minimal implementation of the original `ITx` contract. Transmitters that send DATA repetitions implement the optional `IDataTransmissionRepetition` capability so HCF can include every PPDU in its admission proposal. The profile 2 congestion fixture checks this behavior with on-air repetitions. [Profile 2 congestion checks](profile-2-congestion.md)

The original four runs and the existing [rate catalog unit test](../../../unit/Ieee80211SupportedRates_1.test) passed in debug mode. The V2X example at run 0 and 1 s matched its stored `tplx`, `~tND` and `~tNl` fingerprints. The fixture establishes packet-level frequency, width, timing and demultiplexing. It uses a scalar medium with a common 10 MHz listening bandwidth. The test does not measure receiver sensitivity or a spectral mask.
