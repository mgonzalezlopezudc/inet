# Class B self-organizing reports

C5 adds the Class B SO profile to vessel reporting and access. A vessel
starts in a harbor beside an active shore station. Observe the first Message
18 after the listen period and read its Class B unit flag. Observe the two
static report parts and the interval between them. The case covers the
nominal reporting path on the production MAC.

The [cadence unit test](../../unit/AisClassBSoCadence_1.test) checks the
nominal and effective intervals before the MAC applies scheduling rules.
At 23 knots in clear conditions, a turn shortens the interval from 15 s
to 5 s while the nominal interval remains 15 s. Just above 23 knots both
intervals are already 5 s. Under congestion those two rates become 30 s
and 15 s. The test covers all combinations of congestion and turning at
and immediately above 2, 14 and 23 knots, plus unavailable speed.

## Turning and reservation changes

The [course-change fixture](M13716AisClassBSoCourseChange.test) decodes
Message 18 at the vessel's radio transmitter and matches each burst to
the MAC transmission time and frequency. The three runs use seed set 0,
720 s of simulation time and an initial speed of 8 m/s (15.6 knots in
the report). The table gives nominal intervals. The observer allows 20%
variation between successive bursts in each steady interval to account
for slot selection at both endpoints.

| Run | Vessel and shore activity | Expected Message 18 behavior |
|---|---|---|
| 0 | Travel east at constant speed | Report every 15 s throughout autonomous operation. |
| 1 | Turn from 90° to 120° at 270 s | Report every 5 s during the turn and the slower-rate hold, then every 15 s again. |
| 2 | Make the same turn, accelerate to 13 m/s at 285 s and receive shore reservations | Keep the 5 s cadence through acceleration. Migrate to 15 s under congestion and back to 5 s on recovery. |

Runs 0 and 1 exclude both explicit slot releases and ITDMA keep
announcements after network entry. A static data announcement with keep
clear is allowed. Run 1 checks fast reporting through 495 s and restored
reporting from 510 s. These windows allow the heading history to settle
before the MAC applies its three-minute hold.

In run 2, the speed increase changes the nominal interval while the
effective interval stays at 5 s. Decoded Message 20 reservations on both
channels lead to congestion at 300 s. The shore station stops at 300 s
and the ship recovers at 600 s. The observer requires a release of an
obsolete reservation and follows each ITDMA keep announcement to a
decoded transmission on the same frequency within one simulation tick.
Alternating channels give same-channel increments near 1,125 slots
(30 s) and 375 slots (10 s). The steady cadence checks start 65 s after
each transition to allow the old reservations to drain.

The track starts at x = 1,500 m. In a separate run starting at 1,200 m,
the MAC rejected Message 18 at 424.426667 s. The resulting gap from
410.64 s to 438.533333 s failed the 15 s cadence check. The fixture
tests scheduling on the 1,500 m track and does not establish why the
other frame was rejected.

## Congestion thresholds

The congestion fixture fills more than half of the two channels with
renewed shore reservations carried by decoded Message 20. It checks every
completed frame's free-slot count and requires the congestion transition on
the fourth consecutive frame below 50% free. After shore shutdown and
reservation expiry, it requires recovery on the fourth consecutive frame
at or above 65% free. It also checks the vessel's transmitted Message 18
spacing before congestion, during congestion, and after recovery.

The debug run uses seed set 0 over 690 simulated seconds. Frames 1–4 each
have 1,782 of 4,500 slots free, and the transition occurs after frame 4.
Frame 5 has 2,455 free slots. Frames 6–9 each have 4,500 free slots,
and recovery occurs after frame 9.

The boundary fixture uses a scripted shore station and verifies the
ship's decoded Message 4 and Message 20 traffic. Two repeating blocks
cover AIS 1 throughout frames 1–4. The control leaves AIS 2 clear and
stays uncongested at exactly 2,250 free slots per frame. One additional
slot per frame on AIS 2 leaves 2,249 free and triggers congestion after
frame 4. A later reservation covers seven of every ten AIS 1 slots for
frames 6–9. The ship recovers after frame 9 at exactly 2,925 free slots
per frame. Both configurations passed in debug mode with seed set 0 over
620 simulated seconds each.

[Class B SO reports](M13716AisClassBSoReporting.test) · [Congestion and cadence](M13716AisClassBSoCongestion.test) · [Exact congestion thresholds](M13716AisClassBSoCongestionThreshold.test) · [Over-the-air reservation migration](autonomous-reservation-migration.md)
