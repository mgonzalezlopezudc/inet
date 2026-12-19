Controlling AIS Traffic from Shore
==================================

In an eight-minute harbor run, a Class A vessel transmits 42 position reports
on its own—but after the shore base station issues two management commands,
that same vessel transmits 69 times. Which command actually drove the
increase? To answer cleanly, start at the transmitter's own MAC counter rather
than a distant receiver, where an omitted transmission and a lost radio burst
are indistinguishable.

.. figure:: control.svg
   :width: 100%
   :alt: Ship 0 transmits 42 times with neither command or Message 22 alone, and 69 times whenever Message 16 is present.

   Run 0, seed set 1, 480 s, measured at the ship MAC. Separating the two
   commands into single-intervention controls reveals an effect that is hidden
   in the combined run.

.. video:: control-packets.mp4
   :width: 100%
   :align: center

   ``ShoreControl``, run 0. Compare ship 0’s reporting intervals after Message
   16 and after Message 22. The animation selects bursts around each command.

Two ways to influence a fleet
-----------------------------

Under normal autonomous operation, an AIS transceiver selects its own
reporting interval according to its vessel class, speed, and course changes.
Shore authorities can override that behavior in two complementary ways:

* **Assigned mode (Message 16)** addresses specific stations by MMSI and
  instructs them to adopt a prescribed reporting rate or slot offset, directly
  altering how many slots they demand per minute.
* **Channel management (Message 22)** defines geographic regions and assigns
  operating frequencies or transmit power within them, which can redirect where
  receivers must listen even when total transmission counts remain unchanged.

Open ``examples/ais/omnetpp.ini`` to inspect the harbor geometry. Three ships
sit 1,200 m north of the origin at different east-west offsets: ship 0 is a
Class A vessel, ship 1 is Class B self-organizing (SO), and ship 2 is Class B
carrier-sense (CS).

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 28-36

The ``ShoreControl`` configuration adds two commands on channel A: a
Message 16 position-rate assignment scheduled at 86 s, followed by a regional
Message 22 at 130 s. The hexadecimal strings in the INI file define logical
AIS messages—the base station must still transmit each burst over the air, and
each vessel must successfully decode a command before its MAC applies it.

Separate the two interventions
------------------------------

From ``examples/ais``, run the uncommanded baseline (``MixedFleet``), the
combined ``ShoreControl`` scenario, and two single-command variants extracted
directly from the same configuration. Writing each run into its own
subdirectory prevents the three ``ShoreControl`` executions from overwriting
one another's scalar files.

.. code-block:: sh

   out=$(mktemp -d)
   inet --release -u Cmdenv -c MixedFleet -r 0 --result-dir="$out/base"
   inet --release -u Cmdenv -c ShoreControl -r 0 --result-dir="$out/both"
   for t in 86 130; do
       command=$(grep 'shoreCommands' omnetpp.ini | grep -o "<command time='${t}s'[^>]*/>")
       inet --release -u Cmdenv -c ShoreControl -r 0 --result-dir="$out/$t" \
           "--*.shore.mac.shoreCommands=xml(\"<commands>$command</commands>\")"
   done
   grep 'reportsTransmitted:count' "$out"/*/*.sca

Interpret the four counts
-------------------------

At the shore base station, ``reportsTransmitted:count`` rises cleanly with the
number of injected commands: 77 without commands, 78 with either single
command, and 79 with both. On ship 0, the count jumps by exactly 27 reports
whenever the Message 16 rate assignment at 86 s is present—and stays at 42
when only Message 22 is sent—while ships 1 and 2 transmit five times under all
four conditions.

Those totals isolate the reporting-rate effect in this geometry, but they do
not by themselves prove whether a vessel adopted the regional Message 22
settings. To verify regional channel management, inspect the carrier frequency
of each transmitted burst alongside the vessel's coordinates relative to the
configured region. And to see what happens when extra transmissions collide
with dense traffic, compare these counts with
:doc:`../../trafficdensity/doc/index`: in a crowded harbor, would a shore
receiver actually decode all 27 additional reports?
