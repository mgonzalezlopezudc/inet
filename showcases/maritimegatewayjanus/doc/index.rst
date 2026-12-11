JANUS Observations to Shore
===========================

A sensor 150 m below the surface sends JANUS baseline packets. The
buoy maps each validated receipt to a timestamped observation, hands it
to the gateway over UDP loopback, and forwards it over Ethernet.

.. figure:: media/janus-path.svg
   :align: center
   :width: 100%
   :alt: The buoy timestamps a JANUS receipt and queues it for Ethernet delivery.

   The inset shows the local UDP handoff at the buoy. The shore delay
   measurement starts here, after the acoustic transmission.

Running the Showcase
--------------------

Enable ``MaritimeJanusGatewayShowcases`` and run from
``showcases/maritimegatewayjanus``.

.. code-block:: sh

   inet -u Cmdenv -c JanusObservation -r 0

Results
-------

The buoy receives the two baseline packets at 3.4 s and 9.4 s. The first
observation waits for the wired service window to open at 4 s. The
second can be submitted immediately. The shore sink measures delay
from the buoy receipt timestamp.

The README gives the mapping and timestamp details.
:download:`README <../README.md>`
