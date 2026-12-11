# WHOI FSK Rate 0 timing reference

The offline descriptor records a 32-byte modem service unit, 4 kHz of bandwidth and 3.9 s of packet duration. The 5 s signal with cycle initiation (CI) is documented separately by the manufacturer. The descriptor covers the packet duration alone. The table’s 80 bps value does not determine the packet duration. [WHOI Packet Burst Rates](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/).

Run the checker from the repository root with the retained manufacturer HTML and the simulation time resolution to be checked.

```sh
python3 examples/acousticmodems/check_modem_profile.py \
    examples/acousticmodems/whoi-fsk-rate0.json \
    --source /path/to/retained/whoi-timing.html \
    --service-bits 256 --time-scale-exponent -9
python3 -m unittest discover -s examples/acousticmodems -p test_modem_profile.py -v
```

The expected result at nanosecond resolution is 3,900,000,000 ticks. The checker requires the exact source digest because the live page may change. The unit tests use a synthetic artifact and exercise the same validation without a network connection. [Qualification record and retained source location](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).

## Timing comparison

| Case | Interval | Basis |
|---|---:|---|
| WHOI FSK Rate 0 service unit | 3.9 s | Manufacturer packet timing for 32 service bytes |
| WHOI signal with CI | 5.0 s | Manufacturer aggregate timing including cycle initiation |
| Generic synthetic control | 1.1 s | 1,000 bits at 1,000 bit/s plus 0.1 s preamble |

The generic control uses its own frame length and rate. The energy fixture uses separate synthetic state powers and checks both idle-power configurations over ten seconds. A calibrated reception comparison depends on matched whole-frame trials and phase timings. [Qualification evidence](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).
