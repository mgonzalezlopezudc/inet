Connecting a Simulated AIS Receiver to a Chart
==============================================

A ship symbol is missing from a chart. Did the radio miss the report, did
the bridge stop exporting, or did the chart application start listening too
late? This experiment gives you an observation point on each side of the
interface between simulation time and wall-clock time.

.. figure:: nmea.svg
   :width: 100%
   :alt: A decoded AIS report is written to a file and exported as NMEA sentences on loopback UDP to a chart application.

   Compare the recorder with the receiver on the host. A sentence present
   only in the file narrows the search to the bridge or the listening application.

Follow the units of data
------------------------

The Automatic Identification System (AIS) receiver decodes a radio message.
A recorder represents the message as one or more NMEA sentences, a text
format understood by chart software. Each UDP datagram in this example
contains one sentence terminated by carriage return and line feed. A long
message can therefore require several datagrams. Count complete decoded
messages before comparing the chart with the radio.

The Linux example uses the optional ``AisNmeaLive`` feature and the
real-time scheduler. Build INET in debug mode with the feature enabled.
Start a listener before launching the simulation. The short experiment lasts
only 0.7 seconds and UDP does not keep a history for late listeners.

Observe the loopback interface
------------------------------

In a first terminal run this small listener. It binds only to the local
machine. Stop it with Ctrl+C after the run.

.. code-block:: python

   import socket

   with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as listener:
       listener.bind(("127.0.0.1", 40001))
       while True:
           sentence, peer = listener.recvfrom(65535)
           print(peer, repr(sentence))

In a second terminal run the simulation from ``examples/aisnmea``.

.. code-block:: sh

   inet --debug -u Cmdenv -c LoopbackNmea -r 0
   cat nmea.txt

Compare the order and line endings with the file. The bridge sends from port
40000 to 40001. Release the listener port before running the automated
checks, which supply their own receiver.

Introduce two different gaps
----------------------------

**Radio loss.** ``LoopbackLoss`` raises the sensitivity threshold to 100
dBm. No report qualifies. Both the recorder and the listener remain empty.

**Bridge stops early.** ``LoopbackStop`` ends export at 0.18 s. The listener
receives one datagram and the file continues to grow. The first sentence
still agrees byte for byte. This is a useful diagnostic when a display stops
updating while radio reception continues.

Run the checks from the INET root. The optional second command requires
pyais 3.3.1 and takes about 130 seconds of real time.

.. code-block:: sh

   python3 -m unittest discover -s examples/aisnmea -p test_nmea_live.py
   AIS_NMEA_MULTIPART=1 python3 -m unittest discover -s examples/aisnmea \
       -p test_nmea_live.py -k multipart

The multipart check reconstructs the 100-byte Message 8 from
:doc:`../../multislot/doc/index` and checks every byte. Radio slots and NMEA
fragments are different divisions of the same information. For a visual
check, replace the listener with an OpenCPN UDP input on port 40001, center
the chart near 52° N, 4.5° E and run ``LoopbackMultipart``. This longer
scenario uses a different harbor from the short checks.
