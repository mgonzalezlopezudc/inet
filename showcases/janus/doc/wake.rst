Decoder duty cycling and a private two-byte exchange
====================================================

How long must an underwater decoder stay awake after detecting a marker?
On this 150 m link the receiver needs 6.6 s to recover both the announcement
and follow-up. Reducing the hold to 4 s preserves the announcement but loses
the two-byte value. The experiment uses three ordinary JANUS baselines to
study these decisions. It makes no claim to implement standardized wake-up
tones, contiguous JANUS cargo or a calibrated modem.

Run the five controls from ``showcases/janus`` with INET active.

.. code-block:: sh

   inet --release -u Cmdenv -c WakeExchange -r 0
   python3 check-wake.py --mode release

Inspect the receiver's ``experimentWake``, ``experimentAnnouncement`` and
``experimentDelivery`` vectors. Each frame has its own channel access,
1.1 s transmission, 0.1 s propagation and CRC. In the absence of competing
traffic, each initial channel observation takes 2.2 s.

.. code-block:: text

   Receiver time       3.4 s                6.7 s               10.0 s
                         |                    |                    |
   Completed frame     marker            announcement           0x1234
   Decoder               [============== awake for 7 s ===============)
   Reservation                                [==== 3.491 s =========)

The sender's ``experimentRole`` is ``sender``. It sends once, using
``applicationData`` as a transaction ID unique among all senders in the
experiment. The synthetic user class is 255 with types 61, 62 and 63 for
the marker, announcement and follow-up. These are private fixture choices.
The marker carries the 16-bit ID. The announcement carries the same ID under
reservation index 73. The follow-up places the ID above a 16-bit unsigned
``experimentCargo``. Setting that parameter to -1 omits the follow-up.
The sink accepts only a matching value completed before reservation expiry.
Other traffic can delay access beyond the reservation and prevent delivery.

The receive-only MAC uses ``experimentWakeReceiver`` to gate delivery and
reservation processing. The simulated radio listens throughout the run.
``wakeProbability`` applies to markers that already passed reception and CRC,
so a missed detection differs from a radio loss. ``falseWakeTime`` injects
one spurious detection. An ordinary frame must fit entirely inside a
continuous awake interval. Overlapping and touching intervals merge.

.. list-table:: Seed 0 results over 12 s
   :header-rows: 1

   * - Configuration
     - Announcements
     - Deliveries
     - Awake (s)
     - Energy (J)
   * - ``WakeExchange``
     - 1
     - 1
     - 7
     - 0.705
   * - ``MissedWake``
     - 0
     - 0
     - 0
     - 0.012
   * - ``FalseWake``
     - 1
     - 1
     - 7
     - 0.705
   * - ``ShortWake``
     - 1
     - 0
     - 4
     - 0.408
   * - ``OverlappingWake``
     - 1
     - 1
     - 8.6
     - 0.8634

``FalseWake`` injects a detection at 4 s after a missed marker. Its timing
happens to cover both data frames. ``OverlappingWake`` extends a successful
detection at 3.4 s with a spurious one at 5 s. The receiver energy scalar
integrates the configured 100 mW awake and 1 mW detector powers over these
intervals. Both are illustrative total receiver powers. The five cases
above exclude switching costs, battery depletion and the transmitting node.

Startup and battery
-------------------

Run ``python3 battery/check.py --mode release`` from ``showcases/janus``.
The decoder now draws power from a dedicated energy store through
``SignalEpEnergyConsumer``. Startup occupies part of the awake interval.
A second detection extends an active interval without restarting the decoder.

.. list-table:: Receiver outcomes over 12 seconds
   :header-rows: 1

   * - Case
     - Startup
     - Announcement
     - Follow-up
     - Energy left
   * - Battery
     - 0.5 s
     - Yes
     - Yes
     - 0.245 J
   * - BatteryLate
     - 2.3 s
     - No
     - No
     - 0.065 J
   * - BatteryEmpty
     - 0.5 s
     - Yes
     - No
     - 0 J
   * - BatteryOverlap
     - 0.5 s
     - Yes
     - Yes
     - 0.0866 J
   * - BatteryInstant
     - 0 s
     - Yes
     - Yes
     - 0.285 J

In the first case, startup uses 200 mW for 0.5 s. Decoding uses 100 mW
for 6.5 s and the detector uses 1 mW for the remaining 5 s. That leaves
0.245 J of the initial 1 J. The late decoder misses the announcement while
starting. The smaller 0.45 J battery runs out after the announcement.
The instantaneous case uses a 3 mW detector. The energy demand scalar
``experimentReceiverEnergy`` can exceed the initial charge. Use
``decoderResidualEnergy`` to check depletion. This receive-only experiment
uses synthetic powers and an ideal detector after successful frame reception.
