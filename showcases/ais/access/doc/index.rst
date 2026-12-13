How Ships Reserve Radio Time
============================

Two vessels have a message ready. A third has already announced when it will
speak. What does an idle channel tell the first two? Very little about the
future. In the Automatic Identification System (AIS), stations build a local
picture of which future slots other transmitters intend to use. This
experiment follows three ways of finding space for a binary broadcast.

.. figure:: access.svg
   :width: 100%
   :alt: Three slot maps show a free candidate, a repeating shore reservation and an announced future transmission.

   Each square represents one slot on a single channel. The gaps compress time.
   Read the rows independently. Only the last row needs an earlier vessel report to point to the data.

Read a minute as a schedule
---------------------------

Divide one minute on one AIS channel into 2,250 slots. Each lasts 26.667 ms.
A receiver can use a decoded announcement to mark several future slots busy.
It may miss an announcement because of range or interference, so two
stations can disagree about the same slot. A reservation is useful
information, never a guarantee of reception.

**Random access (RATDMA).** A Class A vessel has a message ready at 132 s.
It looks for a suitable run of slots using its local information. In this
example the first transmission starts 160 ms later. That is six slot
intervals after submission. The measured delay includes the choice of
opportunity.

**Fixed access (FATDMA).** A base station announces a repeating block in
Message 20. The configured block starts at slot 12, covers five slots and
repeats every 25. On the advertised channel this pattern sets aside 5/25 of
the slots while active. Other stations can learn about a reservation even
when the owner leaves a particular occurrence silent.

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 84-86

**Incremental access (ITDMA).** A Class B self-organizing vessel uses a
position report, Message 18, to point to a later transmission. In the
supplied run the increment is 28 slots. Multiply by 60/2250 to predict a gap
of 746.667 ms. Add that interval to 4627.066667 s and look for the
transmission at 4627.813333 s.

Test the prediction
-------------------

From ``examples/ais`` with INET built in release mode, run the three
configurations with seed set 1. The log prefix identifies the station that
owns each request.

.. code-block:: sh

   for c in BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       inet --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

Read ``Submitted``, ``result 0`` and ``Received`` in order. The middle line
is the local handoff to the radio. In the fixed case it occurs at 121.653333
s. A vessel receives the broadcast around 121.749171 s. If you measured only
the time between those two lines you would miss the wait from 121 s.

Change a single choice
----------------------

Rerun the incremental case with
``'--*.ship[0].mac.preferReservedBroadcastAccess=false'``. Keep the seed and
submission time. The request lands just before the original carrier report,
so even a small change in timing can change the access path. Look for an
earlier random-access opportunity. Can you infer the access method from the
payload alone?

Continue with :doc:`../../multislot/doc/index` to see why counting free
slots can still overestimate capacity.
