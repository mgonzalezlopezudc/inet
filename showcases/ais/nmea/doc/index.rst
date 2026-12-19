Connecting a Simulated AIS Receiver to a Chart
==============================================

When a vessel icon vanishes from an electronic chart, three very different
faults produce the same blank screen: the radio may have missed the VHF burst,
the export bridge may have stopped forwarding sentences, or the chart
application may have started listening too late. This showcase places an
observation point on both sides of the boundary between simulation time and
host wall-clock time so you can isolate each failure mode cleanly.

.. figure:: nmea.svg
   :width: 100%
   :alt: A decoded AIS report is written to a file and exported as NMEA sentences on loopback UDP to a chart application.

   Compare the local sentence file against the UDP stream received on the host.
   A sentence that appears in the file but never reaches the socket narrows the
   fault immediately to the export bridge or the listening application.

.. video:: nmea-packets.mp4
   :width: 100%
   :align: center

   ``LoopbackNmea``, run 0. Two VHF bursts produce two local UDP handoffs. The
   arrows stop at the simulated UDP module, before any host chart application
   reads the sentences.

Follow the units of data
------------------------

When the simulated Automatic Identification System (AIS) receiver decodes a
radio burst, the recorder encodes the message into NMEA 0183 armored ASCII
sentences understood by standard maritime chart software: ``!AIVDM`` for
reports received from other vessels and ``!AIVDO`` for own-vessel reports.
Each sentence packs the binary AIS payload into 6-bit ASCII characters, tags
the fragment count and index for multi-sentence messages, appends an XOR
checksum (``*HH``), and terminates with carriage return and line feed
(``\r\n``).

In this bridge, every UDP datagram carries a single NMEA sentence, so a long
binary message spans several consecutive datagrams. Always count complete
decoded AIS messages—not raw UDP datagrams—when comparing what the chart
displays against what the radio received.

This Linux showcase relies on the optional ``AisNmeaLive`` feature together
with OMNeT++'s real-time scheduler. Build INET in debug mode with
``AisNmeaLive`` enabled, and start your UDP listener *before* launching the
simulation: the short loopback test runs for only 0.7 seconds, and
connectionless UDP buffers no history for latecomers.

Observe the loopback interface
------------------------------

In a first terminal, start a minimal Python listener bound strictly to the
loopback address. Stop it with Ctrl+C once the simulation finishes.

.. code-block:: python

   import socket

   with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as listener:
       listener.bind(("127.0.0.1", 40001))
       while True:
           sentence, peer = listener.recvfrom(65535)
           print(peer, repr(sentence))

In a second terminal, run the simulation from ``examples/aisnmea`` and inspect
the recorded file:

.. code-block:: sh

   inet --debug -u Cmdenv -c LoopbackNmea -r 0
   cat nmea.txt

Verify that the sentence order and ``\r\n`` line endings received on UDP match
``nmea.txt`` exactly. The bridge transmits from local port 40000 to port
40001; stop the listener to release port 40001 before running the automated
test suite below, which binds its own receiver.

Introduce two different gaps
----------------------------

Two companion configurations reproduce the most common integration failures so
you can see how their signatures diverge across the file and the socket:

* **Radio loss (``LoopbackLoss``).** Raising the receiver sensitivity threshold
  to 100 dBm prevents any radio burst from qualifying. Both ``nmea.txt`` and
  the UDP listener remain completely empty.
* **Bridge stops early (``LoopbackStop``).** Export halts at 0.18 s while the
  simulated radio keeps decoding. The UDP listener receives only the first
  datagram, whereas ``nmea.txt`` continues to grow—and that first sentence
  still matches byte for byte. Comparing file against socket is an immediate
  diagnostic whenever a live chart freezes while radio reception continues.

Run the automated checks from the INET root directory. The optional second
command requires pyais 3.3.1 and runs for roughly 130 seconds of wall-clock
time:

.. code-block:: sh

   python3 -m unittest discover -s examples/aisnmea -p test_nmea_live.py
   AIS_NMEA_MULTIPART=1 python3 -m unittest discover -s examples/aisnmea \
       -p test_nmea_live.py -k multipart

The multipart test reassembles the 100-byte binary Message 8 from
:doc:`../../multislot/doc/index` across multiple NMEA fragments and verifies
every byte—a concrete reminder that VHF slot boundaries on the air and NMEA
sentence fragments on the wire partition the same payload independently. For a
visual demonstration, replace the Python listener with an OpenCPN UDP input on
port 40001, center the chart near 52° N, 4.5° E, and run ``LoopbackMultipart``
(a longer scenario set in a different harbor from the 0.7 s loopback checks).
