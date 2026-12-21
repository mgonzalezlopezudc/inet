ASM identifies listening radios through MAC connections
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Check custom stations using ``AsmMac``. The MAC previously assigned
occupancy by the index of each receiver inside the radio port. Connect
the ASM 1 radio to ``receiveIn[0]`` and ASM 2 to ``receiveIn[1]``.
Each path must start at the corresponding radio. Compound gates may
forward the connection. Keep the port's transmitter and sensitivity
configuration unchanged.

The supplied ``AsmRadioPort`` already has this order.
