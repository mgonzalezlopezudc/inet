Underwater navigation and packet forwarding
===========================================

Can a more accurate position estimate reduce delivery? A relay uses depth-based
routing to decide whether it can advance a packet toward the surface.

.. video:: ../underwaterranging/doc/underwaterranging-packets.mp4
   :width: 100%
   :align: center

``DbrLive``, run 0. Follow the first two anchor exchanges. Compare observation 0 with observation 1
at the relay and at the sink.

What to watch
-------------

The first valid fix arrives at 2.562 s. The clip shows only the beginning of the run.
Across all four observations, only 1 and 3 arrive. Look for an available fix and a
sufficient depth advantage at each forwarding decision.

Try the comparison
------------------

With the release build and the OMNeT++ and INET environments loaded,
start from the repository root.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f omnetpp.ini -c DbrLive \
       -r 0 --result-dir="$results"

Compare DbrReplayBias with DbrLive. The biased depth delivers all four observations.
Delivery alone would reward an incorrect depth estimate. For a moving vehicle,
continue with :doc:`sensor fusion <../underwaterranging/doc/fusion>`.

Explore :doc:`../underwaterranging/doc/index` or :doc:`choose another demonstration <index>`.
