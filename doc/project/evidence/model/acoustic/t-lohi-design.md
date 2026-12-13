# T-Lohi detector qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U10](../../../../../plan/pending/u10-advanced-acoustic-mac.md)

The synchronized variant is the candidate for a first simulation because the common ideal epoch is already available in the acoustic fixtures. Its contention round is the maximum one-way propagation duration plus tone detection time. The round uses the number of detected competing tones. A model therefore needs a local observation that resolves multiple arrivals within the round. [Syed, Ye and Heidemann, §3.2.1](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf#page=4).

The U4 generic receive path supplies a listening decision and packet reception outcomes. A received-energy threshold cannot distinguish a coincident pair of equal-power tones from one tone with the same aggregate power. The half-duplex radio's packet receive path also does not produce observations while transmitting. The existing FAMA tests qualify local busy episodes and decoded frames only. [Generic listening decision](../../../../../src/inet/physicallayer/wireless/generic/GenericReceiver.cc#L50) · [FAMA evidence](slotted-fama-design.md).

The numerical contender-count variant remains gated on a detector
with independent resolution of coincident arrivals. The detector
must obtain its observations at the receiver. The implemented binary
profile uses the conservative policy below.

## Receiver observability and corrupt DATA controls

The synchronized round needs a contender count. For a numerical
qualification, put the receiver 150 m from colocated synthetic sources,
with 100 ms maximum propagation and a 5 ms detection interval. These
inputs give a 105 ms synchronized round. A
separate detector-only trace can use arrivals at 100, 110 and 120 ms
to exercise resolved two- and three-tone cases. Those deliberately
offset arrivals test the detector, outside that synchronized round
configuration. Two simultaneous 1 µW rectangular tones and one 2 µW
tone produce the same additive received-power trace when their gains,
band and timing agree. Both produce the same threshold result for any
threshold. Even exposing the time-varying sum would leave their
multiplicity unresolved. The current generic listening result reports
only one threshold decision for its queried interval. A concrete
T-Lohi detector still needs a qualified sensing model before implementing
the counting MAC. [Synchronized round and detector assumptions](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf#page=4)

The [sampled-power control](verify_tone_observation.py) models a 1 ms local
cadence and five-sample rectangular tones on the sensing band. A threshold
edge detector counts two and three separated arrivals. A 1 ms overlap
merges two above-threshold episodes. An off-band input contributes zero,
and sensing during own transmission is unavailable. A tone that began
during that interval cannot be counted from a subsequent high sample.
The coincident pair and the single stronger tone produce identical
sample vectors. These cases qualify the ambiguity of an idealized power
detector. They leave the T-Lohi contender-count estimator open.

A second control stays inside the synchronized round. Three sources
transmit at the same tick from 117, 120 and 126 m away. At 1500 m/s the
5 ms tones begin at 78, 80 and 84 ms. A binary threshold records one busy
episode. For an ideal sampled-power receiver with a known rectangular
envelope, subtracting energy from tones already in progress recovers
three onset times. Quantization to 2 µW steps hides the 1 µW source,
and coincident starts still reduce to a single aggregate onset.
Own-transmission gaps invalidate this inversion. The control identifies
a possible receiver input for a restricted experiment with overlapping
tones. Exact contender counts still require a physical observation of
coincident and weak arrivals or a separately approved ambiguous-round
policy. A production sensing path also needs its own receive power model
and packet-decode isolation.

The independent FAMA NACK gate now has a real-radio DATA control.
Equal-power overlapping transmissions yield a packet marked with a
bit error. It carries the protocol tag and the expected 3.2–4.0 s
reception times, but the FAMA frame reader rejects it. A protocol tag
and arrival interval do not validate the sender, recipient or exchange
identifier. One defensible follow-on would need a separately validated
header or a grant-only failure indication with explicitly different
semantics. The existing timeout and retry path handles the tested
failure. The clean, RTS-overlap and DATA-overlap cases passed in debug.
[Frame probe](../../../../../tests/module/AcousticFamaPhyFraming_1.test)

The split-part control sends interference from 3.5 to 3.75 s at the
receiver, after the target generic PHY header ends at 3.385 s. With
separate reception parts disabled, the original overlap controls expose
a corrupt MAC packet. With reception parts enabled, even the late
interference prevents DATA delivery. The trace shows the preamble
decision sampling minimum SNIR over the complete [3.2, 4.0] s
reception. The clean split-part control delivers both frames.
`GenericPhyHeader` identifies the payload protocol, while the
sender and exchange sequence are in the FAMA MAC header. Splitting
the current generic PHY parts therefore does not qualify a protected
FAMA identity. The next design would need both a protected identity
field and a receiver decision scoped to its actual interval.

The native fixture now also queries minimum SNIR over the interval
that a 22-byte MAC header and a candidate 4-byte CRC would occupy
at 3200 bit/s. The interval is [3.385, 3.450) s. Late interference
leaves this interval above the 3 dB threshold while the remainder
falls below it. A full DATA overlap fails both intervals. This
qualifies their physical separation in the fixture.

The opt-in `AcousticFamaInterface.protectedIdentity` profile adds
a four-byte header CRC to version-2 DATA. The radio supplies an
identity indication only when minimum SNIR stays above the threshold
through the PHY fields and the entire protected prefix, and that
prefix passes CRC and format checks. Whole-frame delivery still
requires the frame CRC and a successful reception. Clean version-2
DATA reaches the application. Late payload interference preserves
identity, while full overlap and a damaged prefix CRC suppress it.
The [MAC fixture](../../../../../tests/protocol/acousticfama/SlottedFama.test)
checks that the identity is associated with the active receiver grant,
and that the corrupted payload produces neither delivery nor ACK.

The private Slotted FAMA extension enables negative responses through
`AcousticFamaMac.negativeAcknowledgments` on both peers. It requires the
protected identity profile. A bit-error DATA frame can close its grant
and schedule one NACK only if the protected prefix matches the grant's
addresses, sequence and DATA slot and completes by the response cutoff.
The receive MTU also bounds the corrupt frame's eligible payload.
The NACK occupies the next eligible ACK slot and uses the same airtime.
The sender accepts it only inside the current addressed ACK window.
It charges the failed attempt to the existing retry budget and anchors
retry backoff at the original reservation end. A lost NACK falls back to
normal timeout. Foreign responses leave existing deferrals in place.

The debug and release fixtures check a NACK at 5 s after late DATA
interference, exhaustion at 5.45 s when no retry is available, a lost NACK
falling back to the 6 s timeout, no response after prefix interference,
no response for corrupt DATA above the receive MTU, and one successful
retry with a fresh RTS/CTS. A valid NACK with the
wrong exchange sequence leaves the subsequent ACK and delivery intact.

## Conservative synchronized round policy

The bounded alternative treats coincident and overlapping energy as
busy without estimating its multiplicity. A quiet decision requires
every sample in the observation window to be present and at or below
its quiet ceiling. Missing samples cause deferral whenever the
observed energy has not already established a busy round. Both busy
and incomplete outcomes wait a uniformly selected one to four
additional rounds. A quiet round advances to data at the next slot.

The oracle uses a 5 ms rectangular tone and a 105 ms synchronized round.
It assumes peer propagation delays in [10,100] ms and that a valid
in-band peer tone always exceeds the quiet ceiling at a listening node.
That makes the post-transmit interval [5,105) sufficient even for
arrivals at the maximum delay. The independent physical gate must
establish minimum propagation and detectability for the fixture.
The decisions do not read peer identities, positions or transmit counts.
A close, hidden, weak or unsynchronized peer outside that envelope
invalidates the quiet-round guarantee. The fixed backoff is a deliberate
departure from the paper's contender-count and spatial-advantage policy.
[Syed, Ye and Heidemann, §§II-B, III-A and III-B](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf)

The offline probe checks silence, both delay bounds, a coincident pair
and its identical single-source observation, off-band energy and a
half-duplex gap that masks a tone.

The [native observation fixture](../../../../../tests/module/AcousticToneObservation_1.test)
repeats those cases through the acoustic medium and the radio's
threshold listening decision. Polling every millisecond observes the
same five occupied ticks for the coincident pair and the single
stronger burst. The earliest and latest bursts occupy ticks 10–14 and
100–104. An off-band burst contributes no busy ticks. A longer own
transmission masks the earliest arrival, leaving the round incomplete.
The fixture uses GenericRadio bursts as controlled energy input and sets
the listener's packet sensitivity above those input powers. No bursts
reach its data gate. A production tone representation and the MAC
have separate production fixtures below.

### Receiver-local aggregate power

The same native fixture also checks the aggregate in-band power
available from `computeInterference` and `computeNoise` for one
nanosecond at each millisecond sample. It uses the noise model's
maximum power over that interval and samples only while the listener's
transmitter is idle. The observation path uses the listener's position
and band and the medium's aggregate. It reads no transmitter identity
or count. An independent spreading and absorption calculation checks
the expected power for every available sample, including the 1 fW
background and the off-band control.

At 120 m, the expected received power of a 1 µW burst is approximately
0.729528 nW above the background. Three five-millisecond bursts with
arrivals at 80, 82 and 86 ms produce these samples relative to the
start of the round.

| Sample ticks | Power above background |
|---|---:|
| 80–81 | 0.729528 nW |
| 82–84 | 1.459057 nW |
| 85 | 0.729528 nW |
| 86 | 1.459057 nW |
| 87–90 | 0.729528 nW |

The binary path sees one continuous busy episode. The power changes
expose the staggered onsets in this controlled case. Two fully
coincident 1 µW bursts and one otherwise identical 2 µW burst
still match the same expected power trace at every sample. When own
transmission covers ticks 5–14, the samples are unavailable, including
the entire earliest-arrival control. These results qualify the
receiver's aggregate power as an observable and leave general contender
counting gated. A boundary control adds two 5 ms bursts received at
equal power on successive intervals [80,85) and [85,90) ms. At 85 ms
one burst ends as the other begins, and the sampled power stays at
0.729528 nW above the background across the boundary. An onset counter
would observe one rising edge for two bursts even with these equal
received powers. General counting still needs a qualified observable
or an explicit policy for ambiguous rounds.
All nine native fixture cases passed in debug and release.
[Native observation fixture](../../../../../tests/module/AcousticToneObservation_1.test).

### Ambiguous rounds in the production policy

Any available in-band sample above the threshold establishes a busy
round. Missing samples without observed busy energy yield incomplete.
The policy reports quiet only when all required samples were available
and at or below the ceiling. At the phase boundary the MAC can send
only after quiet and when the data radio is ready. Both busy and
incomplete take the same one-draw deferral path. The observation
contract carries the round's start time and outcome.

The [native ambiguity controls](../../../../../tests/protocol/acoustic/tone-round-ambiguity.md)
exercise two coincident bursts, two adjacent bursts and a stronger
single burst through the production observer and the UDP MAC. They also
show that a later observable tone still establishes busy after an
earlier arrival was masked by local transmission. This qualifies the
existing binary policy for these cases. Inferring multiplicity would
need a new local observable and separate controls.

### Distinct-frequency pilot experiment

T-Lohi §II-A3 describes counting where concurrently sent tones reach
the receiver at distinct times. It gives a separate detection-only
example where tones collide at a receiver. Even a coherent receiver
cannot determine how many identical tones arrived at the same instant
with unknown gains. Two coincident half-amplitude, same-phase bursts
produce the same complex samples as one full-amplitude burst. Equal
gains with opposing phases yield the same samples as silence in the
ideal linear model. [Syed, Ye and Heidemann, §II-A3 and Fig. 1](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf)

The [offline pilot experiment](verify_tone_pilots.py) assigns each of
four fixture peers a distinct frequency. It uses ideal synthetic IQ at
8,000 samples/s, 40-sample rectangular envelopes, a single path with
constant complex gain, and sample-aligned arrivals from 10 to 100 ms.
Offsets of −1,200, −400, 400 and 1,200 Hz are relative to the 11.52 kHz
centre of the existing tone profile. Each peer sends at most one burst
per round. Received amplitudes are in the normalized interval
[0.5, 1.0], and complex noise magnitude is at most 0.02 per sample.

The receiver scans every possible 40-sample window for each pilot.
It compares the normalized magnitude of the complex projection to
0.25. It returns an incomplete observation if listening samples are
missing. It sees only the samples and the preassigned frequencies.
For a partial overlap of two pilots with frequency difference
`deltaF`, the absolute projection from a unit interfering amplitude
is bounded by `1 / (40 * abs(sin(pi * deltaF / 8000)))`. This follows
from the magnitude bound for a contiguous geometric sum. Summing the
three possible interferers and the bounded noise gives at most
0.224336 for an absent pilot. In a fully aligned window for a present
pilot, subtracting this same bound from the smallest allowed amplitude
gives at least 0.275664.

All 56 seeded runs matched the assigned active sets across silence,
both delay bounds, coincidence, adjacency, overlap and the allowed
amplitude spread. The largest observed absent score was 0.104708 and
the smallest present score was 0.497168. A single amplitude-5 pilot
added a false detection on a neighbour through leakage from a partial
window. A pilot of amplitude 0.20 fell below the threshold. Assigning
the same frequency to adjacent bursts produced only one detected
pilot. A half-duplex mask produced an incomplete result.

The [native module fixture](../../../../../tests/module/acoustic-pilot-observation.md)
uses production acoustic propagation and whole-frame radio arrival
events to start and stop test-local complex paths. An experimental
receiver consumes timestamped complex or unavailable samples and
validates epoch, cadence and gain reference before correlation. It checks 10 ms
of propagation over 15 m, 5 ms burst lengths and half-open sampling
boundaries at the radio. The listener's real transmit state masks
40 required samples in the half-duplex case. The first 13 controls
check the bounded pilot sets and scores,
the amplitude-5 false positive, the amplitude-0.20 miss, exact
same-frequency ambiguity and the incomplete result. The detector
receives only complex samples or missing entries and the fixed pilot
bank. Complex gains, noise and the sampling circuit remain fixture
inputs. Twenty further controls at fractional arrival phases, native
carrier offsets and synthetic echo delays qualify the fixed bank's
response. A noiseless 0.5-amplitude pilot at ±125 Hz scored 0.254750,
just above threshold. At ±150 Hz it was missed, and a +700 Hz shift
produced a detection on the neighboring pilot instead. An equal
opposing-phase echo at 19 samples suppressed the pilot, while the
21-sample delay permitted detection. The combined phase, frequency
and echo control also missed. Ten additional controls check gain
normalization and incomplete outcomes for missing, nonfinite,
mistimed and misconfigured samples, including normalization or correlation
overflow and a dropped message finalized by the receiver's round timer. Debug
and release each passed 86 runs across two seed sets with identical
reported scores.

This experiment qualifies a bounded private pilot observable. Its
frequency allocation, receiver sample access and amplitude bounds are
model assumptions. The rectangular envelopes specify an ideal test
input. The current aggregate-power port has no complex sample input.
The experimental receiver is selected by the native fixture. A
production profile needs a sample source, pilot assignment and a policy
for masked observations. Physical IQ acquisition,
spectral occupancy, empirical multipath and near–far behavior,
clock drift and receiver energy remain unqualified.

Run both offline controls from the repository root.

```sh
python3 doc/project/evidence/model/acoustic/verify_tone_observation.py
python3 doc/project/evidence/model/acoustic/verify_tone_pilots.py
```

## Production acoustic tone access

`AcousticTonePort` sends a 5 ms, 1 µW PHY pulse on the configured
tone band. Its default band is centered at 11.52 kHz with a 4.16 kHz
bandwidth and a −110 dBm energy threshold. It observes one receiver
listening interval at each millisecond from 5 through 104 and returns
a single outcome at 105 ms. Its configured local data radio masks a
sample while transmitting. The [port fixture](../../../../../tests/module/AcousticTonePort_1.test)
checks quiet, both propagation bounds, off-band data delivery, own
transmit masking and electrical state accounting. The synthetic
20 mW receive baseline incurs an additional 0.5 mJ for each 5 ms
pulse at 100 mW transmit power.

`AcousticToneAccessInterface` uses that port with a separate 25 kHz
data radio and the no-ACK AckingMac data frame. One slot begins with
a 105 ms contention phase. A contender transmits valid data at the
phase boundary after a quiet result when its data radio is available.
A busy or incomplete round skips a uniformly selected one to four
slot opportunities. The shared slot guard includes the contention
phase and a 100 ms propagation allowance. Queue semantics follow the
slotted acoustic baseline. A pending frame can wait through repeated
busy rounds until it gets a quiet opportunity or the MAC stops.

The [UDP protocol fixture](../../../../../tests/protocol/acoustic/TLohi.test)
traces exact data departures after a quiet decision, separation of
simultaneous contenders with independent RNG streams, and an offer
on the slot boundary. The restart control interrupts contention and
verifies delivery from a later slot. This profile requires a common ideal epoch,
peer delay within 10–100 ms and mutual tone detectability. Its channel
access rule uses binary energy and makes no multiplicity or fairness
guarantee under hidden terminals.
