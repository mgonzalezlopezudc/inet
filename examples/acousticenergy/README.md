# Acoustic modem electrical energy

Two stationary hosts exchange one UDP datagram over a 150 m acoustic link.
The generic radio reports its operating states to StateBasedEpEnergyConsumer,
and SimpleEpEnergyStorage integrates the electrical power over time.

Run the example with the acoustic networking and Power features enabled.

    inet -u Cmdenv -f omnetpp.ini

The electrical power values are synthetic. Receive idle uses 0.1 W, receiving
uses 0.2 W, energy-busy uses 0.3 W, and transmitting uses 1 W. They describe
the modem's electrical consumption independently of the 1 µW acoustic signal
power configured by the acoustic interface. Each host begins with 100 J.

The sensor transmits a 100-byte IPv4 packet with a 23-byte MAC header and
12-byte PHY header. At 1 kbps with a 0.1 s preamble, transmission lasts 1.18 s.
At 5 s the expected residual capacities are 98.438 J at the sensor and
99.382 J at the buoy, with 0.1 s propagation delay. The module fixture
tests/module/AcousticModemEnergy_1.test also checks an energy-busy receiver
and an idle control. These values establish the configured model's arithmetic.
