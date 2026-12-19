.. _ug:cha:acoustic:

Acoustic and optical links
==========================

Radio waves barely penetrate seawater: salt water is an electrical conductor,
so VHF and GHz electromagnetic signals attenuate to unusable levels within a
few meters. Underwater networks therefore rely on two radically different
physical carriers: **acoustic waves** for ranges from tens of meters to tens of
kilometers, and **blue-green optical beams** for high-rate, short-range links
over a few meters to tens of meters.

Both carriers obey physics that immediately reshape how you design and interpret
simulations. Consider a modest 72-byte UDP payload on a :math:`1{,}000\text{ bit/s}`
acoustic modem: once framing and preamble are added, the packet occupies the
transmitter for **1.180 s**. A buoy hovering 150 m directly above the seabed
sensor does not see the first bit until 100 ms later—and does not finish
receiving the last bit until 1.280 s after transmission began. Changing water
depth shifts the propagation interval without touching the airtime; changing
bit rate stretches or shrinks the airtime without touching propagation. Always
predict both intervals first, then choose the channel and reception detail your
experiment actually needs.

.. figure:: maritime/airtime.svg
   :width: 100%
   :alt: A 1.18 s transmission starts at 1 s. The receiver sees the same interval 100 ms later.

   Transmission time vs. propagation delay for a 72-byte UDP report over 150 m
   of water at 1,500 m/s. Both the leading and trailing edges shift by 100 ms,
   meaning a half-duplex sensor finishes transmitting before the buoy has
   finished receiving.

Assemble a packet-level acoustic link
-------------------------------------

Enable ``Acoustic`` for underwater propagation, ``AcousticThreshold`` for
dimensional SNIR threshold reception, and ``AcousticNetworking`` for the
network interface modules. With ``AcousticNetworkingExamples`` enabled, run
``PointToPoint`` in ``examples/acousticnetwork``: run 0 equips the nodes with
:ned:`AcousticInterface` (immediate transmit), while run 1 switches to
:ned:`AcousticCsmaInterface` (carrier-sense access). Both hosts need compatible
radio parameters, a shared :ned:`AcousticRadioMedium`, and IPv4 routes (the
example uses global ARP to isolate the data exchange from address-resolution
chatter).

The snippet below configures a **pair of hosts**, each with a single acoustic
interface, matching the point-to-point topology:

.. code-block:: ini

   **.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 1000bps
   **.wlan[0].centerFrequency = 11520Hz
   **.wlan[0].bandwidth = 4160Hz
   *.radioMedium.propagation.propagationSpeed = 1500mps
   *.radioMedium.mediumLimitCache.maxTransmissionDuration = 4s
   *.radioMedium.backgroundNoise.power = -100dBm

Let us verify the exact airtime budget by hand. Starting from a 72-byte UDP
payload, each layer adds its own header:

* UDP header: 8 bytes
* IPv4 header: 20 bytes
* Acoustic MAC header: 23 bytes
* Physical header: 12 bytes

The resulting 135 bytes (:math:`1{,}080\text{ bits}`) require
:math:`1{,}080 / 1{,}000 = 1.080\text{ s}` at :math:`1{,}000\text{ bit/s}`.
Adding the :math:`0.100\text{ s}` physical preamble gives a total frame
duration of :math:`T_{\text{tx}} = 1.180\text{ s}`. Over an idle 150 m path
(:math:`T_{\text{prop}} = 0.100\text{ s}`), a packet starting at ``1.000 s``
finishes arriving at ``2.280 s``. Whenever you lower the bit rate or enlarge
the payload, verify that ``mediumLimitCache.maxTransmissionDuration`` still
exceeds your longest frame—otherwise the medium's spatial/temporal cache will
warn or reject the transmission.

Electrical energy accounting
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In underwater deployments, battery life is often the binding constraint, and
electrical draw is *not* equal to acoustic transmit power. To see how idle
listening and framing overhead shape the energy budget, enable
``AcousticNetworkingEnergyExamples`` and run ``Listening``, ``OneReport``, and
``TwoReports`` in ``showcases/acousticenergy``. All three configurations span a
5-second observation window, and the last two deliver the exact same 72 useful
bytes—either in one packet or split across two:

* **Listening only:** 5.0 s at :math:`0.1\text{ W}` consumes **0.5000 J**.
* **OneReport:** Replacing 1.18 s of :math:`0.1\text{ W}` listening with
  :math:`1.0\text{ W}` transmission adds :math:`1.18 \times (1.0 - 0.1) = 1.062\text{ J}`,
  bringing the total to **1.5620 J**.
* **TwoReports:** Splitting the 72 bytes into two packets pays the full
  preamble, PHY, MAC, IPv4, and UDP overhead *twice*, pushing consumption to
  **2.1056 J**.

In general, compute electrical energy by integrating the transceiver's
state-dependent electrical power over time,
:math:`E = P_{\text{tx}} T_{\text{tx}} + P_{\text{rx}} T_{\text{rx}} + P_{\text{idle}} T_{\text{idle}}`.
Never substitute the radio's acoustic propagation transmit power for battery
draw: doing so ignores modem electronics efficiency and the dominant cost of
continuous idle listening.

Physics of underwater acoustic channels
---------------------------------------

An underwater acoustic link budget balances two sources of attenuation against
a strongly frequency-dependent noise floor:

1. **Geometric spreading loss** distributes acoustic energy over an expanding
   wavefront. With reference distance :math:`d_0` and spreading factor
   :math:`k` (:math:`k = 1` cylindrical in shallow water, :math:`k = 2`
   spherical in deep water, and :math:`k = 1.5` for practical coastal
   spreading), spreading loss in decibels is
   :math:`k \cdot 10\log_{10}(d / d_0)`.
2. **Thorp absorption** converts sound energy into heat through chemical
   relaxation (boric acid and magnesium sulfate) and water viscosity. For
   frequency :math:`f` in kHz (above a few hundred hertz), Thorp's empirical
   formula gives the absorption coefficient :math:`\alpha(f)` in dB/km:

   .. math::

      \alpha(f) = \frac{0.11\,f^2}{1 + f^2}
                + \frac{44\,f^2}{4100 + f^2}
                + 2.75\times 10^{-4}\,f^2 + 0.003

   Combining both effects yields the total path loss at range :math:`d` (in
   meters, with :math:`d_{\text{km}} = d / 1000`):

   .. math::

      A_{\text{dB}}(d, f) = k \cdot 10\log_{10}\!\left(\frac{d}{d_0}\right)
                          + \alpha(f)\,d_{\text{km}}

3. **Wenz ambient noise** sums four physical noise sources whose spectral
   densities dominate different frequency bands: ocean turbulence (below 10 Hz),
   distant shipping (10–100 Hz), wind-driven surface waves (100 Hz–100 kHz),
   and thermal molecular agitation (above 100 kHz).

.. figure:: maritime/acoustic-physics-curves.svg
   :width: 100%
   :alt: Left: Thorp acoustic absorption coefficient in dB/km versus frequency, highlighting the JANUS and 45 kHz bands. Right: Wenz ambient noise spectral density for calm and rough seas.

   Left: Thorp absorption rises steeply with frequency, explaining why long-range
   underwater links must operate at low kHz frequencies (such as the 9.4–13.6 kHz
   JANUS band) and why wide bands at 45 kHz experience noticeably different
   attenuation between their lower and upper edges. Right: Wenz ambient noise
   falls with frequency across the acoustic communication band until thermal
   noise takes over above ~100 kHz.

Choose a channel model in INET
------------------------------

INET supports three progressive levels of acoustic channel fidelity:

**Analytical path (:ned:`AcousticPathLoss`).** Combines geometric spreading
with Thorp absorption along the direct line-of-sight path. For example, with
``referenceDistance = 1m`` and ``spreadingFactor = 1.5``, increasing range from
10 m to 100 m adds :math:`1.5 \times 10\log_{10}(10) = 15\text{ dB}` of
spreading loss plus Thorp absorption over the extra 90 m. Because Thorp's
approximation is empirical, keep carrier frequencies above a few hundred hertz.
Start in ``showcases/acoustic`` and inspect two controlled pairs:

* Compare ``FixedNoise`` with ``AmbientNoise`` to switch between flat
  background noise and a wind/shipping Wenz spectrum.
* Compare ``CenterFrequency`` with ``FrequencyResolved`` to see the difference
  between evaluating absorption at a single center frequency versus integrating
  across narrow sub-bands over a 4.16 kHz passband. Because the dimensional
  analog model integrates signal, interference, and noise in linear watts over
  time and frequency, always compare within each matched pair (the two pairs
  use different ranges and powers).

**Imported stationary channels (``AcousticChannelImport``).** When an
experiment needs realistic bathymetry or time-varying oceanography without
running an acoustic ray tracer online, enable ``AcousticChannelImport`` and
``AcousticChannelImportExamples`` and run ``TimeIndexedChannel`` in
``examples/acousticchannels``. An imported channel file maps ordered endpoint
pairs to complex gain and propagation delay across specified timestamps and
frequencies. Use ``endpointBindings`` to bind dataset IDs to INET radio
modules—making sure to bind *every* endpoint, including silent receivers. In
``TimeIndexedChannel``, departures at 1, 6, and 11 s experience delays of 100,
100, and 120 ms respectively; always check which time snapshot was selected
before tuning transmit power.

**Moving endpoints and BELLHOP ray tracing.** Enable
``MobileAcousticReplayShowcase`` and compare ``Analytical`` with ``Imported``
in ``showcases/acousticmobilereplay``. For a solver-generated comparison, run
``GeneratedMovingReplay`` from ``generated.ini`` with its matching trajectory
files. Remember that a held channel snapshot remains constant between table
timestamps even while nodes keep moving—shorten the snapshot interval to verify
that temporal quantization does not skew your results. The :docs:`BELLHOP
showcase <showcases/underwater/bellhop/doc/index.html>` supplies a prepared
two-endpoint ray-tracing dataset and an optional regeneration script; the first
arrival determines packet transit time, while recorded delay spread summarizes
multipath dispersion (replay does not synthesize time-domain modem waveforms
from individual eigenrays).

Choose a reception model
------------------------

Match the receiver model to the question your simulation asks:

* **Sensitivity and interference studies:** Use the dimensional threshold
  receiver (``AcousticThreshold``). Before tuning SNIR thresholds, verify that
  the transmitted signal band actually overlaps the receiver's listening band.
* **Fixed modem timing studies:** Enable ``AcousticModemTiming`` and run
  ``Quiet`` in ``showcases/acousticmodems``. The 32-byte modem service occupies
  3.9 s on the channel, while the cycle initiation interval sits outside that
  packet duration. A timing model alone isolates latency and scheduling; it
  makes no claim about bit-error probability.
* **Sampled packet error rates (PER):** Enable ``AcousticPer`` with a matched
  profile and empirical or synthetic PER lookup table, or use
  ``AcousticChannelImportPer`` (:ned:`ImportedAcousticPerMedium`) to combine
  imported channels with table-driven PER sampling. Always verify that frame
  length, center frequency, bandwidth, profile ID, and the chosen SNIR
  statistic (frame-mean vs. frame-minimum SNIR) match the table's definition.

To see PER sampling in action, enable ``AcousticPerValidation`` and run
``SyntheticPer01`` in ``tests/validation/acoustic``. Dividing ``PER failures``
by ``PER attempts`` on ``receiver.receiver`` in run 0 (seed 42) yields 1,022
failures out of 10,000 attempts—note that signals rejected earlier (for
instance, below sensitivity) increment neither counter. Review the :docs:`three
synthetic profiles <showcases/underwater/reception/doc/index.html>` before
plugging in your own sea-trial table.

Point an underwater optical link
--------------------------------

When an autonomous underwater vehicle (AUV) hovers within a few meters of a
seabed node, an underwater optical wireless link can deliver megabits per
second at a fraction of the acoustic energy per bit—provided the beam is
accurately aimed and the water is clear enough.

Optical attenuation in seawater follows the **Beer–Lambert law**, where
absorption and scattering combine into a single beam extinction coefficient
:math:`c` (in :math:`\text{m}^{-1}`):

.. math::

   P_{\text{rx}}(d) \propto P_{\text{tx}}\,e^{-c d}
   \quad\Longleftrightarrow\quad
   L_{\text{ext,dB}}(d) = 10\log_{10}\!\left(e^{c d}\right) \approx 4.343\,c\,d

Because extinction grows linearly in decibels with distance, optical links are
dramatically sensitive to water clarity: clear ocean water
(:math:`c \approx 0.15\text{ m}^{-1}`) loses about 6.5 dB over 10 m, whereas
turbid harbor water (:math:`c \approx 1.2\text{ m}^{-1}`) loses more than 52 dB
over the same 10 m.

.. figure:: maritime/optical-attenuation.svg
   :width: 92%
   :alt: Exponential Beer-Lambert extinction loss in decibels versus distance for pure ocean, clear ocean, coastal, and turbid harbor water.

   Beer–Lambert optical extinction loss versus range across four canonical water
   types. Beyond a few tens of meters—or a few meters in turbid water—optical
   loss overtakes any practical link margin.

Geometry is equally unforgiving. A transmitter with beam half-angle
:math:`\theta` illuminates a circular footprint of radius
:math:`r = d \tan\theta` at distance :math:`d`:

.. figure:: maritime/beam.svg
   :width: 100%
   :alt: A receiver inside the transmitter beam can still face away from the source.

   Optical link alignment requires *two* simultaneous geometric checks: the
   receiver aperture must lie inside the transmitter's beam cone, and the
   arriving ray must fall within the receiver's field-of-view (FoV) cone.

At :math:`d = 10\text{ m}` with a half-angle of :math:`\theta = 20^\circ`, the
beam radius is :math:`10 \tan 20^\circ \approx 3.64\text{ m}`. A receiver
offset by 5 m sideways falls completely outside the cone—no amount of extra
transmit power can rescue a missed alignment. Once both orientations align,
verify receiver aperture area, extinction coefficient, and sensitivity.

In INET, ``OpticalPathLoss`` models the direct beam, ``OpticalRadio`` adds
packet transmission and reception, and ``OpticalNetworking`` provides
:ned:`OpticalInterface`. Start with ``Survey`` in
``examples/underwateroptical`` (feature ``OpticalNetworkingExamples``), or
enable ``OpticalAcousticComparison`` to run the matched ``OpticalBearer`` and
``AcousticBearer`` pair in ``showcases/underwateroptical``.

.. figure:: maritime/qtenv-underwateroptical.png
   :width: 78%
   :alt: Qtenv canvas of the underwater optical survey showcase showing the optical and acoustic network setup.

   ``OpticalBearer`` in ``showcases/underwateroptical`` opened in Qtenv. When a
   node carries both acoustic and optical interfaces, always attach them to
   separate radio media and inspect the routing table—otherwise a successful
   UDP packet might have silently crossed the other bearer.

Depth-dependent sound speed, ocean currents, and Doppler
--------------------------------------------------------

Beyond constant :math:`1500\text{ m/s}` propagation, INET provides three opt-in
environmental refinements for mobile underwater missions:

- **Sound-speed profiles (:ned:`AcousticSspPropagation`):** Set
  ``*.acousticMedium.propagation.typename = "AcousticSspPropagation"`` and
  select ``profile = "linear"`` (thermocline gradient ``soundSpeedGradient``)
  or ``profile = "munk"`` (canonical deep-ocean SOFAR channel with minimum
  sound speed at ``munkAxisDepth = 1300m``). Slant-path travel time is computed
  via 8-point Gauss-Legendre slowness integration :math:`\int ds / c(z(s))`.
- **Depth-stratified ocean currents (:ned:`OceanCurrentMobility`):** Combines
  commanded AUV propulsion with an exponentially decaying surface current
  (``surfaceCurrentX/Y``, ``currentDecayDepth``), deep background flow, and
  optional semidiurnal tidal oscillation.
- **Acoustic Doppler SNR penalty (:ned:`AcousticPathLoss`):** Enable
  ``enableDopplerPenalty = true`` (default ``false``) to apply a Lorentzian
  carrier-offset attenuation :math:`1 / (1 + (\Delta f / B_{\text{coh}})^2)`
  driven by the relative radial velocity between transmitter and receiver
  (:math:`\Delta f = f_c |v_{\text{rad}}| / c`, with ``dopplerCoherenceBandwidth``
  defaulting to ``20Hz``).

.. figure:: maritime/ssp-current-doppler.svg
   :width: 100%
   :align: center

   Environmental refinements for mobile underwater missions: (A) constant,
   linear thermocline, and canonical Munk SOFAR sound-speed profiles,
   (B) depth-stratified Ekman ocean current decay, and (C) acoustic Doppler
   SNR penalty versus radial closing speed at 12 kHz and 25 kHz.

Explore these formulas interactively in Tab 6 of the
:docs:`Interactive Maritime Physics Explorer <tutorials/maritime/doc/explorer.html>`
or run the :docs:`AUV Data-Mule Swarm showcase <showcases/maritimeswarm/doc/index.html>`.

.. tip:: Rule of Thumb — Choosing Acoustic vs. Optical Bearers

   Use **blue-green optics** (``OpticalInterface``) whenever an AUV or sensor
   can close to within 5–30 m in clear water (:math:`c \le 0.15\text{ m}^{-1}`)
   with aligned beams—it delivers megabit rates at less than half the sensor
   energy per observation. Fall back to **acoustics** (``AcousticInterface``)
   for omnidirectional coverage, turbid coastal water, or ranges beyond ~50 m,
   and always bind optical and acoustic interfaces to *separate* radio media.

Continue with :doc:`ch-underwater` for underwater mobility, multi-node channel
access, and routing, or jump to :doc:`ch-janus` for the standardized NATO JANUS
signaling service.
