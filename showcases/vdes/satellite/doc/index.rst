Satellite Discovery, Paging and Data Transfer
=============================================

Imagine a ship with a report ready to send and a satellite with a
message for that ship. How do they find each other? In satellite
VHF data exchange (VDE-SAT), a broadcast bulletin tells listening
ships how to access the service. A page alerts a particular ship
to waiting traffic. The experiment follows both directions of the
exchange, starting with the pair of radio channels used for discovery.

Three vessels listen for the satellite bulletin on pair A. In run 0 the
prescribed satellite track has line of sight to the ships. In run 1 the
track lies on the opposite side of Earth. The same applications submit
an uplink to the satellite and a separate downlink to ship 1 in both runs.

.. figure:: exchange.svg
   :width: 100%
   :alt: Satellite to Ship 0, Bulletin on pair A. Ship 0 to Satellite, 1,500-byte upload. Satellite to Ship 1, 2,200-byte download.

   Read each arrow in its own direction. Ship 2 also listens for the bulletin.
   The two data segments belong to independent applications.

Why a blocked path produces two different failures
--------------------------------------------------

Discovery is a prerequisite for the uplink. The vessel first needs
the satellite's bulletin to learn how to ask for service. Only then
can it request a resource, receive a grant and send data. The downlink
begins with the satellite trying to reach a particular vessel. Paging
gives that vessel an opportunity to respond before data transfer.

The geometry controls whether the participants can hear one another.
Imagine drawing a straight line between their Earth-centered positions.
When it cuts through Earth, the modeled direct path is blocked. In
that case a ship can already know at submission that it lacks access.
The satellite must still wait through its response opportunities to
discover that its pages went unanswered.

**Estimate the waiting time.** In the visible run the uplink application
submits at 64 s and the first data fragment starts at 94.400 s.
That is 30.4 s before any payload transmission. The subsequent transfer
takes about 0.55 s to reach complete delivery. Most of the elapsed
time is explained by scheduled access, even with an unobstructed path.

Building a visible pass and a blocked control
---------------------------------------------

For a ship at sea the nearest land station may lie outside radio
range. A satellite adds a different access procedure and a path
whose visibility changes with the platform's position. Here we
replace a full orbit with two prescribed tracks. This lets us ask
a specific question. Does the receiver's view of Earth explain
why two identical application requests end differently?

The topology uses Earth-centered, Earth-fixed coordinates, in meters.
The ship is near x = 6,378,137 m. On the visible track the satellite
starts at x = 6,978,137 m, directly above the first ship. On the
blocked track the sign of the satellite's x coordinate is reversed.
Both tracks change y by 20 km over 240 s. The Qtenv icon stays in the
sky region of the drawing in either case. Inspect the trajectory
parameter for the physical position.

The initial visible slant range is about 600 km. At radio propagation
speed the one-way trip takes roughly 2 ms. This order of magnitude
is useful when interpreting the seconds-long gaps below. An access
schedule can dominate the latency even on a satellite link.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 94-100

Read the application logs in both directions
--------------------------------------------

The satellite first distributes a bulletin in fragments. The
vessel needs enough of it to identify an access opportunity. Look
for a resource request from ship 0, a grant from the satellite and
the first data burst in that order. The receiver reassembles the
1,500 bytes. At 94.954 s the satellite application has them. The
ship receives its successful completion at about 101.192 s. The
difference of roughly 6.24 s belongs to the rest of the exchange.

A separate application on the satellite submits 2,200 bytes at
106 s for ship 1. The satellite pages the intended receiver. A
response shows that the ship heard the page and can participate.
Only then does the sequence of data bursts deliver the segment.
Look at the receiver identity as well as the request number.
The ship and the satellite each start their own request numbering.

For the blocked case, locate the first event that disappears in
each direction. On the uplink the ship lacks the information to
start. On the downlink the satellite still transmits pages. Even
though neither application receives data, only one of the senders
spends most of the experiment waiting for a response.

Run the showcase
----------------

From ``showcases/vdes``, run both tracks.

.. code-block:: sh

   inet --debug -u Cmdenv -c SatelliteTransfer -r 0
   inet --debug -u Cmdenv -c SatelliteTransfer -r 1

.. figure:: qtenv.webp
   :alt: Qtenv shows the satellite and three vessels in the visible-track run.

   The ``SatelliteTransfer`` run 0 setup in Qtenv.

Results
-------

In the visible run, the satellite sends its first six bulletin fragments
starting at 59.998 s. The ship requests resources at 76.800 s, the
satellite grants them at 81.598 s, and the first Link ID 21 fragment
starts at 94.400 s. The satellite delivers the complete 1,500-byte
segment at 94.954 s. For the downlink, paging starts at 122.398 s, the
ship responds at 136.800 s, and four Link ID 25 bursts deliver 2,200
bytes by 207.192 s. The last acknowledgment confirms the transfer at
215.461 s.

In the blocked run the ship has no usable bulletin when its application
submits the uplink at 64 s, so it reports no access. The satellite sends
two pages, at 122.398 and 160.798 s. With no ship response, the downlink
finishes with a timeout at 201.469 s. The receive path uses ECEF
visibility and one-way propagation. The transmission log and
application delivery log provide separate observations.

.. figure:: request-latency.png
   :alt: Both visible transfers deliver, while the blocked uplink fails at submission and the blocked downlink times out after about 95 seconds.

   Elapsed time from submission to delivery and sender outcome for both
   directions. The missing delivery markers in the blocked run represent
   requests that never delivered a complete segment.
   See :ref:`vdes-showcase-figures` for the plot commands.
