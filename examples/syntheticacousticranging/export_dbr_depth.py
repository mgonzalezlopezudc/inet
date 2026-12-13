# SPDX-License-Identifier: LGPL-3.0-or-later

"""Export static laboratory range estimates as a DBR depth trace."""

import argparse
from decimal import Decimal, InvalidOperation, ROUND_HALF_UP, localcontext
from pathlib import Path
from xml.etree import ElementTree

from estimate_static_position import Status, replay_estimates
from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import MAX_TIME_NS, MAX_TRACE_ROWS, load_trace


MAX_DEPTH_MM = (1 << 32) - 1


def export(source: Path, destination: Path, frame: str, surface_z_m: str, max_age_ns: int, end_ns: int):
    """Validate the complete trace and create an exclusive-validity DBR replay."""
    if frame != FIXTURE_FRAME:
        raise ValueError("the estimator and relay frames must match")
    try:
        surface = Decimal(surface_z_m)
    except InvalidOperation as error:
        raise ValueError("surface height must be finite") from error
    if not surface.is_finite():
        raise ValueError("surface height must be finite")
    observations = load_trace(source, frame, (name for name, _ in FIXTURE_GEOMETRY))
    root = ElementTree.Element("depthTrace", frameId=frame)
    for now_ns, estimate in replay_estimates(observations, end_ns, max_age_ns):
        if len(root) == MAX_TRACE_ROWS:
            raise ValueError("depth trace exceeds row limit")
        if estimate.status is not Status.VALID:
            ElementTree.SubElement(root, "withdraw", timeNs=str(now_ns))
            continue
        expiry = estimate.oldest_observation_time_ns + max_age_ns + 1
        if not now_ns < expiry <= MAX_TIME_NS:
            raise ValueError("estimate has no representable future validity tick")
        height = Decimal(str(estimate.position_m[2]))
        # Preserve the input's precision at the upper and half-millimetre
        # boundaries, including digits beyond the default Decimal context.
        with localcontext() as context:
            context.prec = max(400, len(surface.as_tuple().digits) + 400)
            if surface < height or surface > height + Decimal(MAX_DEPTH_MM) / 1000:
                raise ValueError("depth is outside the unsigned 32-bit positive-down domain")
            depth_mm = (surface - height) * 1000
            rounded = int(depth_mm.to_integral_value(rounding=ROUND_HALF_UP))
            # Compare the original input to the exact rounding thresholds.
            # A tiny input exponent may otherwise disappear in subtraction.
            if rounded and surface < height + (Decimal(rounded) - Decimal("0.5")) / 1000:
                rounded -= 1
            elif rounded < MAX_DEPTH_MM and surface >= height + (Decimal(rounded) + Decimal("0.5")) / 1000:
                rounded += 1
        ElementTree.SubElement(root, "estimate", timeNs=str(now_ns), depthMm=str(rounded),
                               validUntilNs=str(expiry))
    ElementTree.indent(root)
    content = ElementTree.tostring(root, encoding="utf-8", xml_declaration=True) + b"\n"
    with destination.open("xb") as stream:
        stream.write(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path, help="path for the new depth XML")
    parser.add_argument("--frame", required=True, help="shared estimator and DBR frame ID")
    parser.add_argument("--surface-z-m", required=True, help="surface height in the shared frame, in metres")
    parser.add_argument("--max-age-ns", required=True, type=int, help="inclusive observation age bound in nanoseconds")
    parser.add_argument("--end-ns", required=True, type=int, help="inclusive evaluation horizon in nanoseconds")
    args = parser.parse_args()
    try:
        export(args.source, args.destination, args.frame, args.surface_z_m, args.max_age_ns, args.end_ns)
    except (OSError, ValueError, ArithmeticError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
