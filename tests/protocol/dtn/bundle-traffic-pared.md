# BPv7 lifetime override over static UDP

[BundleTrafficPared.test](BundleTrafficPared.test) exercises
`maxDataBundleResidence` through native BPAs and static UDP contacts.
The sensor offers a whole data bundle with creation time 1000 ms, sequence
0 and a lifetime of 2000 ms. The two PPP links use a 1 ms propagation delay
and a 1 Mbps serialization rate. The relay admits the subject at DTN tick
1201 ms. The original lifetime expires at tick 3001 ms. A 100 ms local
residence cap makes tick 1301 ms the first expired tick at that relay.
[RFC 9171 §5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5)

RFC 9171 §4.3.1 describes a shorter effective lifetime at a node
that receives a bundle. This research policy also applies the cap
to the source BPA's retained data copy, as checked by case 6. UDP
datagrams already submitted may finish transfer beyond the expiry
tick. The cap excludes TCPCL sessions, where an active segmented
transfer can issue further local submissions after BPA expiry.
[RFC 9171 §4.3.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1)

The sensor's BPA consumes the returned report over a separate reverse
contact. The probe checks the deletion assertion, reason, subject,
reporter and status time. In the forwarding case, the probe compares
the entire submitted wire with the original offer and verifies that the
receiver delivers the admitted ADU. The production relay may submit a
bundle it still holds even if a copy was already forwarded. The test
therefore opens another contact precisely at the expiry tick to check
that the cap prevents a second submission.

| Case | Stimulus | Expected result |
|---|---|---|
| 0 | Offers at 200, 250, 400 and 2200 ms | One reason 10 report at DTN tick 1301, one live duplicate, one replay suppressed by the retained identity and one expired offer refused |
| 1 | Cap disabled | One reason 1 report at DTN tick 3001 |
| 2 | Cap and original expiry coincide | One reason 1 report at DTN tick 3001 |
| 3 | Deletion report unrequested | Expiry with no report |
| 4 | Deletion report generation disabled | Expiry with no report |
| 5 | Data contacts at simulation ticks 300 and 301 ms | One unmodified UDP submission at tick 300 and one reason 10 report for the expired relay copy |
| 6 | Local data request at simulation tick 200 ms | Accepted producer request and local reason 10 indication at tick 300 |
| 7 | Administrative bundle held at the relay | Ordinary expiry and no report |
| 8 | Cap extends beyond original expiry | One reason 1 report at DTN tick 3001 |

All nine scenarios passed in debug and release at seed 0. With the same
generated release test, NED configuration and seed, the parent library
passed the six invariant cases and failed cases 0, 5, and 6. It generated
no report during the early reverse contact in case 0, sent a second copy
at 301 ms in case 5 and emitted reason 1 at DTN tick 3201 in case 6.
