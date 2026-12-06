ITS-G5 vehicle and roadside communication
=========================================

These showcases use a 10 MHz ITS-G5 channel at 5.900 GHz for direct
communication between vehicles and roadside stations. Follow a vehicle's
position announcements, trace a roadside warning to a geographic area,
compare the two access profiles, or measure how congestion control
changes the timing of a packet burst. The road scenarios use INET
mobility and unsigned facilities messages.

.. toctree::
   :maxdepth: 1

   cam
   denm
   profiles
   congestion

Run the commands in ``showcases/wireless/itsg5`` with OMNeT++ and the INET
checkout configured and INET built in debug mode. Use ``-u Qtenv`` in
place of ``-u Cmdenv`` to inspect the stations and their modules in the
graphical simulator. Results go to ``results/`` by default. TShark is
used to inspect the packet captures.

The topology figures were exported from the Qtenv network canvas at
startup. To export your own view, right-click the canvas and choose
**Export to Image**. After running the road configurations at seed set 0,
regenerate their plots by running ``python plot_itsg5.py`` in the showcase
directory. The congestion control page provides the command for its plot.

The configurations are in :download:`omnetpp.ini <../omnetpp.ini>`.
The road scenarios share :download:`ItsG5Road.ned <../ItsG5Road.ned>`
and the load replay uses :download:`ItsG5Load.ned <../ItsG5Load.ned>`.
The road plots use :download:`plot_itsg5.py <../plot_itsg5.py>`.
