From Signal Quality to Packet Delivery
======================================

Two receivers hear identical packets at the same power. A threshold receiver
accepts every packet that clears its decision threshold. A receiver using a
packet error rate (PER) table can lose some of them even under steady
conditions. How can you tell whether it implements the intended
probabilities?

.. figure:: reception.svg
   :width: 100%
   :alt: Out of 10,000 attempts the three tables give 1,022, 5,011 and 8,994 failures.

   Bars show the observed failure fractions with seed 42. Each vertical
   mark gives the configured probability. These profiles are synthetic.

Start at the correct denominator
--------------------------------

A radio first has to attempt reception. Sensitivity, tuning and operating
state can all affect whether a signal gets that far. The profiles here
specify the probability of failure **conditional on an attempt**. If 100
signals arrive, only 80 qualify and eight of those fail, the measured
conditional PER is 8/80. The fraction missing at the application would be
28/100 if every other packet were delivered.

A general table maps a signal-to-noise-and-interference ratio (SNIR) to a
probability. These particular tables deliberately give the same value at
both ends. This isolates the decision and sampling logic. Increasing signal
power within the table cannot improve the probability in this control.

.. literalinclude:: ../../../../tests/validation/acoustic/per01.csv
   :language: text

Run three controlled trials
---------------------------

Enable ``AcousticPerValidation`` and its dependencies. From
``tests/validation/acoustic`` run the following configurations. Each uses a
150 m path, 40-bit payloads, a 400 bit/s profile and a packet every half
second. The profile metadata describes the 136-bit frame and the use of mean
SNIR over the whole window.

.. code-block:: sh

   for c in SyntheticPer01 SyntheticPer05 SyntheticPer09; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir=results/per
   done
   grep 'receiver.receiver "PER ' results/per/*.sca

Check the receiver module name. The source also contains receiver statistics
with zero attempts. The passive sink consumes packets and its drop counter
cannot stand in for radio errors.

How close is close enough?
--------------------------

At probability 0.1, 10,000 independent Bernoulli decisions would have an
expected failure count of 1,000 and a standard deviation of the square root
of 10,000 × 0.1 × 0.9, or 30. The observed 1,022 is less than one such
standard deviation above the mean. At probability 0.5 the corresponding
scale is 50 failures and the observed deviation is 11.

Each bar represents a single seeded run. The same seed is used across
conditions. These results check sampling at three probability levels.
Estimating the error curve of a real modem would require independent
measurements at specified signal levels, frame lengths and operating
conditions.

Follow the consequence into JANUS
---------------------------------

From the checkout root with the INET protocol runner available and a release
build containing ``JanusPer``, run the seven JANUS cases.

.. code-block:: sh

   opp_run_protocol_tests --load ./inet.opp -p inet -m release --no-build \
       -w '^tests/protocol/janus$' -f 'JanusPerReception\.test$'

Open ``tests/protocol/janus/JanusPerReception.test``. In case 0 the frame
reaches the application without a random draw. Case 1 records an error, no
delivery and one reply. Case 2 makes one draw and delivers the frame. The
test records the reply separately because a decoded reservation can change
whether a station transmits. The JANUS profile uses a 64-bit frame and
minimum SNIR. Reusing the 40-bit payload table without checking its metadata
would change the experiment.
