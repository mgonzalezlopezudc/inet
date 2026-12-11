# SPDX-License-Identifier: LGPL-3.0-or-later

"""Generate a small analytical version-2 replay dataset for offline checks."""

import argparse
import hashlib
import json
from pathlib import Path
import tempfile

from validate_channel_dataset import CSV_HEADER
from validate_mobile_channel_dataset import MobileChannelDataset


def generate(output):
    output = Path(output)
    if output.exists() or output.is_symlink():
        raise ValueError(f"output already exists: {output}")
    with tempfile.TemporaryDirectory(dir=output.parent) as temporary:
        dataset = Path(temporary) / "dataset"
        dataset.mkdir()

        def write(name, contents):
            raw = contents.encode("ascii")
            (dataset / name).write_bytes(raw)
            return hashlib.sha256(raw).hexdigest()

        endpoints = []
        for endpoint, start in [("a", 0), ("b", 150)]:
            track = f"{endpoint}.trace"
            digest = write(track, f"0 {start} 0 -10 12 {start + 12} 0 -10\n")
            endpoints.append(dict(id=endpoint, relativeTrackPath=track, sha256=digest))
        source_hash = write("source.txt", "Synthetic parallel tracks, 150 m apart. Sound speed 1500 m/s.\n"
                            "Gain 0.00004 is a synthetic fixture parameter. Frame z equals negative depth.\n")
        rows = [",".join(CSV_HEADER)]
        for tx, rx in [("a", "b"), ("b", "a")]:
            for time in (0, 5, 10):
                for frequency in (9440, 13600):
                    rows.append(f"{tx},{rx},{time},{frequency},0.00004,0.1,0")
        links_hash = write("links.csv", "\n".join(rows) + "\n")
        template = Path(__file__).resolve().parents[1] / "data/synthetic-direct-path/manifest.json"
        manifest = json.loads(template.read_text(encoding="ascii"))
        manifest["coordinateFrame"]["frameId"] = "synthetic-tank"
        manifest.update(schemaVersion=2, datasetId="synthetic-parallel-tracks",
                         sources=[dict(name="source.txt", sha256=source_hash, license="LGPL-3.0-or-later")],
                         validTimeS=["0", "12"], endpoints=endpoints, linksSha256=links_hash,
                         maxDelayS="0.12", maxPacketDurationSeconds="0.02", maxSnapshotAgeSeconds="5")
        write("manifest.json", json.dumps(manifest, indent=2) + "\n")
        MobileChannelDataset(dataset)
        dataset.rename(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        generate(args.output)
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
