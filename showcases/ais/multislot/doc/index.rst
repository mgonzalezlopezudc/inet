When One AIS Slot Is Too Small
==============================

A ship needs to broadcast a short application record. Another wants to send
a hundred bytes. If four isolated slots are free, can the second station
send immediately? The answer depends on how the bits are framed and where
the gaps occur. Follow AIS binary broadcast Message 8 from the application
to a remote receiver.

.. figure:: multislot.svg
   :width: 100%
   :alt: A 40-byte message spans two slots and a 100-byte message spans four. Four isolated slots cannot carry the longer burst.

   The colored spans show occupied slot intervals. The actual radio burst
   can end before the last boundary. The bottom row is an illustrative schedule.

A bit budget with overhead
--------------------------

At 9,600 bits/s a 26.667 ms slot corresponds to 256 bit periods. Forty bytes
already require 320 bits before adding a source identity, application
identifiers, framing or an error check. A hundred bytes require 800 bits.
Dividing by 256 and rounding up gives a lower bound of two and four slots
respectively. The bound happens to match these two transmissions. A
different bit pattern can require additional stuffing, so a payload length
alone is an incomplete airtime calculation.

A multislot message occupies a continuous burst. The receiver decodes one
Message 8. This differs from an application sending four independent
messages, each with its own chance of success. In the alternating schedule
in the figure, half the slots are free and the longest available run is one.

Begin with a short message
--------------------------

Run from ``examples/ais``. Keep the default seed set and time limits. The
last case runs for 4,632 simulated seconds to place the request next to a
particular position report.

.. code-block:: sh

   for c in BinaryBroadcast BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       inet --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

In the first log, locate the three submissions at 132, 137 and 146 s. The
transmitters are two vessels and a base station. Several receivers print the
same application data. Count unique broadcasts by source and submission
before comparing them with receiver observations. Request number 1 is local
to each sender.

Measure a single burst
----------------------

In the longer examples each application byte is the letter A, printed as
``41`` in hexadecimal. Count pairs of characters after ``data``. The
receiving application also prints the source identity, frequency, designated
area code (DAC) and function identifier (FI). These last two fields identify
the application format.

.. list-table::
   :header-rows: 1

   * - Access
     - Bytes
     - Start (s)
     - Radio end (s)
     - Receiver
   * - RATDMA
     - 40
     - 132.160000
     - 132.205833
     - Shore
   * - FATDMA
     - 100
     - 121.653333
     - 121.749167
     - Ship 0
   * - ITDMA
     - 40
     - 4627.813333
     - 4627.859167
     - Shore

Subtract the start from the radio end. The short pair occupies about 45.83
ms apiece, within a 53.33 ms allocation. The longer burst occupies about
95.83 ms within 106.67 ms. The receive log includes a few additional
microseconds of propagation. The radio times are also tabulated in
``examples/ais/README.md``.

Return to :doc:`../../access/doc/index` and compare the two 40-byte cases.
Their similar airtime hides very different waits for access.
