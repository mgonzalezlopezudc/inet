Adapting Terrestrial VDE to Channel Quality
===========================================

A coast station and a ship have already agreed to exchange data. Can the
receiver use what it learns from the first transmissions to shorten the rest
of the transfer? Compare two deliveries of exactly the same application
data, first with a fixed format and then with feedback enabled.

.. figure:: adaptation.svg
   :width: 100%
   :alt: For a 16,000-byte upload the confirmation time drops from 20.093 to 10.493 seconds. For a 15,000-byte download it drops from 13.893 to 11.493 seconds.

   Elapsed time from submission to sender confirmation in run 0.
   The two directions have different payloads and schedules. Compare within each pair.

What the feedback controls
--------------------------

Terrestrial VHF data exchange (VDE-TER) carries a large application segment
through a sequence of radio transmissions. A Link ID selects a physical
transmission format. A better channel can support a format that carries more
useful data in an allocation. Switching formats requires agreement. The
receiver has to report what it observed and the sender needs an assignment
that permits the new format.

The INET model calculates a channel quality indicator (CQI) from the
received signal-to-noise-and-interference ratio. It accounts for the
bandwidth and symbol rate of the current mode. For a symbol-level ratio of
10 dB the model computes 40 + 4 × 10 = 80. At 11 dB the value becomes 84.
Each sample is limited to the range 0 to 255 and rounded. The rounded mean
guides the recommendation.

In ``VdeTerLinkQuality.cc`` a mean of at least 83 recommends Link ID 19.
Lower values recommend 17. Without usable samples the current format stays
in place. This threshold belongs to the functional model. It is not a
measured operating curve for a particular radio.

Keep the offered bytes fixed
----------------------------

The parent ``VdeTerControlled`` configuration uses different payload sizes.
Comparing it directly with the adaptive child would change both the work and
the policy. Start from the child twice and override just the mode switch.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 124-129

Run in ``examples/vdes``. Separate the result files because the
configuration name and run number are identical.

.. code-block:: sh

   for mode in false true; do
       inet --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

Read the two clocks
-------------------

Ship 0 submits 16,000 bytes at 35 s. Shore receives the fixed transfer at
54.613 s and the adaptive one at 45.013 s. In both runs confirmation follows
about 480 ms later. The gain at the receiving application is 9.6 s.

The coast station submits 15,000 bytes to ship 1 at 82 s. Reception moves
from 95.733 to 91.733 s, a saving of 4 s. Confirmation moves from 95.893 to
93.493 s, a saving of only 2.4 s. The last acknowledgment has its own
schedule. Earlier completion of the data leaves a longer wait for that
response.

Try a shorter upload in both runs. How much data remains when the first
recommendation can take effect? This explains why a change that helps long
transfers may have little impact on a short message.
