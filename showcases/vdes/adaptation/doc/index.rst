Adapting Terrestrial VDE to Channel Quality
===========================================

When a coast station and a vessel have already established a terrestrial VHF
Data Exchange (VDE-TER) session, can the receiver use channel measurements from
early bursts to accelerate the remainder of the transfer? This showcase answers
that question by comparing two deliveries of the exact same application
payloads—first with a fixed physical transmission format, and then with
closed-loop link adaptation enabled.

.. figure:: adaptation.svg
   :width: 100%
   :alt: For a 16,000-byte upload the confirmation time drops from 20.093 to 10.493 seconds. For a 15,000-byte download it drops from 13.893 to 11.493 seconds.

   Elapsed time from submission to sender confirmation in run 0.
   The two directions have different payloads and schedules. Compare within each pair.

.. video:: adaptation-packets.mp4
   :width: 100%
   :align: center

   ``VdeTerRateAdaptation``, run 0. Compare the last two selected Link ID 17
   bursts with the first Link ID 19 burst. The radio sends more bits in the
   same time.

What the feedback controls
--------------------------

Under ITU-R M.2092, VDE-TER transfers large application segments across a
sequence of scheduled radio bursts. A coast station advertises a bulletin board
of channel opportunities and issues explicit resource grants that govern when
and how each burst is transmitted. Every grant carries a **Link ID** that
selects the physical modulation, coding, bandwidth, and payload capacity per
time slot.

In this scenario, link adaptation switches between two 100 kHz formats operating
at 76,800 symbols/s: **Link ID 17**, which carries 234 information bytes per
single-slot burst, and **Link ID 19**, which carries 702 information bytes per
slot—three times the useful payload in the same airtime. Upgrading to the
higher-capacity format requires closed-loop agreement: the receiver measures the
link on incoming bursts and reports its recommendation, and the scheduler then
issues subsequent grants that permit the new Link ID.

To quantify link quality, the INET model converts the mean received
signal-to-noise-and-interference ratio (:math:`\overline{\mathrm{SNIR}}`) of
each burst into a symbol-level SINR (in dB) using the active mode's channel
bandwidth :math:`B` and symbol rate :math:`R_s`, and then maps it to an integer
Channel Quality Indicator (CQI) in the range :math:`[0, 255]`:

.. math::

   \mathrm{SINR}_{\mathrm{sym}} = 10 \log_{10}\!\left(\overline{\mathrm{SNIR}} \cdot \frac{B}{R_s}\right),
   \qquad
   \mathrm{CQI} = \operatorname{round}\!\left(\operatorname{clamp}\!\left(40 + 4\,\mathrm{SINR}_{\mathrm{sym}},\, 0,\, 255\right)\right).

For example, a symbol-level SINR of 10 dB yields :math:`40 + 4 \times 10 = 80`,
whereas 11 dB yields 84. The receiver tracks the rounded mean across collected
samples to guide its format recommendation.

In ``VdeTerLinkQuality.cc``, a rounded mean CQI of at least 83 recommends
Link ID 19, while lower values recommend Link ID 17; if no usable samples have
been collected yet, the current format remains unchanged. Note that this
threshold belongs to the functional signaling model rather than a measured
operating curve for a specific hardware transceiver.

Keep the offered bytes fixed
----------------------------

The parent ``VdeTerControlled`` configuration uses different payload sizes, so
comparing it directly with the adaptive child would confound changes in workload
with changes in adaptation policy. To isolate the effect of feedback cleanly,
run ``VdeTerRateAdaptation`` twice with identical payloads and override only the
``adaptiveMode`` switch.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 124-129

Execute the pair from ``examples/vdes``, directing each run to its own result
directory so the identical configuration name and run number do not overwrite
each other:

.. code-block:: sh

   for mode in false true; do
       inet --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

Read the two clocks
-------------------

On the uplink, ship 0 submits 16,000 bytes at 35 s. With a fixed format, shore
receives the complete segment at 54.613 s; with adaptation enabled, reception
moves forward to 45.013 s, saving 9.6 s at the receiving application. In both
runs, sender confirmation follows roughly 480 ms later (dropping from 20.093 s
to 10.493 s elapsed).

On the downlink, the coast station submits 15,000 bytes to ship 1 at 82 s.
Adaptation advances delivery from 95.733 s to 91.733 s—a 4 s improvement—yet
sender confirmation moves only from 95.893 s to 93.493 s, a saving of 2.4 s
(13.893 s down to 11.493 s elapsed). Because the final acknowledgment rides on
its own scheduled return opportunity, finishing the data bursts earlier can
leave a longer wait before that acknowledgment slot arrives.

As a follow-up experiment, repeat both runs with a much shorter upload and
inspect how many bytes remain by the time the first CQI recommendation takes
effect. You will see directly why closed-loop rate adaptation delivers dramatic
gains on bulk transfers while having little impact on short messages.
