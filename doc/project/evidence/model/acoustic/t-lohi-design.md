# T-Lohi detector qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U10](../../../../../plan/pending/u10-advanced-acoustic-mac.md)

The synchronized variant is the candidate for a first simulation because the common ideal epoch is already available in the acoustic fixtures. Its contention round is the maximum one-way propagation duration plus tone detection time. The round uses the number of detected competing tones. A model therefore needs a local observation that resolves multiple arrivals within the round. [Syed, Ye and Heidemann, §3.2.1](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf#page=4).

The U4 generic receive path supplies a listening decision and packet reception outcomes. A received-energy threshold cannot distinguish a coincident pair of equal-power tones from one tone with the same aggregate power. The half-duplex radio's packet receive path also does not produce observations while transmitting. The existing FAMA tests qualify local busy episodes and decoded frames only. [Generic listening decision](../../../../../src/inet/physicallayer/wireless/generic/GenericReceiver.cc#L50) · [FAMA evidence](slotted-fama-design.md).

C4 and C5 remain gated on a detector that can independently observe the intended tones, with a stated receive band, resolution, behavior during own transmission and electrical power. The first detector probe must drive two and three synthetic arrivals, compare separated and unresolved coincident arrivals, and preserve the distinct unresolved outcome. The medium's list of transmitter identities is simulation truth and would bypass the receiver observation. The numerical count and MAC experience depend on the qualified detector.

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
still need an end-to-end isolation and reservation test.
