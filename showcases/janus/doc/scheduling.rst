An announced JANUS repeat
=========================

Compare ``PointToPoint`` and ``SingleRepeat`` in the same 150 m vertical link.
At run 0, the regular source starts generating reports at 0 s and queues a new
one every 5 s. The repeat source queues one announcement and its follow-up at
0 s. The MAC observes the channel for 2.2 s before the announcement, then uses
Annex C index 35 to place the follow-up 10 s after the original departure.

.. list-table::
   :header-rows: 1

   * - Configuration
     - First two departures
     - First two deliveries at the buoy
   * - PointToPoint
     - 2.2 s and 7.2 s
     - 3.4 s and 8.4 s
   * - SingleRepeat
     - 2.2 s and 12.2 s
     - 3.4 s and 13.4 s

Both frames travel for 100 ms before reception starts. The buoy learns of the
repeat when the announcement finishes at 3.4 s and treats the predicted interval
from 12.3 s up to 13.4 s as occupied. The follow-up clears its schedule flag,
so it creates no additional predicted interval. The buoy delivers two packets
in the 30 s run.

.. code-block:: sh

   inet -u Cmdenv -c SingleRepeat -r 0 --cmdenv-express-mode=false

The sender's 22 access observations for the follow-up span 10.0–12.2 s. A busy
slot or a missing follow-up consumes the single opportunity. An eligible
FIFO-head emergency can cancel it. The original-band scenario uses fixed
background sensing. The ``AdaptiveBackground`` configuration demonstrates
estimation separately.
