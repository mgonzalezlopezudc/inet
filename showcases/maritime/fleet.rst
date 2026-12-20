An autonomous fleet recovers after lost bids
============================================

Three autonomous underwater vehicles (AUVs) must divide three tasks. Can they recover
if every peer bid is lost in the first round?

.. video:: ../maritimecooperation/doc/fleet-recovery.mp4
   :width: 100%
   :align: center

``FleetTaskRecovery``, run 0. Each pair of lines represents one broadcast to two peers. Times at the
receiving vehicles mark bids accepted by their applications. The replay gives
each step equal screen time.

What to watch
-------------

At 1, 1.5 and 2 s the vehicles transmit under high noise. None accepts a peer bid. At
3 s all hold position. The second round starts at 16 s. Count six accepted rows
before the decision at 18 s, when vehicles 0, 1 and 2 take tasks 0, 1 and 2
respectively.

.. _try-the-comparison:
.. _maritime-fleet-cmdenv:

Run the fleet in Cmdenv
-----------------------

Enable ``CooperativeUnderwaterNetworking`` with its dependencies and build
in release mode. Load the OMNeT++ and INET environments and start from
the repository root.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f fleet-tasks.ini -c FleetTaskRecovery \
       -r 0 --result-dir="$results"

Run FleetTaskAsymmetricLoss. Count vehicles that commit in the first round using
taskSelected. A value of −1 means hold. Use bidReceived to count accepted peer bids,
since raw UDP counts can include local copies.

To inspect the events behind the replay, append ``--record-eventlog=true``
and ``--eventlog-options=message,module`` to the simulation command.
In the results directory, compare the ``fleetBid`` wireless sends in the event
log with ``bidReceived`` and ``taskSelected`` in the vector file.

This configuration switches to scheduled acoustic noise. OMNeT++ reports
the inherited constant noise power setting as unused.

Explore :doc:`../maritimecooperation/doc/fleet-autonomy` or :doc:`choose another demonstration <index>`.
