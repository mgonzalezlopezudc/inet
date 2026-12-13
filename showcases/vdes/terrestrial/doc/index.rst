From Shore-Controlled VDE to Autonomous Access
==============================================

How do ships agree on when to transmit when instructions from shore
stop arriving? In terrestrial VHF data exchange (VDE-TER), a coast
station can publish a map of transmission opportunities. Each ship
keeps a local copy. A lifetime on that copy lets the ship decide
when the coast station's instructions have grown stale.

A shore station advertises a terrestrial bulletin with a one-minute
lifetime. One vessel begins a large upload while that bulletin is valid.
After expiry a second vessel starts a separate ship-to-ship transfer on
the autonomous upper-leg map. All stations stay at their starting
positions so that the bulletin expiry controls the change in access.

.. figure:: exchange.svg
   :width: 100%
   :alt: Shore to Ship 0, Bulletin and grant. Ship 0 to Shore, 60,000 bytes offered. Ship 1 to Ship 0, 1,400 bytes from ship 1.

   Ship 0 starts as a client of the coast station. After the bulletin expires it
   becomes the receiver of a new peer transfer.

A bulletin is a time-limited map
--------------------------------

Several vessels can hear the same shore station. A common map lets
them identify where to ask for resources and which transmissions the
station has authorized. A request expresses demand. A grant assigns
an opportunity to serve it. A large application segment may need
many bursts before its receiver has all the pieces.

Treat the bulletin's expiry as a limit on the remaining service time.
At 35 s the first minute has only 25 s left. To move 60,000 bytes
in that interval would require an average of 19.2 kbit/s of useful
payload across the entire interval, including time spent waiting for
grants. A high bit rate during an individual burst alone cannot ensure
completion.

After expiry the vessels can use the autonomous map to coordinate a
new transfer. Follow the destination address as well as the time.
The 1,400-byte peer segment has a new sender and recipient. Its
successful receipt does not complete the earlier upload to shore.

From application segment to radio bursts
----------------------------------------

Terrestrial VHF data exchange (VDE-TER) lets devices transfer
application data in transmission opportunities shared with other
stations. In this example the shore station coordinates the first
exchange. The second takes place between vessels after the map
distributed by shore is no longer valid.

An application submits a **segment** with a destination and length.
An allocated transfer asks for channel resources. Data can then be
carried in fragments across several bursts. The receiving application
is interested in a complete segment. The sending application also
needs the service to report how its request ended. Watch for both
events because a receiver may finish before the sender learns the
outcome.

In the coastal network, ``ship[0]`` has identity 244001001 and
the shore station has identity 244000001. The second ship uses
the first ship's identity as its destination. Ship 2 participates
in the network without submitting either application transfer.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 55-68

Why use two different segment sizes?
------------------------------------

A short upload could finish comfortably within the lifetime of the
bulletin. Here the large upload keeps the request active through
the expiry boundary. Inspect data bursts between 35 and 60 s.
Seeing some RF traffic confirms that access began. Look separately
for a complete 60,000-byte segment at shore. There is no such
delivery before the request terminates.

For the second transfer start a fresh stopwatch at 72 s. This
request uses autonomous access. The participating vessels exchange
the information needed to coordinate a peer transmission on the
upper leg. The 1,400-byte segment is small enough to complete in
the available opportunities. Subtract the receipt time below from
the confirmation time. The difference is about 1.28 s during which
ship 0 already has the payload but ship 1 still awaits confirmation.

**Change one thing at a time.** To investigate the lifetime,
keep the first segment size fixed and extend the bulletin lifetime.
Check that the station still has a valid map at 60 s. This change
also affects the conditions of the second request at 72 s, so
interpret the first exchange in isolation. To investigate load,
restore the one-minute lifetime and reduce only the upload size.
Compare the number of bursts required before expiry.

Run the showcase
----------------

From ``showcases/vdes``, run the seed set 1 scenario.

.. code-block:: sh

   inet --debug -u Cmdenv -c TerrestrialCoverage -r 0

.. figure:: qtenv.webp
   :alt: Qtenv shows a coastal station and three vessels.

   The ``TerrestrialCoverage`` run 0 setup in Qtenv.

Results
-------

.. list-table::
   :header-rows: 1

   * - Simulation time (s)
     - Observation
   * - 35.000
     - Ship 0 submits a 60,000-byte segment to shore.
   * - 60.000
     - The shore bulletin expires. Ship 0 reports its request interrupted.
   * - 72.000
     - Ship 1 submits a fresh 1,400-byte segment to ship 0.
   * - 77.893
     - Ship 0 delivers the complete peer segment.
   * - 79.173
     - Ship 1 reports successful completion.

Compare the shore grant and data RF before expiry with the peer
announcement, grant and data RF after expiry. This scenario uses an
application-selected peer destination for the second exchange. The
interrupted shore request terminates at the first bulletin's expiry.

.. figure:: request-latency.png
   :alt: The shore request is interrupted after 25 seconds. The peer receives the segment after 5.893 seconds and the sender confirms after 7.173 seconds.

   Elapsed time from each application submission to its sender outcome.
   The peer segment is delivered before confirmation. The interrupted
   upload produces no complete segment at shore.
   See :ref:`vdes-showcase-figures` for the plot commands.
