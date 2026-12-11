Observation Forwarding over VDE-TER
===================================

An underwater sensor sends a UDP observation to a vessel by acoustic
radio. The vessel submits acknowledged VDE-TER short data to the base
station, which forwards the observation over UDP to the shore sink.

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
