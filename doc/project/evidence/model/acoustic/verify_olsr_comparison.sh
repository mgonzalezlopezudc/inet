#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-3.0-or-later

set -euo pipefail

repo=$(git rev-parse --show-toplevel)
mode=${1:-typed}
case "$mode" in
    typed|raw) ;;
    *) echo "usage: $0 [typed|raw]" >&2; exit 2 ;;
esac
work=$(mktemp -d)
pin=86db38c5b3a47e0c484afe4c96f5d2a4c5eab507
base=https://raw.githubusercontent.com/aarizaq/inetmanet-4.x
echo "OLSR probe files and results are in $work"

mkdir -p "$work"/inet/routing/extras/{base,olsr}
curl -fsSL --retry 2 "https://api.github.com/repos/aarizaq/inetmanet-4.x/git/trees/$pin?recursive=1" >"$work/tree.json"
python3 - "$work/tree.json" <<'PY' >"$work/files"
import json
import sys

for item in json.load(open(sys.argv[1]))["tree"]:
    path = item["path"]
    if path == "src/inet/routing/extras/Olsr.ned" or (
        path.startswith(("src/inet/routing/extras/olsr/", "src/inet/routing/extras/base/"))
        and path.endswith((".cc", ".h", ".msg", ".ned", "/license"))
    ):
        print(path)
PY
test -s "$work/files"
while IFS= read -r path; do
    curl -fsSL --retry 2 "$base/$pin/$path" -o "$work/${path#src/}"
done <"$work/files"

cd "$work"
python3 - "$mode" <<'PY'
from pathlib import Path
import re
import sys

hook = (
    r"if \(msg->findTag<InterfaceInd>\(\)\)\n\s*"
    r"(?:agent_->)?getNetworkProtocol\(\)->enqueueRoutingHook\(msg, IHook::Type::PREROUTING\);\n\s*"
    r"else\n\s*(?:agent_->)?getNetworkProtocol\(\)->enqueueRoutingHook\(msg, IHook::Type::LOCALOUT\);\n\s*"
    r"(?:agent_->)?getNetworkProtocol\(\)->reinjectQueuedDatagram\(msg\);"
)
for suffix in (".cc", ".h"):
    path = Path("inet/routing/extras/base/ManetRoutingBase" + suffix)
    revised, count = re.subn(hook, 'throw cRuntimeError("Unused fork direct-packet injection is unavailable in this OLSR probe");',
                             path.read_text())
    if count != 1:
        raise ValueError(f"{path}: expected one direct-injection implementation")
    path.write_text(revised)

if sys.argv[1] == "raw":
    path = Path("inet/routing/extras/olsr/Olrs.cc")
    original = path.read_text()
    before = "const auto &op = msg->peekAtFront<OlsrPkt>();"
    if original.count(before) != 1 or original.count("if (op == nullptr)") != 1:
        raise ValueError("Pinned OLSR ingress check changed")
    path.write_text(
        original.replace(before,
                         "const auto &op = msg->peekAtFront<OlsrPkt>(msg->getDataLength(), Chunk::PF_ALLOW_INCORRECT);")
                .replace("if (op == nullptr)", "if (op == nullptr || !op->isCorrect())")
    )
PY
if [[ "$mode" == raw ]]; then
    cp "$repo/doc/project/evidence/model/acoustic/OlsrIpv4WireProbe.cc" inet/routing/extras/olsr/
fi
cat >inet/routing/extras/package.ned <<'EOF'
package inet.routing.extras;
@namespace(inet::inetmanet);
EOF
opp_makemake -f --deep --make-so -o OlrsProbe -I"$work" -I"$repo/src" -L"$repo/src" -lINET_dbg >configure.log 2>&1
make MODE=debug -j4 >build.log 2>&1

printf 'include %s/showcases/underwaterrouting/aodv.ini\n' "$repo" >olsr.ini
cat >>olsr.ini <<'EOF'
[Config OlsrComparisonRadio]
abstract = true
extends = AodvAcoustic
sim-time-limit = 45s
*.*.wlan[0].radio.sendRawBytes = false
**.udp.checksumMode = "disabled"
*.source.app[0].source.productionInterval = 5s

[Config OlsrAcoustic]
extends = OlsrComparisonRadio
*.source.typename = "StandardHost"
*.relayA.typename = "StandardHost"
*.sink.typename = "StandardHost"
*.relayA.forwarding = true
*.source.numApps = 2
*.relayA.numApps = 1
*.sink.numApps = 2
*.source.app[1].typename = "inet.routing.extras.Olsr"
*.relayA.app[0].typename = "inet.routing.extras.Olsr"
*.sink.app[1].typename = "inet.routing.extras.Olsr"

[Config OlsrVoid]
extends = OlsrAcoustic
*.relayA.mobility.initialX = 1000m

[Config AodvMatched]
extends = OlsrComparisonRadio

[Config AodvMatchedVoid]
extends = AodvMatched
*.relayA.mobility.initialX = 1000m

[Config OlsrLoss]
extends = OlsrAcoustic
*.relayA.mobility.typename = "BonnMotionMobility"
*.relayA.mobility.traceFile = "relay-loss.trace"
*.relayA.mobility.is3D = true
*.relayA.mobility.nodeId = 0
*.relayA.mobility.updateInterval = 100ms
EOF
if [[ "$mode" == raw ]]; then
    sed -i -e 's/radio.sendRawBytes = false/radio.sendRawBytes = true/' -e 's/udp.checksumMode = "disabled"/udp.checksumMode = "computed"/' olsr.ini
fi
printf '%s\n' '0 -20 0 -100 24 -20 0 -100 24.1 1000 0 -100 45 1000 0 -100' >relay-loss.trace
for config in OlsrAcoustic OlsrVoid AodvMatched AodvMatchedVoid OlsrLoss; do
    opp_run_dbg -u Cmdenv -l "$repo/src/INET" -l "$work/OlrsProbe" \
        -n "$repo/src:$repo/showcases/underwaterrouting:$work/inet/routing/extras" \
        -f olsr.ini -c "$config" -r 0 >"$config.log" 2>&1
done

python3 - <<'PY'
from decimal import Decimal
from pathlib import Path
import shlex

source = "UnderwaterRoutingComparison.source"
sink = "UnderwaterRoutingComparison.sink"
for config, expected in {
    "OlsrAcoustic": 6, "OlsrVoid": 0, "AodvMatched": 9, "AodvMatchedVoid": 0, "OlsrLoss": 3,
}.items():
    scalars = {}
    for line in Path(f"results/{config}-#0.sca").read_text().splitlines():
        if line.startswith("scalar "):
            _, module, statistic, value = shlex.split(line)
            scalars[module, statistic] = value
    offered = int(scalars[source + ".app[0].io", "packetSent:count"])
    delivered = int(scalars[sink + ".app[0]", "packetReceived:count"])
    if (offered, delivered) != (9, expected):
        raise AssertionError((config, offered, delivered))
    print(f"{config}: offered={offered}, delivered={delivered}")

records = [line.split() for line in Path("results/OlsrLoss-#0.rt").read_text().splitlines()]
route = [row for row in records if len(row) >= 8 and row[3] == source and row[5:7] == ["10.1.0.3/32", "10.1.0.2"]]
if not route or route[0][0] != "+R" or Decimal(route[0][2].removesuffix("s")) >= 24:
    raise AssertionError("OLSR failed to install a two-hop route before the loss")
if route[-1][0] != "-R" or Decimal(route[-1][2].removesuffix("s")) <= Decimal("24.1"):
    raise AssertionError("OLSR failed to withdraw the route after the relay moved away")
print("OLSR loss: first route", route[0][2], "final withdrawal", route[-1][2])
PY
