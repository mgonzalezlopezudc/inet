# When should an acoustic receiver wake up?

**Moving a 401 ms listening window restored all three deliveries**
after a bottom reflection lengthened the route. The corrected schedule
used 119.917 mJ over 13 s, the same as the successful direct schedule.
An always-listening receiver on the direct link used 574 mJ.

![Recorded power during the first packet on the direct and bottom routes](doc/listening.png)

*Figure 1. Receiver power in green, packet arrival interval in blue.*
In A, the radio switches for 50 ms, waits 1 ms and receives for 300 ms.
In B, it goes to sleep with 83.333 ms of the packet still outstanding.
In C, both commands move later by 133.333 ms, preserving the window length.

## From geometry to a command

The [vertical link](listening.ini) places the transmitter and receiver at
depths of 200 and 50 m. The direct distance is 150 m. With a flat bottom
at 300 m, the reflected path travels 100 m down and 250 m up. At 1500 m/s
the extra 200 m takes 133.333 ms. This geometry differs from the
[horizontal reflection comparison](REFLECTION.md).

```mermaid
flowchart LR
    S["💤 Sleep<br/>1 mW"] -->|"Wake command"| W["Switching<br/>80 mW · 50 ms"]
    W --> I["🎧 Idle<br/>40 mW"]
    I -->|"Packet begins"| R["Receiving<br/>100 mW"]
    W -->|"Packet already started"| B["Busy<br/>60 mW"]
    R -->|"Packet completes"| I
    B -->|"Signal ends"| I
    I -->|"Sleep command"| S
    R -->|"Sleep interrupts packet"| S
```

*Figure 2. States used by this experiment.* The [schedule controller](../../src/inet/physicallayer/wireless/acoustic/AcousticListenSchedule.cc)
issues commands at absolute simulation times. INET's radio controls
switching and reception. Its state-based energy consumer reports power
to an ideal supply. The example uses explicit synthetic powers and an
instantaneous return to sleep. These values exclude the transmitter,
processor and other node loads.

## What the boundary tests show

Three 204-bit packets depart at 1, 6 and 11 s. The direct signal arrives
100 ms later. The table gives times relative to each departure.

| Case | Wake command | Ready | Sleep command | Delivered | Receiver energy |
|---|---:|---:|---:|---:|---:|
| ListenAlways | Always on | — | — | 3/3 | 574.000 mJ |
| ListenNever | Never | — | — | 0/3 | 13.000 mJ |
| ListenEarly | 0 ms | 50 ms | 450 ms | 3/3 | 125.650 mJ |
| ListenInFlight | 49 ms | 99 ms | 450 ms | 3/3 | 119.917 mJ |
| ListenLate | 51 ms | 101 ms | 450 ms | 0/3 | 83.623 mJ |
| ListenCut | 0 ms | 50 ms | 399 ms | 0/3 | 119.503 mJ |
| ListenAlternate | 0 ms on first and last | 50 ms | 450 ms | 2/3 | 88.100 mJ |
| ListenInstant | 51 ms | 51 ms | 450 ms | 3/3 | 113.683 mJ |
| ListenVertical | 49 ms | 99 ms | 450 ms | 3/3 | 119.917 mJ |
| ListenBottom | 49 ms | 99 ms | 450 ms | 0/3 | 104.917 mJ |
| ListenShifted | 182.333 ms | 232.333 ms | 583.333 ms | 3/3 | 119.917 mJ |

Finishing the switch 1 ms late misses the packet start. Removing the
switching delay with identical commands restores reception. Sleeping
1 ms early loses the packet after nearly all its energy cost has already
been incurred. The 1 ms margin illustrates a deterministic boundary.
Real timing uncertainty would require a separately justified margin.

## Use and verify

Add an [AcousticListenSchedule](../../src/inet/physicallayer/wireless/acoustic/AcousticListenSchedule.ned)
to a dedicated receiving radio initially asleep. Set `radioModule` and
supply increasing pairs such as `windows = "1.049s 1.45s 6.049s 6.45s"`.
An empty list leaves the radio asleep. Avoid commands during a transition
and avoid sharing mode control with a MAC. The windows are precomputed
and do not adapt to route changes automatically.

All eleven cases passed in release and debug. The [checker](check_listening.py)
compares mode changes and packet times, integrates both the consumer
and supply vectors, and independently calculates energy from state
durations. Four negative release tests rejected an unmatched command,
repeated times, a transition overlap and a receiver starting awake.

From the repository root with INET active, use fresh directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/listening-$mode" --mode "$mode" \
        --pattern 'acousticchannels/listening.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_listening.py "/tmp/listening-$mode"
done
python3 showcases/acousticchannels/plot_listening.py /tmp/listening-release
```
