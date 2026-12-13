Controlling AIS Traffic from Shore
==================================

One vessel transmits 42 times in eight minutes. After the coast station
sends two commands, the same vessel transmits 69 times in eight minutes.
Which command caused the change? Start at the transmitter. At a distant
receiver a lost report and an omitted report look identical.

.. figure:: control.svg
   :width: 100%
   :alt: Ship 0 transmits 42 times with neither command or Message 22 alone, and 69 times whenever Message 16 is present.

   Run 0, seed set 1, 480 s. The counts come from the ship MAC.
   The two single-command controls separate effects hidden in the combined run.

Two ways to influence a fleet
-----------------------------

A ship normally schedules position reports according to its operating state.
Shore control can address a particular station or provide instructions that
depend on the region where a station is operating. Changing a reporting
interval changes the demand for slots. Changing channel management can
affect where a listener needs to tune even if the total number of
transmissions stays the same.

Open ``examples/ais/omnetpp.ini``. The local harbor places three ships 1,200
m north of the origin with different east-west offsets. Ship 0 uses Class A.
Ship 1 is Class B self-organizing and ship 2 uses Class B carrier sense.

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 28-36

``ShoreControl`` adds two commands on channel A. At 86 s the station
schedules a Message 16 position-rate assignment. At 130 s it schedules a
regional Message 22. The hexadecimal strings in the configuration describe
logical messages. The base station still has to transmit each one, and a
vessel must decode a command before applying it.

Separate the two interventions
------------------------------

From ``examples/ais``, run the baseline and both commands. For the
individual controls, take each existing command from the same configuration.
Use a fresh output directory so the three runs named ``ShoreControl`` cannot
overwrite each other.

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

At shore the counter reads 77 without commands, 78 with either one and 79
with both. On ship 0 the difference is 27 reports whenever the rate
assignment is present. Ships 1 and 2 each transmit five times in every
condition.

These totals isolate the rate effect in this geometry. They cannot establish
whether a vessel accepted the regional settings. To investigate that
question, inspect the channel of the transmitted bursts and the vessel's
position relative to the region. For a different question, compare the cost
of the extra reports with :doc:`../../trafficdensity/doc/index`. Would a
receiver see all 27 additional reports in a crowded harbor?
