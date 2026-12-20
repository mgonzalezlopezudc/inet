Underwater acoustic communication and JANUS
===========================================

For decades, underwater acoustic modems from different manufacturers spoke
incompatible proprietary waveforms: a naval AUV, a research glider, and a
harbor buoy operating in the same bay could not even announce their presence to
one another. **JANUS**—standardized by NATO as **ANEP-87 (Edition A, Version
1)**—is the first open, internationally standardized digital underwater
acoustic signaling protocol. Rather than chasing high bit rates, JANUS acts as
a universal "first-contact" hail and signaling layer in the **9.44–13.6 kHz**
band using Frequency-Hopped Binary Frequency Shift Keying (FH-BFSK), designed
for maximum robustness so diverse maritime assets can discover one another,
broadcast alerts, and negotiate higher-rate links.

How JANUS structures frames and channel access
----------------------------------------------

A JANUS baseline packet carries **64 logical bits** (56 payload bits plus an
8-bit CRC) and occupies a fixed **1.100 s** on the acoustic channel:

* **0.200 s preamble** for detection and synchronization.
* **0.900 s encoded data block** carrying 64 bits including the CRC.

Because underwater sound travels slowly and proprietary traffic may share the
same water, JANUS layers a careful listen-before-talk and reservation protocol
on top of that 1.1 s frame:

1. **Energy sensing in 100 ms windows:** :ned:`JanusMac` averages received
   in-band power over consecutive 100 ms intervals and compares each average
   against a background noise estimate.
2. **2.2 s initial listen:** Before ordinary transmission, a sender listens for
   at least 2.2 seconds (two full baseline frame durations) and applies guard
   time and backoff contention whenever the channel is busy.
3. **Repeat reservations:** A baseline packet can announce a scheduled repeat
   occurring **10.0 s** after the announcement starts. Every node that decodes
   the announcement marks that future interval locally busy—even though the
   water is completely silent during the intervening seconds.

.. figure:: maritime/janus-timeline.svg
   :width: 100%
   :alt: NATO JANUS ANEP-87 1.1 s baseline frame anatomy (0.2 s preamble + 0.9 s encoded payload) and single-repeat reservation timeline distinguishing energyBusy from accessBusy.

   Anatomy of a JANUS baseline frame and the single-repeat reservation
   exchange. At the listener, ``energyBusy`` tracks actual acoustic power in
   the water, whereas ``accessBusy`` also protects future intervals reserved by
   decoded repeat announcements.

Start with one reception
------------------------

Enable ``Janus`` and ``JanusExamples``, then run ``PointToPoint`` from
``examples/janus`` in Qtenv:

.. code-block:: sh

   cd examples/janus
   inet --release -u Qtenv -c PointToPoint -r 0

Keep the three distinct intervals clear as you watch the timeline: the initial
listen (**2.200 s**), the frame transmission (**1.100 s**), and acoustic
transit through water. Over a 150 m path at :math:`1{,}500\text{ m/s}`
(:math:`\tau = 0.100\text{ s}`), a packet departing at ``2.200 s`` reaches the
listener's hydrophone at ``2.300 s`` and finishes arriving—ready for CRC
verification—at exactly ``3.400 s``.

Under the hood, :ned:`AcousticRadioMedium` provides straight-line propagation at
configurable sound speed, spreading loss, center-frequency absorption, and
dimensional noise/interference. :ned:`JanusNode` assembles a traffic
application, a FIFO transmit queue, a half-duplex :ned:`JanusRadio` tuned by
default to the original JANUS band, and replaceable mobility.

At the physical layer, :ned:`JanusRadio` models receiver sensitivity,
reception arbitration, and minimum SNIR over the abstract 1.1 s frame. It
intentionally abstracts away raw FH-BFSK waveforms, frequency-hopping patterns,
convolutional coding, wake-up tones, extended cargo payloads, multipath
fading, and Doppler shifts. Equivalent transmit powers are referenced to the
configured path-loss reference distance—absolute transducer source levels,
micro-Pascal sound pressure calibration, and field modem range predictions lie
outside this packet-level model.

.. figure:: maritime/janus.webp
   :width: 90%
   :alt: Two outer transmitters send to a listener in the middle.

   ``SimultaneousStart`` in ``showcases/janus`` captured at ``2.3 s``. Both
   outer transmitters began sending at ``2.2 s``; their leading wavefronts
   arrive simultaneously at the central listener at ``2.3 s``, a full 1.1 s
   frame duration before the listener can evaluate the CRC.

Distinguish measured energy from logical reservations
-----------------------------------------------------

When debugging JANUS medium access, always inspect **both** ``energyBusy`` and
``accessBusy`` on the same node before blaming the transmit queue:

* ``energyBusy`` is true whenever the 100 ms averaged received power exceeds
  the background threshold—meaning sound energy is physically present in the
  water (even if the signal is undecodable noise or a collision).
* ``accessBusy`` is true whenever the node must defer transmission, including
  future intervals reserved by a decoded repeat announcement while the water is
  still completely quiet.

By default, :ned:`JanusMac` compares its 100 ms power average against a fixed
background estimate; make sure that estimate matches the integrated in-band
background power of your scenario. Alternatively, setting
``backgroundEstimationMode = "adaptive"`` enables automatic noise-floor
tracking: the MAC computes its initial baseline from 22 consecutive 100 ms
windows while access is pending, and updates subsequent eligible windows faster
during idle periods than during busy ones. Inspect the ``backgroundEstimate``
vector in the ``AdaptiveBackground`` example (which runs over stable synthetic
noise) to watch convergence.

Single-repeat reservations and emergency preemption
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enabling ``singleRepeatService`` on an original-band sender with fixed
background sensing grants one scheduled follow-up opportunity exactly **10.0 s**
after its baseline announcement starts. The reservation expires automatically
if access is busy at that instant or if the matching follow-up frame is absent.
If an **emergency** packet sits at the head of the FIFO queue while the radio
is free, it can cancel the pending repeat and bypass ordinary access; an
emergency queued *behind* another packet still waits its turn in FIFO order.

The ``examples/janus`` configurations exercise vertical delivery across a 150 m
depth gap, two-sensor contention, and mobile propagation. In ``SingleRepeat``,
enabling ``announceSingleRepeat`` directs the application to queue a baseline
announcement followed by its repeat; at seed 0, departures occur at ``2.2 s``
and ``12.2 s``. This timing, FIFO policy, and one-shot reservation lifetime
faithfully represent the simulator's service model for ANEP-87 Edition A
Version 1. Inspect radio events to verify propagation delays and the MAC's
``channelPower``, ``energyBusy``, and ``accessBusy`` vectors to audit access
decisions.

Choose a reception model
------------------------

For stochastic packet-loss studies, enable the optional ``JanusPer`` feature to
use :ned:`JanusPerNode` together with :ned:`AcousticPerMedium` and a phased
baseline PER profile and lookup table. The receiver renders a single
whole-frame decision across the modeled **0.2 s preamble** and **0.9 s encoded
data** phases, drawing packet-error probabilities from the configured table for
the abstract signal model.

See :doc:`ch-acoustic` for guidance on choosing between threshold and PER-table
receivers, explore the :docs:`JANUS showcases <showcases/janus/index.html>` for
worked experiments on sound speed, contention, mobility, and repeat scheduling,
and continue with :doc:`ch-observations` to turn validated JANUS receipts into
timestamped marine observations over UDP.

.. tip:: Why JANUS Carries Only 64 Bits

   JANUS trades raw throughput (~80 bps) for universal interoperability across
   modems from different vendors and high robustness in noisy, multipath ocean
   channels. Use JANUS for first-contact discovery, short distress/status
   alerts, and band-negotiation handshakes, then switch to higher-rate acoustic
   or optical bearers for bulk sensor payloads.
