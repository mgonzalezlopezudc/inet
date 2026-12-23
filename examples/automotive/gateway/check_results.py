#!/usr/bin/env python3
"""Check the default example's recorded admission, reception and timing."""

import shlex
import sys
from pathlib import Path

config = sys.argv[1] if len(sys.argv) > 1 else "General"
if config not in ("General", "Outage", "TimeAware"):
    raise SystemExit("Usage: python3 check_results.py [General|Outage|TimeAware]")
forwarded, outage = (7, 3) if config == "Outage" else (10, 0)
results = Path("results")
scalars = {}
for line in (results / f"{config}-#0.sca").read_text().splitlines():
    fields = shlex.split(line)
    if len(fields) == 4 and fields[0] == "scalar":
        scalars[fields[1], fields[2]] = float(fields[3])

expected = {
    ("AutomotiveGateway.source.app[0]", "packetSent:count"): 10,
    ("AutomotiveGateway.gateway.host", "gatewayForwarded:count"): forwarded,
    ("AutomotiveGateway.gateway.host", "gatewayRejected:count"): 0,
    ("AutomotiveGateway.gateway.host", "gatewayOutageDropped:count"): outage,
    ("AutomotiveGateway.receiver.socket", "packetReceived:count"): forwarded,
    ("AutomotiveGateway.receiver.sink", "payloadVerified:count"): forwarded,
}
for key, value in expected.items():
    assert scalars.get(key) == value, (key, scalars.get(key), value)

vectors = {}
samples = {}
sample_times = {}
for line in (results / f"{config}-#0.vec").read_text().splitlines():
    fields = shlex.split(line)
    if len(fields) >= 5 and fields[0] == "vector":
        vectors[fields[1]] = (fields[2], fields[3])
    elif len(fields) == 4 and fields[0] in vectors:
        samples.setdefault(vectors[fields[0]], []).append(float(fields[3]))
        sample_times.setdefault(vectors[fields[0]], []).append(float(fields[2]))

delay = samples[("AutomotiveGateway.gateway.host", "gatewayIngressDelay:vector")]
assert len(delay) == forwarded and all(abs(value - 218e-6) < 1e-12 for value in delay), delay
admitted_at = sample_times[("AutomotiveGateway.gateway.host", "gatewayIngressDelay:vector")]
received_at = sample_times[("AutomotiveGateway.receiver.socket", "packetReceived:vector(packetBytes)")]
# A minimum frame plus preamble takes 5.76 us at 100 Mbit/s, then 1 us propagation.
assert len(received_at) == forwarded, received_at
for admission, reception in zip(admitted_at, received_at):
    gate_wait = 282e-6 if config == "TimeAware" else 0
    assert abs(reception - admission - gate_wait - 6.76e-6) < 1e-12, (admission, reception)
if config == "TimeAware":
    waits = samples[("AutomotiveGateway.gateway.eth.queue.queue[0]", "queueingTime:vector")]
    assert len(waits) == forwarded and all(abs(value - 282e-6) < 1e-12 for value in waits), waits
if config == "Outage":
    dropped_at = sample_times[("AutomotiveGateway.gateway.host", "gatewayOutageDropped:vector")]
    assert all(abs(a - b) < 1e-12 for a, b in zip(dropped_at, (0.075, 0.085, 0.095), strict=True)), dropped_at
    assert abs(admitted_at[0] - 0.105) < 1e-12, admitted_at
for peer in (0, 1):
    received = samples[(f"AutomotiveGateway.peer[{peer}].host", "receivedOnA:vector")]
    assert 3 in received, (peer, received)
print("Gateway admission, Ethernet reception, FlexRay slot and ingress timing checks passed")
