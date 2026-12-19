From an Underwater Sensor to Shore
==================================

Which hop actually makes a subsea observation grow old? Follow sequence 1 from
source 42: the seabed sensor creates it at 4.430 s, the surface gateway
receives it just 1.255 s later at 5.685 s, yet the shore application does not
see it until 14.002 s.

.. figure:: figures/route.svg
   :width: 100%
   :alt: Acoustic packets pass through a depth-based relay. At the gateway the data enters two scheduled bundle links to shore.

   Two distinct relays govern the observation's fate: an underwater relay that
   requires a valid depth fix, and a DTN bundle relay that requires an open
   contact window. Depths are labeled in meters; the diagram is schematic.

.. video:: scheduledobservation-packets.mp4
   :width: 100%
   :align: center

   ``DbrLive``, run 0. Samples 1 and 3 arrive at the surface four seconds
   apart. The two scheduled bundle transfers reduce the gap to 100 ms at
   shore.

The First Relay Decides What Survives
-------------------------------------

The seabed sensor generates four synthetic observations at 2.430, 4.430, 6.430,
and 8.430 s. Because the direct acoustic link to the surface is too weak,
packets must ascend via Depth-Based Routing (DBR) through an intermediate relay
at 11 m depth. DBR forwards a packet only when the relay has a valid
localization estimate :math:`\hat{z}_{\text{relay}}` showing positive upward
progress toward the surface:

.. math::

   \Delta z = z_{\text{sender}} - \hat{z}_{\text{relay}} > 0

Here, the ranging exchange runs on a separate acoustic medium from the
observation traffic. The first observation (2.430 s) arrives before the relay
acquires its initial fix, and an anchor outage interrupts the fix during the
third observation (6.430 s)—leaving only sequences 1 and 3 to reach the
surface.

.. figure:: figures/qtenv-scheduledobservation.png
   :align: center
   :width: 580px
   :alt: Qtenv view of ScheduledObservation showing source, relay, shore, anchor[2], acousticMedium, rangingMedium, recorder, configurator, and the scenario manager.

   The ``ScheduledObservation`` topology in Qtenv. Separate
   ``acousticMedium`` and ``rangingMedium`` modules decouple observation
   traffic from localization ranging, while the scenario manager schedules the
   anchor outage.

When each surviving observation enters the surface gateway, the gateway
encapsulates it into a DTN bundle while preserving its *original* subsea
creation timestamp. Every record still expires 30 s after creation regardless
of how long it spent underwater.

The Second Relay Decides When to Send
-------------------------------------

.. figure:: figures/contacts.svg
   :width: 100%
   :alt: Sequence 1 reaches the gateway at 5.685 s and sequence 3 at 9.685 s. Both wait for the first contact at 11 s and the second at 14 s.

   Blue marks the underwater acoustic journey, teal marks waiting at the
   gateway, navy begins at the first bundle submission, and orange squares mark
   shore delivery. Shaded bands show the two scheduled contact windows.

Both surviving observations wait at the gateway until the first DTN contact
opens at 11 s, where they depart 100 ms apart. They wait once more at the
bundle relay until its shoreward contact opens at 14 s. Although sequence 3 was
generated 4 s later than sequence 1, it reaches shore only 0.1 s later—yielding
an end-to-end age of **5.672 s** compared with **9.572 s** for sequence 1. A
shared contact window naturally compresses inter-arrival spacing.

Changing Packet Format at the Surface
-------------------------------------

In this network, the node named ``sink`` serves a dual role: it is the sink of
the underwater DBR network and the origin of the shoreward DTN bundle transfer.
Expanding ``sink`` in Qtenv reveals ``MarineDbrObservationAdapter`` handing
each decoded underwater identity to ``MarineDtnMultiBearerGateway`` on the same
host, which queues the observation before offering it to the local bundle
agent.

The underwater source advertises a depth of 12 m, the relay estimates 11 m
(:math:`\Delta z = 1\text{ m}` of upward progress), and the surface-side node
sits at 10 m. Because those vertical steps are intentionally tight, even a
modest localization error eliminates positive progress—and with no direct
acoustic link available, missed observations have no fallback path.

Throughout the entire journey, *(source ID, sequence number)* identifies the
observation and the original creation timestamp travels inside the payload.
Sequence 1 therefore expires at :math:`4.430 + 30 = 34.430\text{ s}` even
though it reached the surface at 5.685 s. Resetting the 30 s lifetime at the
gateway would silently grant every bundle an extra underwater grace period.

Reading the Contact Plan Before the Capture
-------------------------------------------

.. literalinclude:: ../contacts.csv
   :language: text

The contact plan defines directed transmission opportunities between bundle
endpoints. Notice two independent decisions: the gateway may hand a record to
the local bundle agent while the outgoing contact is still closed, whereas the
convergence layer decides when it is permitted to transmit the serialized
bundle to the next hop.

With 0.1 s pacing at both bundle agents, the two bundles leave the gateway at
11.0 s and 11.1 s, buffer at the relay between windows, and depart again on the
14 s contact. Only when the shore application registered at ``dtn://shore/app``
decodes the observation is the journey complete. When inspecting captures,
group events by observation identity first and by node second—sorting purely by
timestamp can make sequence 3's departure look like the next hop of sequence 1
when both leave in rapid succession.

Which Improvement Reaches Shore Sooner?
---------------------------------------

Decompose sequence 1's 9.572 s total age into its constituent intervals:

.. math::

   D_{\text{e2e}}
   = \underbrace{(5.685 - 4.430)}_{\text{acoustic } 1.255\text{ s}}
   + \underbrace{(11.000 - 5.685)}_{\text{gateway wait } 5.315\text{ s}}
   + \underbrace{3.002}_{\text{DTN transfer \& relay wait}}
   = 9.572\text{ s}

Now ask where engineering effort pays off. Speeding up the underwater acoustic
link by 0.5 s—without changing the 11 s contact—merely transfers that 0.5 s
into a longer wait at the gateway, leaving shore delivery unchanged. Advancing
the first contact alone may simply shift the wait onto the second relay.
Reducing delivery age requires identifying the **last contact window that
constrains arrival** and verifying that upstream hops can feed it in time.

Conversely, adding just enough underwater delay to push arrival past the close
of the first contact forfeits the entire opportunity. On scheduled links, a
mean hop delay says very little about end-to-end timeliness near a window
boundary.

Removing One Prerequisite at a Time
-----------------------------------

Enable ``ScheduledObservationShowcase``, build INET, and run from
``showcases/scheduledobservation``. Each 40 s run uses seed set 0 so every
observation's 30 s deadline elapses cleanly:

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrLive NoRelay NoFix; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 summarize.py "$runs"

``DbrLive`` delivers 2 of the 4 offered observations. ``NoRelay`` disables
underwater forwarding and ``NoFix`` prevents the four-anchor localization fix;
both controls record zero gateway arrivals and zero shore deliveries,
underscoring that no DTN contact plan can rescue observations that never reach
the surface.

Inspecting Ranging, DBR, and DTN Packets in Qtenv
-------------------------------------------------

Run ``DbrLive`` in Qtenv to ``15 s`` to observe the concurrent ranging
exchanges, underwater DBR broadcasts, and scheduled DTN bundles in Qtenv's
packet log:

.. figure:: figures/qtenv-scheduled-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DbrLive at 15 s showing synthetic ranging request and reply messages between relay and anchor[0..3] alongside the underwater-to-shore topology.

   Live Qtenv view of ``DbrLive`` at ``15 s``. The bottom packet log captures
   the sequential ``synthetic ranging request`` and ``synthetic ranging reply``
   exchanges (``relay <-> anchor[0..3]``, events ``#900`` and ``#916``) that
   maintain the relay's live depth estimate while the separate data medium
   carries DBR observations upward to ``sink``, ``dtnRelay``, and ``shore``.

See :doc:`../../underwaterranging/doc/index` for localization timing,
:doc:`../../dtncollection/doc/index` for DTN contact expiry, and the
:download:`reproduction notes <../README.md>` for details of the generated
channel.
