# Optical sensor transfer during a survey

A survey vehicle sends one 16-byte synthetic water-quality observation at 1, 4 and 7 s. Run the example from this directory. The configurations select fixed aligned axes, fixed misalignment or a prescribed 3D survey track.

```sh
inet -u Cmdenv -c Survey omnetpp.ini
```

In the survey the sender starts 10 m from the logger and moves laterally to a 10 m offset at 4 s. The angle to the logger is then 45°, outside the configured 20° cone. The sender returns to its starting position by 6 s. The simulation uses a fixed attitude throughout.

| Configuration | Expected observations at the UDP sink |
|---|---:|
| Aligned | 3 |
| Misaligned | 0 |
| Survey | 2 |

The interface uses the isolated optical power model and a half-duplex MAC without acknowledgements. Wavelength, extinction, refractive index and aperture are synthetic parameters. The example runs without an electrical energy consumer.
