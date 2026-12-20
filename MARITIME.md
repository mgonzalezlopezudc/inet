# INET-Maritime

INET-Maritime is a branch of the [INET Framework](README.md) for simulating
communications at sea with OMNeT++. Use it to ask how a radio schedule,
missed acoustic message or intermittent contact changes what a vessel,
underwater vehicle or shore station can do.

![A vessel shares terrestrial and satellite links while an underwater sensor reaches shore through a relay and gateway buoy.](showcases/maritime/sea.svg)

**For a presentation**, open [the replay page](showcases/maritime/demo.html)
from a local checkout in a browser with H.264 playback. Three short clips
pair a question with the result of a control run. No simulator is needed
for playback. On GitHub, download the checkout first so the browser can
load the videos alongside the page.

## Choose a question

| Question | Start here | What to measure |
|---|---|---|
| Can position reports continue during a satellite transfer? | [Shared AIS and VDES radio](showcases/vdes/integrated/doc/index.rst) | Reports transmitted per ship and successful data transfers |
| Can an underwater vehicle find its sampling sites? | [Autonomous survey](tutorials/maritime/doc/autonomous-survey.rst) | True position error at each declared arrival |
| Can three vehicles agree after losing a round of bids? | [Fleet allocation](showcases/maritimecooperation/doc/fleet-autonomy.rst) | Vehicles committing to a task at 3 and 18 s |
| Can a vehicle afford to return? | [Charging and shared docking](showcases/maritimecooperation/doc/energy-shared-dock.rst) | Return time and stored energy at a common end time |
| Will a delayed observation still be useful ashore? | [Seabed-to-shore tutorial](tutorials/maritime/doc/index.rst) | Unique deliveries and record age after the next contact |

These are simulated experiments. The survey uses synthetic sensor errors.
Some fleet controllers know their own position exactly while peer reports
travel over the acoustic channel. Docking models messages and electrical
power, with mechanical capture omitted. The examples establish outcomes
for their configurations. Field performance and standards conformance
require separate validation.

## Build and run on Linux

Start with a working OMNeT++ installation and its C++ build tools.
The demonstration uses Bash, OMNeT++ 6.5.0, a release build of this
branch and Python 3.11 or later. No IDE, external traces or separately
installed INET release are required for these runs.
Adjust the OMNeT++ path and parallel job count for your machine.

Start in the directory where you want to create the checkout.

```bash
git clone --branch inet-maritime --single-branch https://github.com/mgonzalezlopezudc/inet.git inet-maritime
cd inet-maritime
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
opp_featuretool enable -r AcousticNetworking VdesExamples CooperativeUnderwaterNetworking
make -j4 MODE=release
```

In a new shell, return to the checkout root and repeat both `source`
commands. Check `command -v inet` if you have several checkouts. It should
point to this checkout's `bin/inet`. After changing features, rebuild.

### Confirm the first delivery

Run this from the checkout root. The subshell keeps the working directory
unchanged and prints the path to the saved results.

```bash
(
    cd tutorials/maritime || exit 1
    results=$(mktemp -d) || exit 1
    echo "$results"
    inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results" || exit 1
    grep -F 'buoy.app[0] packetReceived:count ' "$results"/*.sca
)
```

Expect a count of **3**. The seabed sensor sends three 48-byte datagrams
to a buoy 25 m away. To investigate a missing delivery, start with the
[acoustic link exercise](tutorials/maritime/doc/labs.rst).

### Reproduce the three replays

From the same shell, run the six simulations behind the comparisons.
The runner uses the Python standard library and the checkers in this
checkout. Keep Python assertions enabled.

```bash
python3 showcases/maritime/run_demo.py
```

| Comparison | Expected observation |
|---|---|
| `IntegratedVdes`, runs 0 and 1 | Successful VDE requests drop from 3 to 0. Each ship transmits 18 AIS reports in both runs. |
| `FleetTaskNominal` and `FleetTaskRecovery` | At 3 s the two runs have 3 and 0 commitments. At 18 s both have 3. |
| `EnergyMissionUnaware` and `EnergyMission` | Skipping the dock drains the battery. Charging first enables return at 32.855 s. At 40 s, 16.624 J remain. |

Each run writes a log, scalars and vectors below the printed temporary
directory. Save that directory and the output of `git rev-parse HEAD`
with your results. Two cases report unused settings. The satellite
topology sets ship and shore coordinates in
[VdesSatelliteHarbor.ned](examples/vdes/VdesSatelliteHarbor.ned), overriding
four general position settings. The recovery case replaces fixed noise
with scheduled noise, leaving the constant noise power unused.

## Go further

Use the [learning map](tutorials/maritime/doc/learning-map.rst) to select a
model and the [research suite](tests/maritime/README.md) to reproduce
complete comparisons. Additional studies have their own feature and Python
requirements. For the HTML manuals, follow the [site build guide](doc/src/README.md)
and open the maritime showcases. See the [license](LICENSE.md) and
[credits](CREDITS.md) for the framework.
