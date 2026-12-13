Maritime Propagation
====================

Does a second path always increase received power? Compare two stationary
radios separated by 1 km. The transmitting antenna is 5 m above the
water and the receiving antenna is 20 m high.

.. figure:: figures/paths.svg
   :width: 100%
   :alt: At one kilometer, adding a reflected ray reduces power from 21.68 to 6.92 nanowatts.

   The blue path exists in both cases. The dashed path adds a reflected
   signal in ``LossyFlatSea``. Heights are exaggerated. The bars use
   linear power, so half the length means half the power.

Here the direct and reflected signals partially cancel. The receiver
gets about 32% of the free-space power, a decrease of 4.96 dB. The
amount of cancellation depends on geometry and frequency. Try changing
the receiver height in both runs and compare again.

Compute the extra path length
-----------------------------

Mirror the transmitting antenna across a flat sea surface. A straight
line from that image to the receiver has the same length as the
reflected route. The direct path spans a height difference of 15 m.
The image path spans 25 m. At a horizontal distance of 1,000 m,
Pythagoras gives about 1,000.112 m and 1,000.312 m respectively.

The extra 0.20 m matters because the receiver adds electric fields.
Divide the extra distance by the wavelength to get the extra number
of cycles, then include the phase change on reflection. If the fields
point in the same direction their amplitudes add. If they oppose one
another the smaller field cancels part of the larger one. Received
power depends on the square of the resulting amplitude.

A lossy surface also weakens the reflected field. That limits the
depth of cancellation. Raising one antenna changes the path
difference, so it can move a receiver toward either stronger or
weaker reception even at a fixed horizontal distance.

A reference calculation at 162 MHz
----------------------------------

Open ``link-budget.ini``. This study feeds a transmitting radio
from a packet source once per second. There is a second radio
listening in the same 25 kHz band. Both antennas are isotropic.
The power measurement refers to the wanted signal at that receiver.
Using fixed endpoints removes changes in angle, distance and
transmit power between packets.

The wavelength is the propagation speed divided by frequency.
At 162 MHz a radio wave in free space has a wavelength of about
1.85 m. For isotropic antennas, divide the wavelength by 4π times
the slant range and square that ratio. This gives the fraction of
transmitted power reaching the receiver in the free-space model.

.. math::

   P_r = P_t \left(\frac{\lambda}{4\pi d}\right)^2

At a distance close to 1,000 m, a 1 W source gives roughly
2.17 × 10⁻⁸ W. Convert watts to nanowatts before comparing with
the figure. A useful cross-check is to double the horizontal range
in the free-space case. The power should fall to approximately
one quarter. The same test with a reflected ray can give a very
different ratio as the relative phase changes.

.. literalinclude:: ../link-budget.ini
   :language: ini
   :lines: 37-45

Both configurations select a path loss module inside the radio
medium. The transmitter and receiver keep their settings. The
difference therefore appears in the received-power vector before
the decoder makes a decision. A packet count might hide the entire
effect if both powers were comfortably above the decoding limit.

**Try a height sweep.** Change the receive antenna's initial z
coordinate in both runs and compare their power ratio at each
height. For modest heights the excess length is approximately
twice the product of the antenna heights divided by horizontal
distance. At 1 km a 5 m increase in receiver height adds about
5 cm of extra path. Collect several heights before drawing a
conclusion about a rising or falling trend. This is a smooth
flat-surface calculation with prescribed electrical properties.
Waves and changing vessel attitude would require additional
assumptions.

A separate experiment
---------------------

``SphericalEarth`` places two 5 m antennas on the equator 30 km apart
along the surface. It changes the range and the receiver height as well
as the propagation model. Its much lower power cannot be attributed
to diffraction alone.

The corresponding validation compares recorded desired signal power with
independently calculated link budgets. Antenna gain is isotropic. The
diffraction model uses actual slant distance for free-space spreading and
mean-radius surface distance for the P.526 diffraction contribution.

Read the receiver vector
------------------------

From ``showcases/wireless/maritimepropagation`` run the three 3 s cases
with seed set 0.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in FreeSpace LossyFlatSea SphericalEarth; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   opp_scavetool export -F CSV-R -o "$runs/power.csv" \
       -f 'module =~ MaritimePropagation.receiver AND name =~ "desiredSignalPower:vector"' "$runs"/*.vec

Each receiver vector has two equal power samples in watts. Convert
each value to dBm with ``10 log10(1000 × watts)``. Expect −46.639 dBm
in ``FreeSpace``, −51.598 dBm in ``LossyFlatSea`` and −119.660 dBm in
``SphericalEarth``. To see the effect on report decoding, continue
with :doc:`../../../ais/phy/doc/index`.

Download the :download:`scenario selectors <../omnetpp.ini>` and
:download:`link budgets <../link-budget.ini>`.
