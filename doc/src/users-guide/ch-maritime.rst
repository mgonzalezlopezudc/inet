.. _ug:cha:maritime:

Maritime networks
=================

Start with the event you want to observe. A ship can transmit a position
report without a coast station decoding it. A buoy can receive a reading and
hold it for minutes before a link opens. Measuring radio success in either
experiment tells you little about the age of the information on a shore
display.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports its position directly to shore. A sensor reaches a buoy through a relay and uses a separate surface service.

   Follow the upper path to study a radio report. Follow the lower path to
   study a measurement that crosses several networks. The buoy can store
   data between contacts.

.. toctree::
   :maxdepth: 1

   ch-ais
   ch-vdes
   ch-acoustic
   ch-underwater
   ch-janus
   ch-bundles
   ch-observations

Run a first experiment
----------------------

Enable the project feature ``MaritimeObservationGatewayExamples`` with its
dependencies and build INET. With the OMNeT++ and INET environments loaded,
run these commands from the INET root. The commands in this chapter assume a
release build. Substitute ``--debug`` as the first argument for a debug
build.

.. code-block:: sh

   cd examples/maritimegateway
   inet --release -u Cmdenv -c AcousticToWired -r 0
   inet --release -u Cmdenv -c AcousticToRadio -r 0

The sensor sends an observation to a buoy 150 m above it. At 1,500 m/s the
acoustic transit alone takes 100 ms. The buoy terminates the first UDP
exchange and originates another. The first run uses Ethernet to shore. The
second uses a separate unit-disk radio model. Changing the surface link
leaves the acoustic path unchanged.

In run 0 of each 15 s experiment the gateway accepts and submits one
record. The sink counts one unique observation and 11 useful bytes.
In the reference runs it arrived at 2.384019 s over Ethernet and
2.384893 s over radio. Most of the trip is common to both paths. One
packet on an idle link tells us little about performance under load.

Look at the gateway's ``accepted``, ``submitted`` and ``queueWait``
statistics before checking unique observations at the sink. If the gateway
accepted a record but has yet to submit it, inspect the service window and
queue. If submission succeeded but the sink is empty, check the destination
address, port and path beyond the gateway. Use :doc:`ch-observations` to
follow a record by identity.

Find a starting configuration
-----------------------------

Each row names a project feature to select and a working directory relative
to the INET root. In that directory use ``inet --release -u Qtenv -c NAME -r
0`` to inspect one run. Select ``Cmdenv`` for result collection. A higher run
number can select a different parameter value. Check the iteration variables
before treating runs as repetitions.

.. list-table::
   :header-rows: 1
   :widths: 30 39 31

   * - Question
     - Feature
     - Directory and configuration
   * - Which stations can hear a ship?
     - ``AisExamples``
     - ``examples/ais``, ``MixedFleet``
   * - Can a ship use terrestrial and satellite services together?
     - ``VdesExamples``
     - ``examples/vdes``, ``IntegratedVdes``
   * - Which :ref:`VDES radios <ug:sec:visualization:vdes-osg>` heard the frame?
     - ``MaritimeOsgVdesShowcase``
     - ``showcases/maritime-osg-vdes``, ``General``
   * - What reaches the hydrophone?
     - ``AcousticAnalyticalExamples``
     - ``showcases/acoustic``, ``AmbientNoise``
   * - How does a :ref:`dive look in 3D <ug:sec:visualization:maritime-osg>`?
     - ``MaritimeOsgShowcase``
     - ``showcases/maritime-osg-underwater``, ``Dive``
   * - When can a sensor transmit?
     - ``AcousticNetworkingShowcases``
     - ``showcases/acousticnetwork``, ``Csma``
   * - What does a JANUS receiver reserve?
     - ``JanusExamples``
     - ``examples/janus``, ``SingleRepeat``
   * - Does a relay have a usable depth?
     - ``RuntimeRoutingShowcase``
     - ``showcases/underwaterranging``, ``DbrLive``
   * - Will a future contact be soon enough?
     - ``DtnCollectionShowcase``
     - ``showcases/dtncollection``, ``CollectionScheduledLate``
   * - Which route delivers the freshest observation?
     - ``AdaptiveObservationShowcase``
     - ``showcases/maritimegatewayvde/adaptive``, ``ShoreSat``

Choose the right clock
----------------------

For a single packet, distinguish the wait before transmission, airtime and
travel time. For a stored observation also keep the original creation time.
If a sample taken at 4 s reaches the buoy at 6 s and shore at 14 s, its
delivery delay is 10 s. At 19 s, if no fresher sample has arrived, the
displayed reading is 15 s old. A duplicate cannot make that reading younger.

For worked comparisons, open the :docs:`maritime showcases
<showcases/maritime/index.html>`. To implement a new source, radio or
gateway, start with the :doc:`maritime developer guide
</developers-guide/ch-maritime>`.
