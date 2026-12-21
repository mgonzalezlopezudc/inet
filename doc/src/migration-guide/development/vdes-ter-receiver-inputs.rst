Terrestrial VDES data receiver connections
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Check custom stations that use the ship or shore role of ``VdeTerMac``.
The MAC used to control ``receiver[2]`` and ``receiver[3]`` inside the radio
port. It now follows the paths into ``radioIn[0]`` and ``radioIn[1]`` at
initialization. An incorrect input order can put the active data radio
to sleep.

Connect the lower data radio to input 0 and the upper data radio to
input 1. Connect the bulletin paths to inputs 2 and 3. If you use
``radioIn++`` with the standard ``VdeTerRadioPort``, connect its
``receiveOut`` gates in the order 2, 3, 0, 1. Each data path must start
at the radio itself.

The supplied ``VdesVessel`` and ``VdesShoreStation`` need no changes.
The fixture role does not resolve data radios.
