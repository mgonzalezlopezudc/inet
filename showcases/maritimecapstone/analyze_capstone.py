#!/usr/bin/env python3
"""Compare HybridDtnPass vs AcousticOnlyDtnPass scalars for the Maritime Capstone showcase."""

from pathlib import Path
import sys


def parse_scalars(sca_path: Path) -> dict[tuple[str, str], float]:
    values: dict[tuple[str, str], float] = {}
    for line in sca_path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("scalar "):
            continue
        parts = line.split(None, 3)
        if len(parts) == 4:
            _, module, name, raw = parts
            try:
                values[(module, name)] = float(raw)
            except ValueError:
                pass
    return values


def main() -> int:
    results_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("results")
    configs = ["HybridDtnPass", "AcousticOnlyDtnPass", "Capstone3d"]
    print("| Configuration | DTN Admitted | Shore Unique | Sensor Energy Used (J) | AUV Energy Used (J) | Buoy Energy Used (J) |")
    print("|---|---:|---:|---:|---:|---:|")
    found = 0
    for cfg in configs:
        sca = results_dir / f"{cfg}-#0.sca"
        if not sca.exists():
            continue
        found += 1
        s = parse_scalars(sca)
        admitted = int(s.get(("MaritimeCapstoneNetwork.buoy.app[0]", "dtnAdmitted"), 0))
        unique = int(s.get(("MaritimeCapstoneNetwork.shore.app[1]", "unique"), 0))
        sensor_used = 1000.0 - s.get(("MaritimeCapstoneNetwork.sensor.energyStorage", "residualEnergyCapacity:last"), 1000.0)
        auv_used = 1000.0 - s.get(("MaritimeCapstoneNetwork.auv.energyStorage", "residualEnergyCapacity:last"), 1000.0)
        buoy_used = 2000.0 - s.get(("MaritimeCapstoneNetwork.buoy.energyStorage", "residualEnergyCapacity:last"), 2000.0)
        print(f"| `{cfg}` | {admitted} | {unique} | {sensor_used:.2f} | {auv_used:.2f} | {buoy_used:.2f} |")

    mh_configs = [
        ("MultiHopFama", "MaritimeCapstoneMultiHop"),
        ("MultiHopTLohi", "MaritimeCapstoneMultiHop"),
        ("MultiHopVbfLocalized", "MaritimeCapstoneLocalizedVbf"),
    ]
    mh_rows = []
    for cfg, net in mh_configs:
        sca = results_dir / f"{cfg}-#0.sca"
        if not sca.exists():
            continue
        found += 1
        s = parse_scalars(sca)
        sent = int(s.get((f"{net}.deepAuv.app[0]", "sourceSubmitted"), 0))
        relayed = int(s.get((f"{net}.relay.app[0]", "relaySubmitted"), 0))
        sink = int(s.get((f"{net}.buoy.app[0]", "sinkUnique"), 0))
        mh_rows.append(f"| `{cfg}` | {sent} | {relayed} | {sink} |")
    if mh_rows:
        print("\n| Multi-Hop Config | Deep AUV Sent | Relay Forwarded | Buoy Sink Unique |")
        print("|---|---:|---:|---:|")
        for row in mh_rows:
            print(row)

    if found == 0:
        print("No capstone .sca files found. Run HybridDtnPass and AcousticOnlyDtnPass first.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
