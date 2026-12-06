# SPDX-License-Identifier: LGPL-3.0-or-later

"""Run the pinned Vanetza peer and the INET serialized boundary fixture."""

import argparse
import os
import subprocess
import sys
from pathlib import Path


REVISION = "12eb84d6fac022d1b5d942bad08707a0c9a1291a"
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
PEER_FIXTURES = ("peer-btp-a.bin", "peer-cam.bin", "peer-denm.bin", "peer-cam-vlf.uper")


def run(command, **kwargs):
    subprocess.run([str(arg) for arg in command], check=True, **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--peer", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--standards", required=True, type=Path)
    parser.add_argument("--exchange", required=True, type=Path)
    parser.add_argument("--jobs", default=4, type=int)
    parser.add_argument("--boost-include", type=Path)
    parser.add_argument("--prepare-only", action="store_true")
    parser.add_argument("--write-fixtures", action="store_true")
    args = parser.parse_args()
    peer, build, exchange = (p.resolve() for p in (args.peer, args.build, args.exchange))
    if build.is_relative_to(ROOT) or exchange.is_relative_to(ROOT):
        parser.error("Use external directories for the Vanetza build and exchange")
    revision = subprocess.check_output(["git", "-C", peer, "rev-parse", "HEAD"], text=True).strip()
    if revision != REVISION:
        parser.error(f"Vanetza must be at {REVISION}, found {revision}")

    exchange.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, MAKEFLAGS=f"-j{args.jobs}", PYTHON_CPU_COUNT=str(args.jobs))
    run(["cmake", "-S", peer, "-B", build, "-DCMAKE_BUILD_TYPE=Release"], env=env)
    run(["cmake", "--build", build, "--target", "facilities", "geonet", "btp", "asn1_its_r2", f"-j{args.jobs}"], env=env)
    executable = build / "inet_interop_peer"
    libraries = sorted((build / "lib/static").glob("libvanetza_*.a"))
    boost = ["-isystem", args.boost_include.resolve()] if args.boost_include else []
    run(["c++", "-std=c++17", f"-I{peer}", f"-I{peer / 'vanetza/asn1/support'}", *boost, HERE / "interop_peer.cpp",
         "-Wl,--start-group", *libraries, "-Wl,--end-group", "-lcrypto", "-pthread", "-o", executable], env=env)
    with (exchange / "reference.json").open("w") as log:
        run([sys.executable, HERE / "reference_vectors.py", args.standards.resolve(), exchange], stdout=log)
    run([executable, "emit", exchange])
    for name in PEER_FIXTURES:
        data = (exchange / name).read_bytes()
        fixture = HERE / "fixtures" / name
        if args.write_fixtures:
            fixture.parent.mkdir(exist_ok=True)
            fixture.write_bytes(data)
        elif fixture.read_bytes() != data:
            raise RuntimeError(f"Peer fixture differs: {name}")
    if not args.prepare_only:
        for name in ("inet-btp-a.bin", "inet-cam.bin", "inet-denm.bin"):
            (exchange / name).unlink(missing_ok=True)
        env["INET_VANETZA_EXCHANGE_DIR"] = str(exchange)
        run(["opp_run_protocol_tests", "--load", ".", "-p", "inet", "--no-build", "-m", "debug",
             "-w", "^tests/protocol/itsg5$", "-f", r"/VanetzaInteroperability\.test$", "--no-concurrent"], cwd=ROOT, env=env)
        run([executable, "receive", exchange])


if __name__ == "__main__":
    main()
