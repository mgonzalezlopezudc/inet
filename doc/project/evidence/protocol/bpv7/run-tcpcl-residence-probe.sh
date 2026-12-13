#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-3.0-or-later

set -euo pipefail

if [[ $# != 3 || ( $1 != debug && $1 != release ) ]]; then
    echo "usage: $0 debug|release INET_LIBRARY_DIRECTORY NEW_OUTPUT_DIRECTORY" >&2
    exit 2
fi

mode=$1
library=$(cd "$2" && pwd)
mkdir "$3"
work=$(cd "$3" && pwd)
repo=$(git rev-parse --show-toplevel)
evidence="$repo/doc/project/evidence/protocol/bpv7"
fixture="$evidence/BundleTcpResidenceProbe.test"
suffix=
if [[ $mode == debug ]]; then suffix=_dbg; fi

export LD_LIBRARY_PATH="$library:$repo/src:${LD_LIBRARY_PATH:-}"
opp_test gen -w "$work" "$fixture"
python3 - "$repo/src/inet/applications/dtn/tcpcl/BundleTcpCla.cc" "$work" <<'PY'
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
guard = (
    '    if (agent->par("maxDataBundleResidence").intValue() != 0)\n'
    '        throw cRuntimeError("The data bundle residence cap cannot be combined with TCPCL");\n'
)
if source.count(guard) != 1:
    raise SystemExit("Cannot identify the exact TCPCL compatibility guard")
source = re.sub(r"\bBundleTcpCla\b", "ResidenceProbeTcpCla", source.replace(guard, ""))
(Path(sys.argv[2]) / "ResidenceProbeTcpCla.cc").write_text(source)
PY

(
    cd "$work"
    opp_makemake -f --deep -o TcpResidenceProbe -I"$repo/src" -L"$library" "-lINET$suffix"
    make -j2 MODE="$mode"
)
ldd "$work/TcpResidenceProbe$suffix" > "$work/loaded-libraries.txt"
grep -Fq "$library/libINET$suffix.so" "$work/loaded-libraries.txt"
opp_test run -w "$work" -p "$work/TcpResidenceProbe$suffix" \
    -a -n "'.:$repo/src'" -- "$fixture" | tee "$work/probe.log"

if (
    cd "$work/BundleTcpResidenceProbe"
    "../TcpResidenceProbe$suffix" -u Cmdenv -n ".:$repo/src" -r 2 \
        '--*.sensor.app[0].bypassGuard=false' --output-scalar-file=guard.sca
) > "$work/guard.log" 2>&1; then
    echo "Ordinary TCPCL accepted the configured residence cap" >&2
    exit 1
fi
grep -F 'The data bundle residence cap cannot be combined with TCPCL' "$work/guard.log"
