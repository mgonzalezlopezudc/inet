Four Radio Services in One Harbor
=================================

In a modern maritime harbor, multiple VHF Data Exchange System (VDES) services
operate side by side: three ships broadcast routine AIS position reports while a
satellite delivers a large message to one vessel, a second vessel contacts shore
over terrestrial VDE, and a third broadcasts harbor conditions via ASM. Does
activating these additional data services displace routine safety reporting?
This showcase follows the same harbor twice—under identical clocks and vessel
profiles—to observe how all four services coexist.

.. figure:: integrated.svg
   :width: 100%
   :alt: Timeline of a satellite short upload, a satellite downlink, a terrestrial message and an application-specific message with AIS reports continuing throughout.

   Time runs from submission to local completion. The long satellite request
   is still pending when the terrestrial and ASM requests finish.
   The bars include waits between radio bursts.

.. video:: integrated-packets.mp4
   :width: 100%
   :align: center

   ``IntegratedVdes``, run 0. Watch the satellite and terrestrial exchanges,
   then pick out the AIS and ASM broadcasts from ship 2.

Separate four jobs
------------------

ITU-R M.2092 integrates four complementary maritime radio services into a single
architecture:

* **AIS** (25 kHz) carries periodic vessel position and safety-of-navigation
  reports.
* **ASM** (16 kHz) offloads short application-specific broadcasts onto dedicated
  frequencies.
* **VDE-TER** (up to 100 kHz) provides high-rate, scheduled terrestrial links
  between vessels and coast stations (or peer-to-peer).
* **VDE-SAT** (50–100 kHz) extends data exchange beyond coastal range through a
  separate satellite access procedure.

Because a single ship shares onboard radio hardware across these services, its
equipment coordinator arbitrates simultaneous transmission requests using the
priority hierarchy :math:`\text{AIS} > \text{ASM} > \text{VDE-TER} > \text{VDE-SAT}`,
ensuring that routine safety reports retain precedence over lower-priority data
transfers.

It is equally important to distinguish overlapping *application lifetimes* from
overlapping *radio signals*. A long-running transfer spends most of its duration
waiting for scheduled grants, paging responses, or acknowledgments rather than
actively occupying the transmitter. Establishing actual RF interference requires
tracing individual bursts, their center frequencies, and their arrival times at
a common receiver.

Keep a background workload
--------------------------

Open ``examples/vdes/omnetpp.ini``. The ``data`` iteration variable switches the
three extra VDE transfers on or off together, while every ship retains its
Class A AIS reporting profile and ship 2 submits the same ASM broadcast at 153 s
in both runs.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 183-194

Run both configurations from ``examples/vdes``: run 0 enables the extra VDE-SAT
and VDE-TER requests, while run 1 serves as the baseline control with those
requests disabled:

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

In run 0, the VDE-SAT activity begins at 85 s when ship 0 submits a one-byte
uplink to the satellite; the satellite receives it at 91.527 s and ship 0
completes locally at 96.192 s. Shortly afterward, at 100 s, the satellite
initiates an 1,800-byte downlink to ship 1, which is delivered at 182.992 s and
confirmed at 191.261 s.

While that satellite downlink is still in flight, terrestrial and ASM exchanges
run concurrently: ship 0 submits 13 bytes over VDE-TER at 150 s (received at
shore around 150.733 s), and ship 2 submits its ASM broadcast at 153 s (completing
locally at 153.479 s). When reading the trace, always match each request ID with
its full module path, since independent senders each number their own requests
starting at 1.

Comparing the two runs confirms that routine AIS reporting is undisturbed: each
vessel transmits 18 AIS reports in both runs, and the shore reception counter
remains steady at 39. Interestingly, ship 2's ASM request finishes slightly
later in the control run (at 154.013 s) due to slot timing; a single schedule
pair cannot establish a general benefit from higher traffic, and raw transmission
counts alone do not characterize reception quality.

To isolate a single cross-service scheduling conflict in detail, continue with
:doc:`../../sharing/doc/index`. To explore fleet-size scaling instead, inspect
``VdesScalability`` in ``examples/vdes/omnetpp.ini``, which pairs fleets of 10,
100, and 1,000 vessels with and without a coast-station shutdown at 75 s and
restart at 87 s—comparing runs at the same fleet size first.
