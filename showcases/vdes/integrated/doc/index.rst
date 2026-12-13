Four Radio Services in One Harbor
=================================

Three ships are reporting positions when a satellite has a large message for
one of them. A second vessel contacts shore and the third broadcasts harbor
conditions. Does enabling the extra data services displace routine reports?
Follow one harbor twice, using the same clock and fleet.

.. figure:: integrated.svg
   :width: 100%
   :alt: Timeline of a satellite short upload, a satellite downlink, a terrestrial message and an application-specific message with AIS reports continuing throughout.

   Time runs from submission to local completion. The long satellite request
   is still pending when the terrestrial and ASM requests finish.
   The bars include waits between radio bursts.

Separate four jobs
------------------

The VHF Data Exchange System (VDES) combines several services. The Automatic
Identification System (AIS) provides periodic vessel reports.
Application-specific messages (ASM) carry other broadcasts. Terrestrial VHF
data exchange (VDE-TER) connects a vessel with shore. Satellite VHF data
exchange (VDE-SAT) uses a separate access procedure with a satellite.

Overlapping application requests do not necessarily imply overlapping radio
signals. A pending transfer may be waiting for a grant or an acknowledgment.
A station also has to coordinate its own transmissions. To establish
interference you would need to follow the actual bursts, their frequencies
and their arrival times at a common receiver.

Keep a background workload
--------------------------

Open ``examples/vdes/omnetpp.ini``. The variable ``data`` enables three
requests together. Every ship retains its Class A AIS profile, and ship 2
submits the same ASM broadcast at 153 s in both runs.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 183-194

From ``examples/vdes`` run the pair. Run 0 enables the requests. Run 1
disables them.

.. code-block:: sh

   for r in 0 1; do
       inet --release -u Cmdenv -c IntegratedVdes -r "$r" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false \
           --result-dir="results/mix$r" > "mix$r.log"
       grep -E '(satApp|terApp|asmApp)\]' "mix$r.log"
       grep 'reportsTransmitted:count' results/mix$r/*.sca
   done

Trace the busy run
------------------

At 85 s ship 0 submits one byte to the satellite. The satellite receives it
at 91.527 s and the sender completes at 96.192 s. At 100 s the satellite
offers 1,800 bytes to ship 1. Look ahead to 182.992 s for receipt and
191.261 s for confirmation.

Inside that interval, ship 0 submits 13 bytes at 150 s. Shore receives them
around 150.733 s. Ship 2 submits its ASM request at 153 s and sees local
completion at 153.479 s. Match each request number with its module path.
Several independent senders use request 1.

Each vessel transmits 18 AIS reports in both runs and the shore counter
stays at 39. The ASM request actually finishes later in the control, at
154.013 s. One pair of schedules cannot establish a general advantage from
increasing traffic. The counts also leave reception quality open.

To isolate a single scheduling conflict, continue with
:doc:`../../sharing/doc/index`. To vary population instead, inspect
``VdesScalability`` in the same file. It pairs fleets of 10, 100 and 1,000
vessels with and without a shutdown at 75 s and restart at 87 s. Compare
runs at the same population first.
