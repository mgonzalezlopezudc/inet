#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Draw the implementation summary's matched-seed CAM feedback comparison."""

import argparse
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib.ticker import MultipleLocator
from omnetpp.scave import results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result_directory", type=Path)
    parser.add_argument("output", type=Path)
    arguments = parser.parse_args()

    configurations = [(profile, feedback) for profile in ("1", "2") for feedback in ("false", "true")]
    paths = [
        arguments.result_directory / f"CamCongestionFeedback-feedback={feedback},profile={profile}-#{seed}.sca"
        for profile, feedback in configurations
        for seed in range(5)
    ]
    results.set_inputs([str(path) for path in paths])
    counts = results.get_scalars(
        'runattr:configname =~ "CamCongestionFeedback" AND '
        '((module =~ "ItsG5CamLoad.vehicle.cam" AND name =~ "camTransmitted:count") OR '
        '(module =~ "ItsG5CamLoad.receiver.cam" AND name =~ "camReceived:count"))',
        include_runattrs=True,
        include_itervars=True,
    )
    counts = counts.pivot(index=["profile", "feedback", "seedset"], columns="name", values="value")
    expected = {(profile, feedback, str(seed)) for profile, feedback in configurations for seed in range(5)}
    if set(counts.index) != expected or counts.isna().any().any():
        raise ValueError("Expected both CAM counts for seed sets 0–4 in each profile and feedback combination")

    figure, axes = plt.subplots(1, 2, figsize=(9.2, 4), sharey=True, layout="constrained")
    for axis, statistic, title in zip(
        axes, ("camTransmitted:count", "camReceived:count"), ("Moving car transmissions", "Final receiver decodes")
    ):
        for profile_number, profile in enumerate(("1", "2")):
            for feedback, offset, color in (("false", -0.17, "#375C9D"), ("true", 0.17, "#A64518")):
                values = counts.loc[(profile, feedback), statistic].sort_index().to_numpy()
                position = profile_number + offset
                dot_positions = [position + (seed - 2) * 0.035 for seed in range(5)]
                label = f"Feedback {'on' if feedback == 'true' else 'off'}" if profile == "1" else None
                axis.scatter(dot_positions, values, color=color, s=24, zorder=3, label=label)
                axis.hlines(values.mean(), position - 0.11, position + 0.11, color=color, linewidth=1.5)
        axis.set(title=title, xticks=[0, 1], xticklabels=["Profile 1", "Profile 2"], xlim=(-0.5, 1.5))
        axis.grid(axis="y", alpha=0.25)
        axis.yaxis.set_major_locator(MultipleLocator(50))
    axes[0].set_ylabel("CAMs over 25 s")
    axes[0].set_ylim(0, counts.to_numpy().max() * 1.10)
    axes[1].legend(loc="lower center", ncols=2, frameon=False)
    figure.suptitle("CAM generation feedback under background traffic", fontweight="bold")
    arguments.output.parent.mkdir(parents=True, exist_ok=True)
    figure.savefig(arguments.output, dpi=180)
    plt.close(figure)
    print(counts.groupby(level=["profile", "feedback"]).agg(["min", "mean", "max"]).to_string())


if __name__ == "__main__":
    main()
