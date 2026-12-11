# Acoustic network composition probe

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U4 acoustic networking plan](../../../../../plan/pending/u4-acoustic-networking.md)

U4-C0 examined the existing wireless composition at repository HEAD `6e6b1a48fca53759d58172ec5a28666baebd36f4`, with the uncommitted U2-T `AcousticReceiver` NED and feature enabled. The probe used OMNeT++ 6.5.0, `opp_run_dbg` and the existing debug library `src/libINET_dbg.so`, SHA-256 `9acc437bc3af520be5f55237b40488e7f89f5016394f48380a9a45c1e0eb5a96`. The two-host and three-host scenarios ran at nanosecond resolution for 12 s. Runs used the default seed set 0 except the specifically identified CSMA contention runs.

The temporary fixture and logs are retained at `/tmp/inet-u4c0.x8xIir/`. From that directory, `bash replay.sh` loads `/home/miguel/omnetpp/setenv` and this checkout's `setenv`, runs the named Cmdenv scenarios and their expected failures, then checks the recorded scalars, bytes, timing and trace messages with `python3 verify.py`. The script exited 0. The evidence is from the active feature configuration. The fixture is a probe, not the planned protocol test suite.

The same replay passed against the integrated U6-C1 debug build with the gateway feature enabled. The second fixture and logs are in `/opt/workspace-opt/inet-maritime-u6c1-check.xoUJMC/acoustic-replay/`. The rebuilt library SHA-256 was `e57969aaaea530475083c31b2251b43faaf7c0463f0e984284353745dc98d417`.

## Composition and parameters

Each `StandardHost` uses `wlan[0]` as a `WirelessInterface` with its existing classifier, `DropTailQueue`, `AckingMac` or `CsmaCaMac`, and `GenericRadio` bound to the shared `AcousticRadioMedium`. The radio uses the dimensional analog model and U2-T `AcousticReceiver`. The inherited `LinkLayerNodeBase` assignment binds the antenna to the host's `mobility` through `^.^.^.mobility`. Configure the two host mobility types by their exact host paths. A broad `**.mobility.typename` pattern also instantiates the antenna's optional local mobility and is not equivalent to the host binding.

The fixture places the sensor at `(0,0,0)` m and the buoy at `(150,0,0)` m. The existing configurator supplies `10.0.0.1` and `10.0.0.2`, and the ordinary connected IPv4 route sends through `wlan0`. The actual ingress application uses UDP destination port 5000. The default `StandardHost` also contains loopback, and the active feature configuration includes Acoustic, AcousticThreshold, GenericRadio, Mobility, Queueing, AckingMac, CsmaCaMac, IPv4, UDP and Loopback.

For each radio, use `bitrate=1000bps`, a 96-bit generic PHY header, a 0.1 s preamble, 11,520 Hz center frequency, 4,160 Hz bandwidth, 1 µW transmitter power, receiver sensitivity −120 dBm, and energy detection −85 dBm. The medium uses 1500 m/s propagation, −100 dBm in-band background noise and a 4 s maximum transmission duration. The generated PHY transmission and reception traces show the expected 0.1 s propagation delay. The fixture uses computed IPv4 and UDP checksums and `sendRawBytes=true` to exercise the full registered serializer path.

For AckingMac set `useAck=false`, `fullDuplex=false`, `headerLength=23B`, `bitrate=1000bps` and `mtu=256B`. Its queue, MAC, radio and upper protocol dispatcher delivered a datagram through the actual `StandardHost` IPv4 stack. The MAC registered interface ID 101 and the successful receive path restored IPv4 and UDP dispatch to the sink. For CsmaCaMac use `useAck=false`, `fcsMode="computed"`, `headerLength=17B`, `bitrate=1000bps`, `mtu=256`, `slotTime=0.1s` and `cwMin=cwMax=cwMulticast=3`. Its `mtu` parameter is unitless, while AckingMac's has unit B. Configuring CsmaCaMac with `256B` fails during initialization. Keep each shared-band scenario homogeneous in MAC framing as specified by U4.

## Executed observations

| Configuration | Observation |
|---|---|
| Dynamic ARP, 2 s retry | One 16 B application datagram arrived at the buoy. The request departed at 1 s and arrived completely at 1.704 s. The reply arrived completely at 2.408 s, before the 3 s retry. |
| Static ARP control | One 16 B datagram arrived. |
| Dynamic ARP, 1 s retry | The sender retried at 2 s while receiving the reply that occupied 1.804–2.408 s. Switching to TX aborted that reception. The pending datagram was dropped on ARP failure at 4 s and the sink recorded zero deliveries. |
| AckingMac 100 B network packet | The 23 B MAC header produced 123 B before PHY encapsulation and 135 B serialized on the radio. Transmission lasted 1.180 s, and the buoy received one 72 B application payload. The received bytes matched the independent expected `ApplicationPacket` encoding in `verify.py`. |
| AckingMac 16 B header | The first outgoing ARP frame failed at the actual radio byte serialization path with `AckingMacHeader length = 16 smaller than required 23 bytes`. |
| CsmaCaMac, 100 B network packet | One 72 B payload reached the UDP sink. The 17 B header and 4 B trailer produced a 121 B MAC frame and a 133 B PHY packet. TX began at 1.3 s, RX began at 1.4 s and ended at 2.564 s. Its 1.164 s airtime matches the planned calculation. |
| CSMA invalid serialization | `fcsMode="declared"` failed when the radio serialized the MAC trailer. With computed FCS but declared IPv4 checksum, the ordinary UDP/IP path failed inside MAC encapsulation. |
| AckingMac equal-power overlap | Two transmitters sent to the buoy with arrivals separated by 0.1 s. The 3 dB threshold control observed minimum SNIR 0.999806, an erroneous frame and zero sink deliveries. With the threshold set to −100 dB, the first packet reached the sink. |
| Sensitivity | With buoy sensitivity −50 dBm the positive-power frames did not reach the application. |
| Electrical power binding | The same 100 B network packet crossed the acoustic link with `StateBasedEpEnergyConsumer` and `SimpleEpEnergyStorage` on both hosts. With synthetic 0.1 W RX idle, 0.2 W receiving and 1 W transmitting, the sensor had 98.72 J at TX end 2.18 s and the buoy had 99.654 J at RX end 2.28 s, from 100 J initial capacity. |

The 100 B ALOHA case confirms production serialization, network protocol restoration, source `10.0.0.1:1025`, destination `10.0.0.2:5000`, and the complete 72 B payload at the receiver. The 16 B negative and CSMA checksum/FCS controls terminate with expected errors. The test utility checks exit conditions and the actual messages; they are not counted as successful simulation runs.

## CSMA local carrier sensing

The `CsmaBusy` and `CsmaEnergy` runs use seed set 3, the default single RNG mapping, a static ARP control and three same-profile hosts. The jammer and sensor are collocated, and the buoy is 150 m away. The jammer sends 16 B UDP payloads at application times 0.1 s and 1.17 s. Its first backoff draw is zero and transmission occupies 0.1–0.816 s. The sensor enqueues its packet at 1 s and draws three slots, so its original backoff deadline is 1.3 s. The jammer's second draw is zero and it transmits at 1.17 s. Its signal reaches the sensor at 1.17 s.

The sensor stops its backoff after one completed slot and retains 0.2 s. The local signal ends at 1.886 s; the sensor resumes and transmits at 2.086 s. The buoy receives the sensor's packet at 2.902 s. The sink receives all three datagrams. In the energy-only control the sensor's sensitivity is −20 dBm, above the 1 µW received signal, while energy detection remains −85 dBm. The signal cannot be decoded, yet the radio reports BUSY from 1.17 to 1.886 s and the same two-slot remainder and departure time occur. The traces demonstrate local rather than remote-global sensing.

The electrical control uses `hasStatus=true` for the two finite-storage hosts. The planned U4-C4 energy state-transition tests and acoustic lifecycle coverage are pending.

## U4-C1 interface verification

`AcousticInterface` binds the default AckingMac and GenericRadio to one bitrate and the transmitter and receiver analog models to one band. It inherits the classifier, queue, gates, host mobility binding and interface registration from existing INET types. The interface defaults match the reference ALOHA profile above. Scenarios that exercise full serialization set `sendRawBytes=true` and enable computed IPv4 and UDP checksums.

The debug `AcousticInterface_1.test` checks the real interface table and queue, MAC and radio connections. Its 256-byte IPv4 datagram contains a 228-byte UDP payload. With the 23-byte MAC header and 96-bit generic PHY header, the radio transmits 291 bytes and spends 2.428 s on air including the preamble. The fixture checks the serialized headers, their addresses and successful delivery. `AcousticInterfaceSerialization_1.test` checks the independent PHY and MAC byte vector, its decoding and the 16-byte undersized-header error.

The isolated debug build selected the gateway examples and their required features using `opp_featuretool enable -r` after disabling all features. The transitive requirements include `AcousticNetworking AcousticThreshold Acoustic AckingMac GenericRadio Mobility Queueing Ipv4 Udp Loopback`. The two interface fixtures and the threshold receiver passed with JANUS, VDES, CsmaCaMac and Power disabled. The isolated library SHA-256 was `0b220f8591814e51f2b23bf2a9d210f1569494de34cc920900d54b702a94f601`; the build and fixtures are recorded under `/opt/workspace-opt/inet-maritime-u4c1-check.u9Lk3I/`.

All ten [ALOHA protocol scenarios](../../../../../tests/protocol/acoustic/aloha.md) passed against both the active and isolated debug libraries. The active INET runner also passed the selected IPv4 fragment reassembly and DF, ARP address resolution, and JANUS baseline format and idle access controls. The eight selected module files passed, including the two new interface fixtures, existing acoustic medium and threshold tests, the gateway queue and configuration tests, and an IPv4 routing control.
