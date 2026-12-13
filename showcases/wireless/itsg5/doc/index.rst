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

.. seealso::

   For a full-stack 3D OpenSceneGraph and Eclipse SUMO motorway interchange
   combining multi-hop rectangular DENM GeoBroadcast, closed-loop SUMO hazard
   braking, MAPEM/SPATEM ramp metering, dielectric obstacle loss, and embedded
   ``libsumo`` execution, see :doc:`../highway/doc/index`.

Run the commands in ``showcases/wireless/itsg5`` with OMNeT++ and the INET
checkout configured and INET built in debug mode. Use ``-u Qtenv`` in
place of ``-u Cmdenv`` to inspect the stations and their modules in the
graphical simulator. Results go to ``results/`` by default. TShark is
used to inspect the packet captures.

3D views in Qtenv
-----------------

Build OMNeT++ with Qtenv and OpenSceneGraph, enable the INET
``ItsG5OsgShowcases`` feature, and rebuild INET. From the showcase's
``osg/`` directory, launch the moving CAM scenario and select the 3D
view in the network inspector.

.. code-block:: sh

   inet --debug -u Qtenv -c CamMoving-3D --result-dir=results/3d

Each named configuration has a corresponding ``-3D`` variant. The CAM and DENM
views animate radio transmissions. The packet captures and results show
which stations received and processed the messages.

.. figure:: media/cam-moving-3d.png
   :align: center
   :alt: Three vehicles and a roadside mast on a straight road in Qtenv 3D.

   The moving CAM scenario uses the same station positions and mobility as the canvas.

The topology figures were exported from the Qtenv network canvas at
startup. To export your own view, right-click the canvas and choose
**Export to Image**. After running the road configurations at seed set 0,
regenerate their plots by running ``python plot_itsg5.py`` in the showcase
directory. The congestion control page provides the command for its plot.

The configurations are in :download:`omnetpp.ini <../omnetpp.ini>`.
The road scenarios share :download:`ItsG5Road.ned <../ItsG5Road.ned>`
and the load replay uses :download:`ItsG5Load.ned <../ItsG5Load.ned>`.
The road plots use :download:`plot_itsg5.py <../plot_itsg5.py>`.

Tracing packet decisions
------------------------

To follow both CAM and DENM traffic, save the following as ``trace.ini``
in the showcase directory:

.. code-block:: ini

   include omnetpp.ini

   [Config Trace]
   extends = Profile1
   **.cam.cmdenv-log-level = detail
   **.denm.cmdenv-log-level = detail
   **.btp.cmdenv-log-level = detail
   **.router.cmdenv-log-level = detail
   **.wlan.dcc.cmdenv-log-level = detail
   **.wlan.mac.hcf.cmdenv-log-level = info
   **.cmdenv-log-level = off

Run the trace with event numbers, simulation times, and module paths:

.. code-block:: sh

   inet --debug -u Cmdenv -f trace.ini -c Trace -r 0 \
       --cmdenv-express-mode=false --cmdenv-event-banners=false \
       '--cmdenv-log-prefix=[%l] event=%e time=%t module=%M: '

Match ``treeId`` across layers to follow packet copies. The DENM action
identifier and reference time tie repeated submissions to the same event
and version. The GeoBroadcast source address and sequence number identify
one submission across relays. BTP, congestion samples, and packet drop
reasons appear at detail level.
