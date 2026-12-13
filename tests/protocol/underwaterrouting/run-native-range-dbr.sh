#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-3.0-or-later

# Capture radio observations, export the solver's depth traces, and replay them
# through the production DBR fixture. The output directory must be new.
set -euo pipefail

if [[ $# != 2 || ( $1 != debug && $1 != release ) ]]; then
    echo "usage: $0 debug|release NEW_OUTPUT_DIRECTORY" >&2
    exit 2
fi

mode=$1
output=$2
repo=$(git rev-parse --show-toplevel)
mkdir "$output"
output=$(cd "$output" && pwd)
mkdir "$output/lib" "$output/capture" "$output/dbr"
suffix=
if [[ $mode == debug ]]; then suffix=_dbg; fi
cp --reflink=auto "$repo/src/libINET$suffix.so" "$output/lib/"
export LD_LIBRARY_PATH="$output/lib:$repo/src:${LD_LIBRARY_PATH:-}"

capture_test="$repo/tests/module/NativeRangeDbrCapture.test"
opp_test gen -w "$output/capture" "$capture_test"
(
    cd "$output/capture"
    opp_makemake -f --deep -o CaptureRange -I"$repo/src" -L"$output/lib" "-lINET$suffix"
    make -j2 MODE="$mode"
)
ldd "$output/capture/CaptureRange$suffix" > "$output/capture-libraries.txt"
opp_test run -w "$output/capture" -p "$output/capture/CaptureRange$suffix" \
    -a -n "'.:$repo/src'" -- "$capture_test" | tee "$output/capture.log"

python3 - "$output" <<'PY'
import csv
import sys
from pathlib import Path

output = Path(sys.argv[1])
source = output / "capture" / "NativeRangeDbrCapture"
header = ["frameId", "referenceId", "timeNs", "valueM", "valid", "availableNs"]
rows = []
for index, expected in enumerate(("origin", "east", "south", "up")):
    with (source / f"native-{index}.csv").open(newline="") as stream:
        reader = csv.reader(stream)
        if next(reader) != header:
            raise ValueError("unexpected native capture header")
        records = list(reader)
    if len(records) != (2 if index == 0 else 1) or any(row[1] != expected for row in records):
        raise ValueError("unexpected native capture rows")
    rows.extend(records)
for name, selected in (("fresh.csv", [row for row in rows if row[4] == "1"]), ("withdraw.csv", rows)):
    with (output / name).open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(selected)
staggered = []
for index, expected in enumerate(("origin", "east", "south", "up"), start=4):
    with (source / f"native-{index}.csv").open(newline="") as stream:
        reader = csv.reader(stream)
        if next(reader) != header:
            raise ValueError("unexpected native staggered capture header")
        records = list(reader)
    if len(records) != (3 if index == 4 else 1) or any(row[1] != expected for row in records):
        raise ValueError("unexpected native staggered capture rows")
    staggered.extend(records)
with (output / "staggered.csv").open("x", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(header)
    writer.writerows(staggered)
PY

dbr_test="$repo/tests/protocol/underwaterrouting/DbrEstimateReplay.test"
opp_test gen -w "$output/dbr" "$dbr_test"
(
    cd "$output/dbr"
    opp_makemake -f --deep -o NativeDbr -I"$repo/src" -L"$output/lib" "-lINET$suffix"
    make -j2 MODE="$mode"
)
ldd "$output/dbr/NativeDbr$suffix" > "$output/dbr-libraries.txt"
dbr_case="$output/dbr/DbrEstimateReplay"
exporter="$repo/examples/syntheticacousticranging/export_dbr_depth.py"
rm "$dbr_case"/solver-{expires,after,withdraw,staggered}.xml
python3 -B "$exporter" "$output/fresh.csv" "$dbr_case/solver-expires.xml" \
    --frame static-lab --surface-z-m 5 --max-age-ns 1427999999 --end-ns 1799999999
python3 -B "$exporter" "$output/fresh.csv" "$dbr_case/solver-after.xml" \
    --frame static-lab --surface-z-m 5 --max-age-ns 1428000000 --end-ns 1799999999
python3 -B "$exporter" "$output/withdraw.csv" "$dbr_case/solver-withdraw.xml" \
    --frame static-lab --surface-z-m 5 --max-age-ns 2128000000 --end-ns 2200000000
python3 -B "$exporter" "$output/staggered.csv" "$dbr_case/solver-staggered.xml" \
    --frame static-lab --surface-z-m 5 --max-age-ns 5000000000 --end-ns 3500000000
python3 - "$dbr_case/solver-staggered.xml" <<'PY'
import sys
from xml.etree import ElementTree

root = ElementTree.parse(sys.argv[1]).getroot()
rows = [(row.tag, int(row.attrib["timeNs"])) for row in root]
expected = [
    ("withdraw", 0),
    ("withdraw", 706309402),
    ("withdraw", 808422166),
    ("withdraw", 908422166),
    ("estimate", 1008422166),
    ("withdraw", 1500000000),
    ("estimate", 2206309402),
]
expected_estimates = [
    {"timeNs": "1008422166", "depthMm": "4000", "validUntilNs": "5372000001"},
    {"timeNs": "2206309402", "depthMm": "4000", "validUntilNs": "5472000001"},
]
estimates = [row.attrib for row in root if row.tag == "estimate"]
if rows != expected or estimates != expected_estimates:
    raise ValueError(f"unexpected staggered depth transitions: {rows}")
PY
(
    cd "$dbr_case"
    "../NativeDbr$suffix" -u Cmdenv -n ".:$repo/src" -r 13..16 \
        omnetpp.ini _defaults.ini | tee "$output/dbr.log"
)
for scenario in 13 14 15 16; do
    grep -Fq "DBR estimate replay passed scenario $scenario" "$output/dbr.log"
done
grep -Fq "Run statistics: total 4, successful 4" "$output/dbr.log"
grep -Fq 'scalar DbrEstimateReplayFixture.relay.app[0] estimateUnavailable 2' "$dbr_case/results/case-16.sca"
grep -Fq 'scalar DbrEstimateReplayFixture.relay.app[0] estimateDiscards 1' "$dbr_case/results/case-16.sca"
