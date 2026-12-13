# SPDX-License-Identifier: LGPL-3.0-or-later

"""Replay a synthetic tank across 32 seeds and plot the estimate distributions."""

import argparse
import math
import statistics
import tempfile
from pathlib import Path

from estimate_static_position import Status, replay_estimates
from generate_range_fixture import generate
from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import load_trace


SEEDS = range(32)
REPLAY_TICKS = (0, 5)


def evaluate(path, seed):
    generate(path, seed)
    references = tuple(reference for reference, _ in FIXTURE_GEOMETRY)
    observations = load_trace(path, FIXTURE_FRAME, references)
    estimates = dict(replay_estimates(observations, end_ns=16, max_age_ns=10))
    expected_status = {0: Status.VALID, 5: Status.VALID, 16: Status.INSUFFICIENT}
    if {tick: estimate.status for tick, estimate in estimates.items()} != expected_status:
        raise ValueError(f"{path.name}: unexpected replay status or evaluation tick")
    expired = estimates[16]
    if any(value is not None for value in (expired.observation_time_ns, expired.position_m, expired.residual_m)):
        raise ValueError(f"{path.name}: expired estimate retained a value")

    # Evaluate against fixture truth after replay; the estimator only saw the observations.
    truth = (1, 1, 1)
    return {
        tick: (1000 * math.dist(estimates[tick].position_m, truth), 1000 * estimates[tick].residual_m)
        for tick in REPLAY_TICKS
    }


def plot(distributions, output):
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import PercentFormatter

    figure, axes = plt.subplots(1, 2, figsize=(9.2, 4.1), sharey=True, layout="constrained")
    figure.suptitle("Position estimates in a synthetic tank", fontsize=17, weight="bold")
    for metric, (axis, caption) in enumerate(zip(axes, ("Position error (mm)", "RMS fit residual (mm)"))):
        samples = {tick: sorted(values[metric] for values in distributions[tick]) for tick in REPLAY_TICKS}
        right_edge = 1.08 * max(max(values) for values in samples.values())
        axis.axvline(0, color="#4b5563", linewidth=1.5, linestyle=":", label="Exact control")
        for (tick, values), color, line_style in zip(samples.items(), ("#185a91", "#a04b14"), ("-", "--")):
            fraction = [index / len(values) for index in range(len(values) + 1)]
            axis.step(
                [0, *values, right_edge],
                [*fraction, 1],
                where="post",
                color=color,
                linestyle=line_style,
                linewidth=2.2,
                label=f"{tick} ns",
            )
        axis.set(xlabel=caption, xlim=(-0.025 * right_edge, right_edge), ylim=(-0.025, 1.025))
        axis.yaxis.set_major_formatter(PercentFormatter(1))
        axis.grid(axis="both", alpha=0.2)
        axis.set_axisbelow(True)
        axis.spines[["top", "right"]].set_visible(False)
    axes[0].set_ylabel("Share of seeds at or below")
    axes[1].legend(loc="lower right", frameon=False)
    figure.savefig(output, dpi=180)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="PNG path for the distribution figure")
    args = parser.parse_args()

    distributions = {tick: [] for tick in REPLAY_TICKS}
    with tempfile.TemporaryDirectory() as working_dir:
        directory = Path(working_dir)
        exact = evaluate(directory / "exact.csv", None)
        if any(result != (0, 0) for result in exact.values()):
            raise ValueError("the exact control must have zero error and zero residual at both ticks")
        for seed in SEEDS:
            run = evaluate(directory / f"biased-{seed}.csv", seed)
            for tick, values in run.items():
                distributions[tick].append(values)

    plot(distributions, args.output)
    for tick in REPLAY_TICKS:
        errors, residuals = zip(*distributions[tick])
        print(
            f"{tick} ns: {len(errors)} valid seeded estimates; "
            f"median error {statistics.median(errors):.3f} mm, "
            f"median residual {statistics.median(residuals):.3f} mm"
        )
    print(f"16 ns: all {len(SEEDS)} seeded traces and the exact control expired")


if __name__ == "__main__":
    main()
