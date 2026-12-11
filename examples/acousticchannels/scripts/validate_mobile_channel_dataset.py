#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Validate a trajectory-associated version-2 acoustic replay dataset."""

import argparse
import hashlib
import math
import re
from pathlib import Path, PurePosixPath

from validate_channel_dataset import (
    ChannelDataset, DatasetError, MANIFEST_KEYS, MAX_TICKS,
    _decimal, _hash, _identifier, _keys, _read_json, _ticks,
)


class MobileChannelDataset(ChannelDataset):
    def __init__(self, directory, byte_limit=64 * 1024**2, row_limit=1_000_000,
                 endpoint_limit=128, link_limit=16_384):
        if any(type(n) is not int or n <= 0 for n in (byte_limit, row_limit, endpoint_limit, link_limit)):
            raise DatasetError("dataset limits must be positive integers")
        self.byte_limit = byte_limit
        self.row_limit = row_limit
        self.endpoint_limit = endpoint_limit
        self.link_limit = link_limit
        self.input_bytes = 0
        self.tracks = {}
        self.track_paths = set()
        super().__init__(directory, runtime_exponent=-9)
        for endpoint, track in self.tracks.items():
            if track[-1][0] < self.end:
                raise DatasetError(f"track ends before the departure interval: {endpoint}")
        if self.end - 1 + self.max_packet_duration + self.max_delay > MAX_TICKS:
            raise DatasetError("latest arrival exceeds the simulation tick range")
        for endpoints, snapshots in self.links.items():
            times = [entry[0] for entry in snapshots] + [self.end]
            if any(right - 1 - left > self.max_snapshot_age for left, right in zip(times, times[1:])):
                raise DatasetError(f"snapshot age leaves an uncovered departure: {endpoints}")

    def _count_file(self, path):
        if not path.resolve().is_relative_to(self.directory.resolve()) or not path.is_file():
            raise DatasetError(f"expected a regular file inside the dataset directory: {path}")
        self.input_bytes += path.stat().st_size
        if self.input_bytes > self.byte_limit:
            raise DatasetError("dataset exceeds the input byte limit")

    def _manifest(self):
        path = self.directory / "manifest.json"
        self._count_file(path)
        manifest = _read_json(path)
        _keys(manifest, MANIFEST_KEYS | {"maxPacketDurationSeconds", "maxSnapshotAgeSeconds"},
              "mobile manifest", {"description"})
        if type(manifest["schemaVersion"]) is not int or manifest["schemaVersion"] != 2:
            raise DatasetError("expected schema version 2")
        if type(manifest["simulationTimeScaleExponent"]) is not int or manifest["simulationTimeScaleExponent"] != -9:
            raise DatasetError("mobile replay requires a 1 ns time scale")
        self.max_packet_duration = _ticks(manifest["maxPacketDurationSeconds"], -9, "maximum packet duration")
        self.max_snapshot_age = _ticks(manifest["maxSnapshotAgeSeconds"], -9, "maximum snapshot age")
        if min(self.max_packet_duration, self.max_snapshot_age) <= 0:
            raise DatasetError("duration and snapshot age must be positive")
        endpoints = manifest["endpoints"]
        if not isinstance(endpoints, list) or not 2 <= len(endpoints) <= self.endpoint_limit:
            raise DatasetError("endpoint count outside the supported range")
        if len(endpoints) * (len(endpoints) - 1) > self.link_limit:
            raise DatasetError("directed link count exceeds the limit")
        self._count_file(self.directory / "links.csv")
        sources = manifest["sources"]
        if not isinstance(sources, list):
            raise DatasetError("sources must be an array")
        for source in sources:
            _keys(source, {"name", "sha256", "license"}, "source")
            name = source["name"]
            if not isinstance(name, str) or name in ("", ".", "..") or Path(name).name != name:
                raise DatasetError("source name must be a local filename")
            self._count_file(self.directory / name)
        return manifest

    def _endpoint(self, endpoint):
        _keys(endpoint, {"id", "relativeTrackPath", "sha256"}, "mobile endpoint")
        endpoint_id = _identifier(endpoint["id"], "endpoint id")
        name = endpoint["relativeTrackPath"]
        if not isinstance(name, str) or not name or "\\" in name:
            raise DatasetError("invalid track path")
        relative = PurePosixPath(name)
        if relative.is_absolute() or ".." in relative.parts or relative.as_posix() != name or relative.suffix != ".trace":
            raise DatasetError("expected a normalized relative .trace path")
        path = self.directory / name
        if endpoint_id in self.tracks or path.resolve() in self.track_paths:
            raise DatasetError("duplicate endpoint or trace binding")
        self._count_file(path)
        _hash(endpoint["sha256"], "track hash")
        raw = path.read_bytes()
        if hashlib.sha256(raw).hexdigest() != endpoint["sha256"]:
            raise DatasetError(f"track hash mismatch: {name}")
        try:
            contents = raw.decode("ascii")
        except UnicodeError as error:
            raise DatasetError("track must contain ASCII text") from error
        if not re.fullmatch(r"[\x20-\x7e\t]+\n?", contents, re.ASCII):
            raise DatasetError("track must be one line with ordinary ASCII separators")
        fields = contents.split()
        if not fields or len(fields) % 4:
            raise DatasetError("expected one complete line of time/x/y/z quadruples")

        track = []
        runtime_max_speed = loaded_max_speed = 0
        previous_double = 0
        for index in range(0, len(fields), 4):
            time = _ticks(fields[index], -9, "track time")
            seconds = float(fields[index])
            scaled = seconds * 1e9
            if scaled > 9.22337203685e18 or math.floor(scaled + 0.5) != time:
                raise DatasetError("BonnMotion changes or collapses a timestamp")
            position = tuple(_decimal(value, "coordinate") for value in fields[index+1:index+4])
            if track:
                previous_time, previous_position = track[-1]
                if time <= previous_time or seconds <= previous_double:
                    raise DatasetError("BonnMotion timestamps must increase strictly")
                differences = (float(a) - float(b) for a, b in zip(position, previous_position))
                squared_distance = sum(value * value for value in differences)
                distance = math.sqrt(squared_distance)
                loaded_max_speed = max(loaded_max_speed, distance / (seconds - previous_double))
                runtime_max_speed = max(runtime_max_speed, distance / ((time - previous_time) * 1e-9))
            elif time != 0:
                raise DatasetError("BonnMotion track must start at tick zero")
            track.append((time, position))
            previous_double = seconds
        if not math.isfinite(loaded_max_speed) or loaded_max_speed < runtime_max_speed:
            raise DatasetError("BonnMotion maximum speed does not bound playback")
        self.tracks[endpoint_id] = tuple(track)
        self.track_paths.add(path.resolve())
        return endpoint_id, list(track[0][1])

    def _check_row_count(self, count):
        if count > self.row_limit:
            raise DatasetError("links.csv exceeds the row limit")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    try:
        dataset = MobileChannelDataset(args.directory)
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")
    print(f"{dataset.dataset_id}: validated {len(dataset.links)} directed links")


if __name__ == "__main__":
    main()
