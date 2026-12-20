AIS and VDES on a shared radio
==============================

Which transmissions continue when satellite data traffic is switched off? Follow
three vessels sharing the VHF Data Exchange System (VDES) with routine Automatic
Identification System (AIS) reporting.

.. video:: ../vdes/integrated/doc/integrated-packets.mp4
   :width: 100%
   :align: center

``IntegratedVdes``, run 0. Watch the satellite and terrestrial transfers, then identify the AIS position
report and application-specific message (ASM) from ship 2.

What to watch
-------------

The satellite submits a downlink to ship 1 at 100 s. The first panel picks
up the exchange at 132.2 s, when ship 1 transmits a request. In the second
panel, ship 2 submits its ASM at 153 s but begins transmitting at 153.453 s.
Use transmission times to measure channel occupancy. The time since submission
also includes waiting for access.

Try the comparison
------------------

With the release build and the OMNeT++ and INET environments loaded,
start from the repository root.

.. code-block:: shell

   cd examples/vdes
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f omnetpp.ini -c IntegratedVdes \
       -r 0 --result-dir="$results"

Repeat with run 1. It disables the three extra data transfers together while
preserving AIS reporting and the ASM. This pair cannot isolate the effect of any
single transfer.

Explore :doc:`../vdes/integrated/doc/index` or :doc:`choose another demonstration <index>`.
