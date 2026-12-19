"""Produce a portable illustrated mission report from the checked run pairs."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import base64
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "report"))
from figures import BLUE, SEA, OCHRE, MUTED, INK, GRID, Diagram


def figure(drawing, caption):
    title = drawing.root.find("title").text
    data = base64.b64encode(ET.tostring(drawing.root, encoding="utf-8")).decode()
    return (f'<figure><img alt="{title}" src="data:image/svg+xml;base64,{data}">'
            f'<figcaption>{caption}</figcaption></figure>')


def route():
    drawing = Diagram("Two submerged sources reach shore through a buoy and a scheduled relay", 262)
    for x, y, icon, name, note, color in [
            (118, 65, "sensor", "Sensor 42", "Light or sound", BLUE),
            (118, 196, "auv", "AUV 202", "Sound only", BLUE),
            (380, 130, "buoy", "Surface buoy", "Select a service", SEA),
            (656, 65, "satellite", "Satellite", "Allocated uplink", BLUE),
            (656, 196, "relay", "Coastal UDP", "Wired control", BLUE),
            (946, 130, "shore", "Relay → shore", "Timed contact", SEA)]:
        drawing.box(x-114, y-52, 228, 104, color)
        drawing.icon(icon, x-78, y, 56)
        drawing.text(x+29, y-5, name, 19, color, True)
        drawing.text(x+29, y+21, note, 16, INK)
    for y, offset in [(65, -20), (196, 20)]:
        drawing.arrow(233, y, 264, 130+offset)
        drawing.arrow(495, 130+offset, 540, y)
        drawing.arrow(771, y, 830, 130+offset)
    return figure(drawing, "1  ·  The relay can store observations while its shore contact is closed. "
                  "A handoff at the buoy alone cannot establish delivery.")


def outcomes(pairs):
    drawing = Diagram("First shore receipts as a share of generated observations", 448)
    for x, heading in [(15, "Exercise"), (276, "Control"), (558, "Intervention"), (842, "Radio energy change")]:
        drawing.text(x, 26, heading, 18, INK, True, "start")
    for i, (name, (before, after)) in enumerate(pairs.items()):
        y = 62 + i*48
        drawing.text(15, y+7, name, 20, INK, True, "start")
        for x, run, color in [(276, before, BLUE), (558, after, SEA)]:
            offered, _, delivered, _ = run["counts"]
            for width, fill in [(174, GRID), (174*delivered/offered, color)]:
                ET.SubElement(drawing.root, "rect", x=str(x), y=str(y-10), width=str(width),
                              height="21", rx="4", fill=fill)
            drawing.text(x+188, y+7, f"{delivered}/{offered}", 19, color, True, "start")
        delta = after["radioJoules"] - before["radioJoules"]
        drawing.text(1014, y+7, f"{delta:+.2f} J" if delta else "0.00 J", 20,
                     OCHRE if delta > 0 else SEA if delta < 0 else MUTED, True, "end")
    return figure(drawing, "2  ·  Bars show the share received at least once. Energy is the change in combined "
                  "sensor, vehicle and buoy battery use over 240 s. The reef experiment changes the offer count.")


def storm(pair):
    drawing = Diagram("How the same six storm observations fare under two local path choices", 364)
    for i, record in enumerate(pair[0]["records"]):
        x = 278 + 142*i
        drawing.icon("sensor" if record["source"] == 42 else "auv", x, 47, 62)
        drawing.text(x, 103, f'{record["created"]:.0f} s', 20, INK, True)
        for j, run in enumerate(pair):
            r = run["records"][i]
            y = 159+83*j
            ok = r["received"] is not None
            color = SEA if ok else OCHRE
            drawing.box(x-63, y-30, 126, 62, color)
            drawing.text(x, y+7, f'{r["received"]:.1f} s' if ok else "Lost", 21, color, True)
    for y, label in [(103, "Generated"), (166, "Fixed arrival"), (249, "Fallback arrival")]:
        drawing.text(16, y, label, 21, INK, True, "start")
    drawing.text(278, 317, "Optical miss", 20, OCHRE, True)
    drawing.text(704, 317, "Noise pulse", 20, OCHRE, True)
    for x in (278, 704):
        ET.SubElement(drawing.root, "path", d=f"M{x} 277 v15", stroke=OCHRE, attrib={"stroke-width": "2"})
    return figure(drawing, "3  ·  Each column follows one original observation. The boxes give absolute times "
                  "of first receipt at shore. Both runs use the same source bytes and creation times.")


def margins(run):
    drawing = Diagram("Estimated acoustic margin from 64 to 77 seconds during the storm", 305)
    def x(t):
        return 95 + (t-64)*72
    def y(db):
        return 137 - 1.8*db
    ET.SubElement(drawing.root, "rect", x=str(x(70)), y="23", width="144", height="228", fill="#fff1df")
    for level in (40, 0, -40):
        drawing.text(80, y(level)+6, f"{level} dB", 17, MUTED, False, "end")
        ET.SubElement(drawing.root, "path", d=f"M95 {y(level)} h936",
                      stroke=GRID if level else MUTED, attrib={"stroke-width": "2"})
    points = []
    for t in range(64, 78):
        if points:
            points.append((x(t), points[-1][1]))
        points.append((x(t), y(run["environment"][t]["marginDb"])))
        drawing.text(x(t), 280, f"{t} s", 17)
    ET.SubElement(drawing.root, "polyline", points=" ".join(f"{a},{b}" for a, b in points),
                  stroke=BLUE, fill="none", attrib={"stroke-width": "4"})
    for t in (66, 71, 76):
        level = run["environment"][t]["marginDb"]
        color = SEA if level > 0 else OCHRE
        ET.SubElement(drawing.root, "circle", cx=str(x(t)), cy=str(y(level)), r="8", fill=color)
        drawing.text(x(t), y(level)-21, f"{level:+.1f} dB", 19, color, True)
    return figure(drawing, "4  ·  Dots mark the vehicle’s three sends. The shaded interval is a synthetic "
                  "90 dB noise increase from 70 s up to 72 s. Samples are calculated once per second.")


def contact_chart(pairs):
    drawing = Diagram("When the shore received the first and last distinct records in three exercises", 398)
    for t in (60, 100, 140, 180, 220):
        x = 292 + (t-60)*4.45
        ET.SubElement(drawing.root, "path", d=f"M{x} 40 v340", stroke=GRID, attrib={"stroke-width": "2"})
        drawing.text(x, 28, f"{t} s", 18)
    for i, name in enumerate(("Tsunami", "Port", "Arctic")):
        for j, run in enumerate(pairs[name]):
            y = 72+i*116+j*46
            color = SEA if j else BLUE
            drawing.text(12, y+6, name if not j else "", 19, INK, True, "start")
            drawing.text(130, y+6, "Intervention" if j else "Control", 18, color, True, "start")
            for start, stop in run["contacts"]:
                ET.SubElement(drawing.root, "rect", x=str(292+(start-60)*4.45), y=str(y-13),
                              width=str((stop-start)*4.45), height="26", fill=GRID, rx="2")
            first = min(r["received"] for r in run["records"] if r["received"] is not None)
            for record in run["records"]:
                if record["received"] is not None:
                    x = 292 + (record["received"]-60)*4.45
                    ET.SubElement(drawing.root, "path", d=f"M{x} {y-10} v20", stroke=color,
                                  attrib={"stroke-width": "2"})
            drawing.text(282+(first-60)*4.45, y+6, f"{first:.0f}", 16, color, True, "end")
    return figure(drawing, "5  ·  Pale bands show configured contact times. Each tick records one unique arrival. "
                  "Numbers give the first arrival in seconds. Closely spaced port ticks can overlap.")


def feedback():
    drawing = Diagram("A report from shore returns through a scheduled reverse contact", 241)
    for x, icon, label, note in [(155, "coaststation", "Ground relay", "Retain the original"),
                                (540, "shore", "Shore sink", "Issue delivery report"),
                                (925, "relay", "Ground relay", "Retire matching copy")]:
        drawing.box(x-131, 12, 262, 170, BLUE if x == 540 else SEA)
        drawing.icon(icon, x, 59, 72)
        drawing.text(x, 124, label, 22, INK, True)
        drawing.text(x, 155, note, 18)
    for x, label in [(288, "Data"), (673, "Report")]:
        drawing.arrow(x, 91, x+113, 91)
        drawing.text(x+56, 71, label, 19, INK, True)
    drawing.text(540, 224, "80–90 s forward contact      •      85–95 s reverse contact      •      110–160 s next opportunity",
                 18, MUTED, True)
    return figure(drawing, "6  ·  The left and right boxes show the same relay at different times. "
                  "Without a timely return contact, its stored copy remains eligible for the next transfer.")


def calibration():
    drawing = Diagram("Two turnaround times let the initiator estimate the anchor clock rate", 255)
    for x, icon, name in [(140, "auv", "Initiator"), (940, "anchor", "Anchor")]:
        drawing.box(x-117, 41, 234, 162, BLUE)
        drawing.icon(icon, x, 94, 77)
        drawing.text(x, 175, name, 23, INK, True)
    for y, wait in [(64, 60), (164, 200)]:
        drawing.arrow(264, y, 817, y, BLUE)
        drawing.text(540, y-15, f"Request {wait} ms turnaround", 20, BLUE, True)
        ET.SubElement(drawing.root, "path", d=f"M814 {y+42} h-545 l14 -7 v14 l-14 -7", fill=SEA,
                      stroke=SEA, attrib={"stroke-width": "2"})
        drawing.text(540, y+31, "Report elapsed anchor time", 18, SEA, True)
    return figure(drawing, "7  ·  The initiator divides the change in anchor time by the change in round-trip time. "
                  "Stable travel time cancels. Motion between requests can bias the answer.")


def fleet():
    drawing = Diagram("Fleet deliveries for two or four satellites and one or two ground stations", 260)
    for i, count in enumerate([2, 4]):
        x = 420 + i*392
        drawing.icon("satellite", x-100, 40, 65)
        drawing.text(x+20, 49, f"{count} satellites", 22, INK, True)
    for j in (0, 1):
        y = 110 + 97*j
        drawing.icon("coaststation", 40, y, 68)
        drawing.text(160, y+6, "1 station" if not j else "2 stations", 21, MUTED, True)
        for i in (0, 1):
            x = 420 + i*392
            n = 12 if i and j else 9
            color = SEA if n == 12 else BLUE
            drawing.box(x-159, y-37, 318, 74, color)
            for k in range(12):
                ET.SubElement(drawing.root, "circle", cx=str(x-137+k*16), cy=str(y), r="6",
                              fill=color if k < n else "white", stroke=color)
            drawing.text(x+99, y+7, f"{n}/12", 22, color, True)
    return figure(drawing, "8  ·  Each filled dot is a delivered observation in a separate analytical study. "
                  "Only the combination of four satellites and two ground stations delivered all twelve.")


STYLE = """
@page {size:A4; margin:16mm 17mm 17mm; @bottom-right { content:counter(page) "    /    " counter(pages); font:9pt sans-serif; color:#48657a } }
*{box-sizing:border-box}body{margin:0;background:#e8f1f5;color:#143852;font:16px/1.53 "DejaVu Sans",sans-serif}
section{max-width:915px;margin:26px auto;background:#fff;padding:5%;box-shadow:0 6px 24px #10334b10}
header{color:#006e65;font-size:.81em;font-weight:700;letter-spacing:.11em;border-top:4px solid #007669;padding-top:10px}
h1,h2,h3{line-height:1.15;letter-spacing:-.03em}h1{font-size:2.55em;margin:.47em 0 .28em}
h2{font-size:2.05em;margin:.56em 0 .38em}h3{font-size:1.16em;margin:1.11em 0 .3em}
p{margin:.5em 0 .75em}strong{color:#006e65}.lead{font-size:1.15em;color:#27566e}
figure{margin:1.15em 0}img{width:100%;display:block}figcaption,small{font-size:.875em;color:#466278;line-height:1.42}
figcaption{margin-top:.45em}aside{background:#e8f6f1;border-left:4px solid #007669;padding:.8em 1em;margin:1em 0}
table{width:100%;border-collapse:collapse;font-size:.94em}td,th{padding:.49em .4em;border-bottom:1px solid #d5e5ee;text-align:left;vertical-align:top}
th{background:#eaf4fb}td:first-child{width:22%;font-weight:bold}code{overflow-wrap:anywhere}
@media print{body{background:white;font-size:10.4pt;line-height:1.44}section{margin:0;padding:0;box-shadow:none;break-before:page}
section:first-child{break-before:auto}figure{break-inside:avoid}h1{font-size:2.35em}}
@media(max-width:600px){body{font-size:14px}section{margin:0 0 12px}h1,h2{font-size:1.8em}}
"""


def render(runs, output, pdf=False):
    pairs = {a["mission"]: (a, b) for a, b in zip(runs[::2], runs[1::2], strict=True)}
    storm_pair = pairs["Storm"]
    pulse = storm_pair[1]["environment"][71]
    first = storm_pair[1]["records"][0]
    peak, filtered = (max(row["celsius"] for row in run["temperature"]) for run in pairs["Reef"])
    ingress = next(t for event, t in first["events"] if event == "ingress0")
    html = f"""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>From seabed to shore · Eight maritime mission experiments</title><style>{STYLE}</style>
<main><section><header>INET MARITIME　 /　 01　 MISSION RESULTS</header>
<h1>From seabed to shore</h1>
<p class="lead">Six interventions delivered more observations. A seventh brought a test alarm
to shore 45 seconds earlier. Filtering reef data saved energy but understated the peak
by {peak-filtered:.1f} °C.</p>
{route()}
<h3>What reached shore?</h3>
{outcomes(pairs)}
<aside><strong>Start at the first missing event.</strong> The offshore control lost three readings
before they reached the buoy. The port control accepted all six at the buoy but ran out of forwarding time.
Each delivered three of six, for different reasons.</aside>
<small>Sixteen INET packet simulations · seed set 0 · 240 s per run · synthetic workloads.
Each pair tests a specific intervention. These are controlled examples with no field calibration.</small>
</section>
<section><header>INET MARITIME　 /　 02　 A RECORD IN DETAIL</header>
<h2>Two losses in one storm</h2>
<p class="lead">The seabed sensor can change links. The autonomous underwater vehicle (AUV)
has only an acoustic modem. That difference explains why one loss is recoverable here.</p>
{storm(storm_pair)}
<h3>64 s · The optical path is misaligned</h3>
<p>Buoy pitch reaches about 30° in magnitude when the sensor sends its first record.
The optical field of view has a 20° half-angle. The intervention checks the current geometry
and power, then sends acoustically. The buoy admits the record at {ingress:.3f} s.
Shore sees it at {first['received']:.3f} s, after the satellite transfer and the ground contact.</p>
<h3>71 s · The acoustic path loses its margin</h3>
{margins(storm_pair[0])}
<p>At 71 s the estimated signal is {pulse['rxDbm']:.1f} dBm. The integrated noise is
{pulse['noiseDbm']:.1f} dBm. With a 3 dB threshold, the signal falls {abs(pulse['marginDb']):.1f} dB short.
The packet trace independently shows no buoy admission for this send.</p>
<small>The overlay uses the recorded transmit power, constant sound speed, spreading, centre-frequency
absorption and band noise. It omits simultaneous transmissions. It illustrates the link budget
between the vehicle and buoy. Only the recorded application events establish delivery.</small></section>
<section><header>INET MARITIME　 /　 03　 PAIRED INTERVENTIONS</header>
<h2>When the contact matters</h2>
<p class="lead">The synthetic warning reached shore about one second after generation with a reserved
contact. The normal schedule took about 46 seconds. Both delivered all six records.</p>
{contact_chart(pairs)}
<table><thead><tr><th>Exercise</th><th>Change and observed effect</th></tr></thead><tbody>
<tr><td>Tsunami</td><td>Reserve 65–66 s for the first test alarm. The ordinary contact still opens at 110 s.
The experiment begins with a supplied alert and tests transport only.</td></tr>
<tr><td>Port</td><td>Reduce spacing from 1 s to 0.5 s in a 110–113 s contact. The same three seconds
now admit six transfers. This tests relay capacity under a short deadline.</td></tr>
<tr><td>Arctic</td><td>Move an 18 s window from 218 s to 205 s. Two more observations arrive
before their 150 s lifetimes expire. The schedule represents sparse service.</td></tr>
<tr><td>Offshore</td><td>At optical extinction of 0.4 per metre, the alternative sends acoustically.
Recovering three sensor records costs 13.35 J across the local radios.</td></tr>
<tr><td>Rescue</td><td>Copy each optical beacon onto the acoustic path. Two additional beacons arrive.
One duplicate also reaches shore. Duplicate suppression preserves the count of six.</td></tr>
<tr><td>Reef</td><td>Keep four of seven sensor samples. The {peak:.1f} °C peak at 70 s is suppressed.
Shore sees a maximum of {filtered:.1f} °C. Radio use falls by 3.70 J.</td></tr>
<tr><td>Cable</td><td>At 2 m/s, widen the assumed Doppler tolerance from 1 to 20 Hz. Three more vehicle
records arrive. This sensitivity trial changes the receiver assumption.</td></tr>
</tbody></table>
<p><small>The storm pair appears on page 2. All eight use a shared local geometry. The names describe
communications exercises. There is no hazard detector, emergency procedure, ice model, port traffic
generator or validated equipment specification in these pairs.</small></p></section>
<section><header>INET MARITIME　 /　 04　 FEEDBACK AND VERIFICATION</header>
<h2>What did the sender learn?</h2>
<p class="lead">A local submission, a radio acknowledgement and a shore receipt answer
different questions. Three separate experiments tested which evidence can change a later decision.</p>
{feedback()}
<h3>Retiring a stored copy</h3>
<p>In the bundle protocol experiment, the control made 11 data submissions for six unique
observations. Five matching return reports cut that to six data submissions. A short return
window allowed two reports and left three duplicates. Report traffic consumes capacity.</p>
<h3>Choosing the next service</h3>
<p>The gateway experiment uses ideal instantaneous notification from shore. A 1 s confirmation
budget made the first bundle time out for scoring. The next four records used UDP. The first
arrival moved from 82.000 to 66.001 s and the delayed bundle still arrived. With a 30 s
budget all five records used bundles.</p>
<h3>Waiting before switching back</h3>
<p>The acoustic controller tried a failing primary channel again after one or three successful
secondary intervals. Waiting longer cut switches from four to two and increased delivery from
four to six of eight. Fixed primary delivered zero, fixed secondary all eight.</p>
<aside><strong>How I checked the evidence.</strong> I matched source bytes across each mission
pair, except where reef sampling deliberately changed. I then checked record identity through
each handoff, matched first arrivals to the shore delay vector and reconciled counters. Release
and debug produced identical mission JSON in the reference run.</aside>
<small>The three feedback studies above are separate reference results. To reproduce the mission
figures, run <code>python3 run.py --run /tmp/ocean-runs --report /tmp/ocean-report --pdf</code>
in <code>showcases/maritimecapstone/missions</code> with INET and OMNeT++ loaded.
Use a fresh run directory. The accompanying guide lists the other studies and limitations.</small>
</section>
<section><header>INET MARITIME　 /　 05　 UNDERWATER EXPERIMENTS</header>
<h2>Timing, power and recovery</h2>
<p class="lead">Before changing the routing policy, I checked two other reasons a packet can
go missing. The relay may have no usable position fix, or the decoder may still be starting.</p>
{calibration()}
<h3>Ranging with a drifting anchor</h3>
<p>In the native ranging test the anchor clock ran 1% fast. Treating it as exact left the
relay unable to forward any of four observations. Two exchanges estimated its rate as
1.01 to within 0.000001. Two observations then arrived. The time spent on extra requests
delayed the first usable position. This experiment assumes a known initiator rate and stable range.</p>
<h3>Three ways to spend the same wake interval</h3>
<table><thead><tr><th>JANUS case</th><th>Startup</th><th>Initial charge</th><th>Charge left</th><th>Received</th></tr></thead>
<tbody><tr><td>Reference</td><td>0.5 s</td><td>1 J</td><td>0.245 J</td><td>Both frames</td></tr>
<tr><td>Late</td><td>2.3 s</td><td>1 J</td><td>0.065 J</td><td>Neither</td></tr>
<tr><td>Depleted</td><td>0.5 s</td><td>0.45 J</td><td>0 J</td><td>Announcement</td></tr></tbody></table>
<p>The native receiver uses 200 mW during startup, 100 mW while decoding and 1 mW in standby.
Startup occupies part of the seven-second wake window. The late decoder misses the announcement.
The depleted receiver hears it and runs out before the second frame.</p>
<h3>Recovering a survey</h3>
<p>I interrupted a westbound vehicle at 2 s in the event planner. A repair at 25 s allowed
the vehicle to collect the pending sample at 30 s. The command handler ignored a duplicate
and rejected a command at expiry. Only the initial assignments drove the INET packet simulations.</p>
<aside><strong>Check the energy calculation independently.</strong> In the two-vehicle collection
test, a 3 W drive for 10 and 14 s predicts 30 and 42 J. Subtracting the radio-only control
isolated both drive costs to within 6 µJ across the saved runs.</aside>
<small>These are additional reference experiments. The vehicle profiles and decoder powers
are synthetic. The planner’s recovery events run separately from the native vehicle tracks.</small>
</section>
<section><header>INET MARITIME　 /　 06　 SCALE AND EVIDENCE</header>
<h2>What changes at fleet scale?</h2>
<p class="lead">Adding satellites alone left three observations undelivered. A second ground
station only helped when the constellation also grew. The conclusion applies to this geometry.</p>
{fleet()}
<p>Four vessels at equatorial longitudes 0°, 10°, 25° and 85° each offer three records.
Ground stations are at 0° and, when present, 85°. One-second slots approximate visibility,
channel occupation and forwarding over a 240 s horizon. The model tests route choices and
coverage gaps without simulating broadband waveforms.</p>
<h3>Can a partial transfer survive a restart?</h3>
<p>I replayed six simulated records through an analytical contact planner. It compresses
groups of up to three observations and forms three coded pieces. Any two recover a group.
The SQLite store preserves partial groups across restarts. On seed 0, both policies used five
transmissions and 205 bytes. Adaptive replication moved the last three deliveries from
170.768 s to 141.536 s. This result is for one synthetic sequence of contact openings and losses.</p>
<h3>Three checks on the model</h3>
<table><tbody><tr><td>Independent simulator</td><td>SimPy matched all 12 reception counts in a stationary
direct-path grid. Mean application delays agreed within 0.365 ns in the ten cells with arrivals.</td></tr>
<tr><td>Coverage</td><td>One representative per maritime INI completed. Of 54 checks, 53 used a 1 s horizon.
The scheduled observation case ran for its configured 40 s to check the full workload.</td></tr>
<tr><td>Measurements</td><td>Two real BELLHOP checks require the qualified solver.
The modem inventory lacks enough independent recording groups for the proposed field test.
The calibration tests used synthetic outcomes.</td></tr></tbody></table>
<aside><strong>Interpretation.</strong> The mission figures on pages 1–3 use one seed.
Pages 4–6 summarize separate reference studies. Deployment conclusions require representative
sea states, contacts and traffic.</aside></section></main></html>"""
    output.mkdir(parents=True, exist_ok=True)
    (output / "index.html").write_text(html, encoding="utf-8")
    if pdf:
        from weasyprint import HTML
        HTML(string=html).write_pdf(output / "report.pdf")
