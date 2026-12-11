# Slotted FAMA reservation exchange

Select `AcousticFamaInterface` explicitly to exercise this ideal-clock
research model. The acoustic transmitter uses a 12-byte PHY header, 3200
bit/s and a 0.155 s preamble. The private MAC adds 26 bytes, so control
frames occupy 0.25 s and a 220-byte service unit occupies 0.8 s. The
[frame reference](slotted-fama-frame.md) records the wire fields.

The sender holds one upper packet and begins an RTS on an eligible slot.
The receiver opens DATA admission when the CTS actually starts. The
sender waits for the ACK only after DATA actually starts. Separate
confirmations from the radio keep a scheduled departure from qualifying a
later frame when the radio missed that slot.

```mermaid
sequenceDiagram
  participant A as Sensor MAC
  participant B as Buoy MAC
  A->>B: RTS at slot 1
  B->>A: CTS at slot 2
  A->>B: DATA at slot 3
  B->>A: ACK at slot 4 or 5
```

In the nominal case the two radios are 300 m apart with propagation at
1500 m/s. DATA completes at 4 s. The service event uses a later scheduling
priority than radio reception and its upward delivery, so an ACK can
depart at 4 s. Increasing the path length by 1.5 micrometres moves DATA
completion one nanosecond past the boundary and delays the ACK to 5 s.
Shortening the path by the same amount leaves the ACK at 4 s.

The [production test](SlottedFama.test) uses a 192-byte UDP datagram body.
It checks each actual radio departure and the final UDP receipt. The
193-byte DF control is dropped in IPv4 before any RTS. Timed interference
at the sender prevents decoding either CTS or ACK in separate runs. The
sender fails at the applicable deadline. The ACK-loss case still produces
one UDP delivery. Foreign RTS and CTS controls produce deferral at the
overhearer. A frame whose PHY is decoded but whose MAC checksum is invalid
qualifies the undecodable carrier deferral control.

Additional controls temporarily turn the relevant local radio off during
the CTS or DATA departure slot. After the radio returns to receive mode,
a fixture sends a matching frame with a valid FCS. The test checks that
the radio delivers it toward the MAC, then asserts the exchange still
fails. Separate fixture DATA frames exercise the size and airtime guards
under a valid grant. A 221-byte service unit with 0.8 s airtime and a
220-byte service unit with 0.800000001 s airtime both arrive at the MAC
and produce neither an ACK nor UDP delivery.

The fixture uses INET GlobalArp for the configured neighbors, which
resolves them without transmitting ARP frames. INET IPv4 needs the
interface broadcast capability flag before it performs next-hop address
resolution. The MAC admits only unicast DATA.

The [Slotted FAMA paper](https://web.mit.edu/millitsa/www/resources/pdfs/marcal.pdf)
motivates the slotted exchange and the effect of foreign reservations.
The timing guard, frame syntax, one-DATA exchange and ACK-only control
profile are selected model choices. [Retry coverage](slotted-fama-retry.md)
qualifies retransmission separately.
