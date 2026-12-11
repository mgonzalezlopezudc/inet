Observation Forwarding over VDE-TER
===================================

An underwater sensor sends a UDP observation to a vessel by acoustic
radio. The vessel submits acknowledged VDE-TER short data to the base
station, which forwards the observation over UDP to the shore sink.

.. figure:: media/vde-path.svg
   :align: center
   :width: 100%
   :alt: Message 92 travels to the base station and Message 13 returns to the ship.

   The ship receives the acknowledgment over VDE-TER. The base station
   sends the observation to the final sink over a separate UDP link.

Running the Showcase
--------------------

Enable ``MaritimeVdeGatewayShowcases`` and run from
``showcases/maritimegatewayvde``.

.. code-block:: sh

   inet --debug -u Cmdenv -c VdeTer -r 0..4

Open :download:`VdeTer.anf <../VdeTer.anf>` in the OMNeT++ IDE to chart
the gateway and final sink counters.

Results
-------

Each 24 s run submits one request, reports one successful TER
completion, and observes one distinct shore receipt. The base station
handoff and final UDP receipt are counted separately from the VDE
completion.

The README defines the gateway and shore counters.
:download:`README <../README.md>`
