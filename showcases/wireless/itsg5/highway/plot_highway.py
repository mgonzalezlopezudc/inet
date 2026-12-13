#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Generate publication-grade figures for the ITS-G5 3D OSG SUMO Highway showcase."""

import argparse
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.patches as patches
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.lines import Line2D
from matplotlib.ticker import MaxNLocator
from omnetpp.scave import results

NAVY = "#1D3557"
TEAL = "#007780"
ORANGE = "#C85200"
CRIMSON = "#A4243B"
SLATE = "#5C6B73"
GOLD = "#D99B26"
FOREST = "#2D6A4F"


def apply_style():
    plt.rcParams.update({
        "font.family": "sans-serif",
        "font.size": 9.5,
        "axes.titlesize": 11,
        "axes.titleweight": "bold",
        "axes.labelsize": 9.5,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.facecolor": "white",
        "figure.facecolor": "white",
        "grid.alpha": 0.25,
        "grid.linestyle": "--",
    })


def plot_topology_map(output_dir: Path):
    fig, ax = plt.subplots(figsize=(10.8, 4.1), layout="constrained")
    ax.set_facecolor("#F1F5F0")

    # Motorway carriageways
    ax.add_patch(patches.Rectangle((0, 2.25), 700, 10.5, facecolor="#595D62", edgecolor="none", zorder=1))
    ax.add_patch(patches.Rectangle((0, -12.75), 700, 10.5, facecolor="#595D62", edgecolor="none", zorder=1))
    # Median barrier
    ax.add_patch(patches.Rectangle((0, -2.25), 700, 4.5, facecolor="#D6D3C9", edgecolor="#8F8D84", linewidth=0.6, zorder=2))
    ax.plot([0, 700], [0, 0], color="#6E6D66", linewidth=1.6, zorder=3)
    for y in (5.75, 9.25, -5.75, -9.25):
        ax.plot([0, 700], [y, y], color="#F2F0E6", linestyle=(0, (6, 6)), linewidth=0.9, zorder=2)

    # Metered on-ramp
    ramp_x = np.array([30, 80, 130, 168, 194, 210])
    ramp_y = np.array([-48, -37, -26, -17.5, -12, -11])
    ax.plot(ramp_x, ramp_y, color="#595D62", linewidth=10, solid_capstyle="round", zorder=1)
    ax.plot(ramp_x, ramp_y, color="#F2F0E6", linewidth=0.8, linestyle=(0, (4, 4)), zorder=2)

    # Acoustic noise barriers
    for x0, x1 in ((165, 315), (372, 496)):
        ax.plot([x0, x1], [15.8, 15.8], color="#3A7CA5", linewidth=3.2, zorder=4)
    for x0, x1 in ((228, 315), (372, 486)):
        ax.plot([x0, x1], [-15.8, -15.8], color="#3A7CA5", linewidth=3.2, zorder=4)
    ax.text(240, 17.5, "Acoustic glass/concrete barriers", fontsize=7.8, ha="center", color="#2B6285")

    # Concrete overpass at x = 340
    ax.add_patch(patches.Rectangle((334, -30), 12, 60, facecolor="#C7C1B5", edgecolor="#5E5A52", linewidth=1.1, alpha=0.92, zorder=6))
    ax.annotate("Concrete Overpass\n(x = 340 m)", xy=(346, 26), xytext=(378, 29),
                ha="left", va="center", fontsize=8.3, fontweight="bold", color="#3A3832",
                arrowprops=dict(arrowstyle="->", color="#5E5A52", lw=0.9), zorder=7)

    # Rectangular GeoBroadcast target zone
    ax.add_patch(patches.Rectangle((140, -18), 220, 30, facecolor=ORANGE, alpha=0.14, edgecolor=ORANGE, linewidth=1.8, linestyle="--", zorder=5))
    ax.text(225, 25, "DENM Rectangular GeoBroadcast Zone\n220 m × 30 m (azimuth 90°)", ha="center", va="bottom",
            fontsize=8.3, fontweight="bold", color=ORANGE, zorder=7)

    # Emergency work-zone bay & control hut
    ax.add_patch(patches.Rectangle((520, -15.6), 45, 3.2, facecolor="#E07A2E", alpha=0.85, edgecolor="#9C4200", linewidth=0.8, zorder=4))
    ax.text(543, -24, "Breakdown Bay &\nControl Hut", ha="center", va="top", fontsize=8, color="#7A3600")

    # RSUs & ramp meter
    ax.scatter([134], [-30], s=110, marker="^", color=TEAL, edgecolor="white", linewidth=1.0, zorder=8)
    ax.annotate("rampRsu (ID 101)\nMAPEM + SPATEM", (134, -30), xytext=(158, -44),
                fontsize=8.3, fontweight="bold", color=TEAL,
                arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.0))

    ax.scatter([130], [-26], s=70, marker="s", color=CRIMSON, edgecolor="white", linewidth=0.8, zorder=9)
    ax.annotate("TLS Meter", (130, -26), xytext=(80, -20),
                ha="center", va="bottom", fontsize=8.0, fontweight="bold", color=CRIMSON,
                arrowprops=dict(arrowstyle="->", color=CRIMSON, lw=0.9))

    ax.scatter([505], [-7.5], s=120, marker="^", color=CRIMSON, edgecolor="white", linewidth=1.0, zorder=8)
    ax.annotate("hazardRsu (ID 102)\nVMS Gantry + DENM", (505, -7.5), xytext=(525, 24),
                fontsize=8.3, fontweight="bold", color=CRIMSON,
                arrowprops=dict(arrowstyle="->", color=CRIMSON, lw=1.0))

    # Multi-hop relay illustration (t = 4.25 s)
    pts = [(505, -7.5), (429, 7.5), (352, 4.0), (304, -4.0), (273, -7.5)]
    for i in range(len(pts) - 1):
        ax.annotate("", xy=pts[i + 1], xytext=pts[i],
                    arrowprops=dict(arrowstyle="-|>", color=GOLD, lw=2.1, shrinkA=4, shrinkB=4), zorder=9)
    for px, py in pts[1:]:
        ax.scatter([px], [py], s=48, color=GOLD, edgecolor=NAVY, linewidth=0.9, zorder=10)
    ax.text(429, 19.0, "wb_sedan0 (hop 1)", fontsize=7.6, ha="center", color=NAVY, fontweight="bold")
    ax.annotate("wb_patrol0\n(hop 2, enters area)", xy=(352, 4.0), xytext=(378, -24.0),
                fontsize=7.6, ha="left", va="top", color=NAVY, fontweight="bold",
                arrowprops=dict(arrowstyle="->", color=NAVY, lw=0.8))

    ax.set(xlim=(-5, 705), ylim=(-54, 42), xlabel="Motorway Easting x (m)", ylabel="Northing y (m)",
           title="Motorway Interchange Geometry, Dielectric Obstacles, and 5-Hop DENM Delivery Path")
    ax.grid(True, alpha=0.2)
    fig.savefig(output_dir / "highway-topology-map.png", dpi=220)
    plt.close(fig)


def plot_denm_closed_loop(result_dir: Path, output_dir: Path):
    results.set_inputs([
        str(result_dir / "HighwayProfile1-#0.vec"),
        str(result_dir / "HighwayNoHazardResponse-#0.vec"),
    ])
    vecs = results.get_vectors('name =~ "vehicleSpeed:vector"', include_runattrs=True)

    fig, (ax_top, ax_bot) = plt.subplots(2, 1, figsize=(9.6, 6.6), height_ratios=[1.0, 1.65], layout="constrained")

    hops = [
        ("hazardRsu (ID 102)", 0.000, "Unicast → wb_sedan0 (RHL 10)", CRIMSON, "o"),
        ("wb_sedan0 (relay)", 0.248, "Unicast → wb_patrol0 (RHL 9)", TEAL, "o"),
        ("wb_patrol0 (in area)", 0.663, "Deliver + Broadcast (RHL 8)", ORANGE, "D"),
        ("eb_platoon0 (fast lane)", 1.105, "Deliver + Broadcast (RHL 7)", ORANGE, "D"),
        ("eb_platoon1 & eb_platoon2", 14.735, "Deliver + Broadcast (RHL 6)", ORANGE, "D"),
        ("eb_platoon3 & eb_tail0", 15.054, "Deliver + Broadcast (RHL 5)", ORANGE, "D"),
    ]
    for row, (station, ms, desc, col, mk) in enumerate(hops):
        ax_top.scatter([ms], [row], color=col, marker=mk, s=60, zorder=4, edgecolor="white", linewidth=0.8)
        ax_top.annotate(desc, (ms, row), xytext=(9, 0), textcoords="offset points", va="center", fontsize=8.6)
    ax_top.plot([h[1] for h in hops], range(len(hops)), color=SLATE, alpha=0.45, linewidth=1.3, zorder=2)
    ax_top.set(
        xlim=(-0.6, 22.8),
        ylim=(len(hops) - 0.4, -0.6),
        yticks=range(len(hops)),
        yticklabels=[h[0] for h in hops],
        xlabel="Elapsed time from seq=5 submission at t = 4.250 s (ms)",
        title="Five-Hop Rectangular GeoBroadcast Cascade Across Overpass (seed set 0)",
    )
    ax_top.grid(axis="x")

    tracked = [
        ("vehicle[1]", "eb_platoon0 (fast lane, 35.0 m/s)", NAVY),
        ("vehicle[3]", "eb_platoon2 (slow lane, 34.6 m/s)", TEAL),
        ("vehicle[4]", "eb_platoon3 (patrol, 38.0 m/s)", CRIMSON),
        ("vehicle[10]", "eb_tail0 (mid lane, 36.1 m/s)", FOREST),
    ]
    for mod_key, label, color in tracked:
        esc = mod_key.replace("[", r"\[").replace("]", r"\]")
        p1 = vecs[(vecs["configname"] == "HighwayProfile1") & vecs["module"].str.contains(esc, regex=True)].iloc[0]
        ctrl = vecs[(vecs["configname"] == "HighwayNoHazardResponse") & vecs["module"].str.contains(esc, regex=True)].iloc[0]
        t1, v1 = p1["vectime"], p1["vecvalue"]
        if len(v1) > 1 and v1[-1] == 0.0 and v1[-2] > 5.0:
            t1, v1 = t1[:-1], v1[:-1]
        tc, vc = ctrl["vectime"], ctrl["vecvalue"]
        if len(vc) > 1 and vc[-1] == 0.0 and vc[-2] > 5.0:
            tc, vc = tc[:-1], vc[:-1]
        ax_bot.plot(t1, v1, color=color, linewidth=2.1, label=label)
        ax_bot.plot(tc, vc, color=color, linewidth=1.2, linestyle="--", alpha=0.50)

    ax_bot.axvline(4.251, color=ORANGE, linestyle=":", linewidth=1.6)
    ax_bot.text(4.40, 29.5, "DENM accepted\n(4.25–4.27 s)", color=ORANGE, fontsize=8.4, fontweight="bold",
                bbox=dict(boxstyle="round,pad=0.25", facecolor="white", edgecolor="none", alpha=0.85))
    ax_bot.axvline(11.0, color=SLATE, linestyle=":", linewidth=1.4)
    ax_bot.text(11.15, 31.0, "DENM expires (11.0 s)\nSpeed control released", color=SLATE, fontsize=8.4,
                bbox=dict(boxstyle="round,pad=0.25", facecolor="white", edgecolor="none", alpha=0.85))
    ax_bot.axhline(16.67, color="#777", linestyle="-.", linewidth=1.0, alpha=0.75)
    ax_bot.text(0.3, 17.3, "Target warningSpeed = 16.67 m/s (60 km/h)", fontsize=8.2, color="#444")

    style_handles = [
        Line2D([0], [0], color="#222", lw=2.1, label="Closed-loop braking (HighwayProfile1)"),
        Line2D([0], [0], color="#222", lw=1.2, ls="--", alpha=0.6, label="Open-loop control (HighwayNoHazardResponse)"),
    ]
    h1, _ = ax_bot.get_legend_handles_labels()
    ax_bot.legend(handles=h1 + style_handles, loc="upper center", bbox_to_anchor=(0.5, -0.17),
                  fontsize=8.2, ncol=3, frameon=True, framealpha=0.95)
    ax_bot.set(xlim=(0, 15.5), ylim=(14, 40.5), xlabel="Simulation time (s)", ylabel="Vehicle speed (m/s)",
               title="Closed-Loop SUMO Speed Adaptation Upon Receiving ITS-G5 DENM")
    ax_bot.grid(True)

    fig.savefig(output_dir / "denm-closed-loop-braking.png", dpi=220)
    plt.close(fig)


def plot_cam_kinematics(result_dir: Path, output_dir: Path):
    results.set_inputs([str(result_dir / "HighwayProfile1-#0.vec")])
    cam_tx = results.get_vectors('module =~ "ItsG5Highway.vehicle[*].cam" AND name =~ "camTransmitted:vector*"')
    spd_df = results.get_vectors('module =~ "ItsG5Highway.vehicle[*].hazardResponse" AND name =~ "vehicleSpeed:vector"')

    picks = [
        ("vehicle[5]", "eb_relay0 — Highway cruise (~36 m/s)", NAVY),
        ("vehicle[1]", "eb_platoon0 — Cruise → DENM braking → release", CRIMSON),
        ("vehicle[7]", "ramp0 — Metered stop → merge acceleration", TEAL),
    ]

    fig, (ax_spd, ax_dt) = plt.subplots(2, 1, figsize=(9.4, 5.6), sharex=True, layout="constrained")
    for mod_key, label, color in picks:
        esc = mod_key.replace("[", r"\[").replace("]", r"\]")
        sr = spd_df[spd_df["module"].str.contains(esc, regex=True)].iloc[0]
        cr = cam_tx[cam_tx["module"].str.contains(esc, regex=True)].iloc[0]
        ts, vs = sr["vectime"], sr["vecvalue"]
        if len(vs) > 1 and vs[-1] == 0.0 and vs[-2] > 5.0:
            ts, vs = ts[:-1], vs[:-1]
        ax_spd.plot(ts, vs, color=color, linewidth=2.0, label=label)

        tc = cr["vectime"]
        dt_ms = np.diff(tc) * 1000.0
        ax_dt.step(tc[1:], dt_ms, where="post", color=color, linewidth=1.7, label=label)
        ax_dt.scatter(tc[1:], dt_ms, color=color, s=14, zorder=4)

    ax_spd.set(ylabel="Speed (m/s)", ylim=(0, 49), title="Kinematic Triggering of Cooperative Awareness Messages (CAMs)")
    ax_spd.legend(loc="upper right", fontsize=8.3, frameon=True, ncol=2)
    ax_spd.grid(True)

    ax_dt.axhline(100.0, color="#888", linestyle=":", linewidth=1.0)
    ax_dt.text(0.3, 115, "100 ms kinematic check floor", fontsize=8.0, color="#666")
    ax_dt.set(xlabel="Simulation time (s)", ylabel="Inter-CAM interval (ms)", xlim=(0, 15.5), ylim=(40, 920),
              title="Adaptive CAM Transmission Intervals (4 m displacement / 0.5 m/s speed / 1 s ceiling)")
    ax_dt.grid(True)

    fig.savefig(output_dir / "cam-kinematics.png", dpi=220)
    plt.close(fig)


def plot_ramp_spatem(result_dir: Path, output_dir: Path):
    results.set_inputs([str(result_dir / "HighwayProfile1-#0.vec")])
    vecs = results.get_vectors('module =~ "ItsG5Highway.vehicle[7].*" OR module =~ "ItsG5Highway.vehicle[11].*" OR module =~ "ItsG5Highway.vehicle[16].*"')

    fig, (ax_phase, ax_age) = plt.subplots(2, 1, figsize=(9.4, 5.3), sharex=True, layout="constrained")
    ramp_cars = [
        ("vehicle[7]", "ramp0 (arrives 1st red → green → yellow)", NAVY),
        ("vehicle[11]", "ramp1 (approaches green → yellow → 2nd red)", TEAL),
        ("vehicle[16]", "ramp2 (approaches 2nd red → green)", ORANGE),
    ]
    for mod_key, label, color in ramp_cars:
        esc = mod_key.replace("[", r"\[").replace("]", r"\]")
        ph = vecs[vecs["module"].str.contains(esc, regex=True) & (vecs["name"] == "movementPhase:vector")].iloc[0]
        age = vecs[vecs["module"].str.contains(esc, regex=True) & (vecs["name"] == "movementObservationAge:vector")].iloc[0]
        ax_phase.step(ph["vectime"], ph["vecvalue"], where="post", color=color, linewidth=2.0, label=label)
        mask = age["vecvalue"] >= 0
        ax_age.plot(age["vectime"][mask], age["vecvalue"][mask] * 1000.0, color=color, linewidth=1.3, alpha=0.85, label=label)

    ax_phase.set(
        yticks=[-1, 3, 6, 8],
        yticklabels=["Unavailable (-1)", "Stop (3)", "Protected Go (6)", "Clearance (8)"],
        ylim=(-2, 9.6),
        ylabel="Observed Signal Phase",
        title="Ramp-Meter Signal Phase Decoded Over ITS-G5 MAPEM/SPATEM",
    )
    ax_phase.legend(loc="lower right", fontsize=8.2, frameon=True)
    ax_phase.grid(True)

    ax_age.axhline(100, color=SLATE, linestyle="--", linewidth=1.0, alpha=0.7)
    ax_age.text(0.3, 108, "100 ms SUMO step / SPATEM period (300 ms maxSpatemAge expiry)", fontsize=8.2, color=SLATE)
    ax_age.set(xlabel="Simulation time (s)", ylabel="SPATEM observation age (ms)", xlim=(0, 16.0), ylim=(-5, 160),
               title="End-to-End SPATEM Observation Freshness at Merging Vehicles")
    ax_age.grid(True)

    fig.savefig(output_dir / "ramp-spatem-observation.png", dpi=220)
    plt.close(fig)


def plot_profiles_and_obstacles(result_dir: Path, output_dir: Path):
    configs = [
        ("HighwayProfile1", "Profile 1\n802.11p"),
        ("HighwayProfile2", "Profile 2\n802.11bd"),
        ("HighwayMixed", "Mixed\nNON_NGV_10"),
        ("HighwayMixedNgvControl", "Mixed NGV\nControl"),
        ("HighwayNoObstacles", "No Obstacles\nFree Space"),
    ]
    results.set_inputs([str(result_dir / f"{c}-#0.sca") for c, _ in configs])
    sc = results.get_scalars('name =~ "camReceived:count" OR name =~ "denmReceived:count"', include_runattrs=True)
    params = results.get_parameters('name =~ "vehicleId"')
    vid_map = {row["module"]: row["value"].strip('"') for _, row in params.iterrows()}

    total_cams, rsu_cams = [], []
    for cfg, _ in configs:
        sub = sc[sc["configname"] == cfg]
        total_cams.append(sub[sub["name"] == "camReceived:count"]["value"].sum())
        rsu_cams.append(sub[sub["module"].str.contains("hazardRsu|rampRsu") & (sub["name"] == "camReceived:count")]["value"].sum())

    x = np.arange(len(configs))
    fig, (ax_l, ax_r) = plt.subplots(1, 2, figsize=(11.4, 4.4), layout="constrained")

    b1 = ax_l.bar(x - 0.19, total_cams, width=0.36, color=NAVY, label="All stations CAM decodes", zorder=3)
    b2 = ax_l.bar(x + 0.19, rsu_cams, width=0.36, color=TEAL, label="Profile 1 RSU CAM decodes", zorder=3)
    ax_l.bar_label(b1, fmt="%.0f", padding=3, fontsize=8.2)
    ax_l.bar_label(b2, fmt="%.0f", padding=3, fontsize=8.2)
    ax_l.set(xticks=x, xticklabels=[lbl for _, lbl in configs], ylabel="Decoded CAMs over 16 s",
             ylim=(0, max(total_cams) * 1.25), title="Access-Profile Interoperability")
    ax_l.legend(loc="upper right", fontsize=8.2)
    ax_l.grid(axis="y")

    p_obs = sc[(sc["configname"] == "HighwayProfile1") & (sc["name"] == "camReceived:count")].set_index("module")["value"]
    p_free = sc[(sc["configname"] == "HighwayNoObstacles") & (sc["name"] == "camReceived:count")].set_index("module")["value"]
    diff = (p_free - p_obs)
    diff = diff[diff > 0].sort_values(ascending=True)
    mods = [vid_map.get(m.rsplit(".", 1)[0], m.split(".")[1]) for m in diff.index]
    bars = ax_r.barh(mods, diff.values, color=ORANGE, zorder=3)
    ax_r.bar_label(bars, fmt="%.0f", padding=3, fontsize=8.4)
    ax_r.set(xlabel="Additional CAMs lost with DielectricObstacleLoss", xlim=(0, max(diff.values) + 1.5),
             title="Per-Vehicle Loss From Dielectric Obstacles")
    ax_r.xaxis.set_major_locator(MaxNLocator(integer=True))
    ax_r.grid(axis="x")

    fig.savefig(output_dir / "profiles-and-obstacles.png", dpi=220)
    plt.close(fig)


def plot_congestion_dcc(result_dir: Path, output_dir: Path):
    configs = [
        ("HighwayCongestionDccOff", "DCC Off", SLATE),
        ("HighwayCongestionDccOn", "DCC On", TEAL),
        ("HighwayCongestionCamFeedback", "DCC + CAM\nFeedback", ORANGE),
    ]
    results.set_inputs([str(result_dir / f"{c}-#0.sca") for c, _, _ in configs])
    sc = results.get_scalars('name =~ "camGenerated:count" OR name =~ "camTransmitted:count" OR name =~ "camReceived:count"', include_runattrs=True)
    agg = sc.groupby(["configname", "name"])["value"].sum().unstack(fill_value=0)

    results.set_inputs([str(result_dir / f"{c}-#0.vec") for c, _, _ in configs])
    cbr_vecs = results.get_vectors('module =~ "ItsG5Highway.vehicle[1].wlan.*" AND name =~ "localChannelBusyRatio*"', include_runattrs=True)

    fig, (ax_cbr, ax_bar) = plt.subplots(1, 2, figsize=(11.2, 4.2), layout="constrained")
    for cfg, label, color in configs:
        sub = cbr_vecs[cbr_vecs["configname"] == cfg]
        if not sub.empty:
            r = sub.iloc[0]
            ax_cbr.plot(r["vectime"], r["vecvalue"] * 100.0, color=color, linewidth=1.7, alpha=0.9, label=label.replace("\n", " "))
    ax_cbr.axvline(4.0, color=CRIMSON, linestyle=":", linewidth=1.3)
    ax_cbr.text(4.2, 95, "Background load starts (4.0 s)", color=CRIMSON, fontsize=8.2, fontweight="bold")
    ax_cbr.axhline(62.0, color="#666", linestyle="--", linewidth=1.0)
    ax_cbr.text(0.2, 64.5, "CAM feedback CBR threshold (62%)", color="#555", fontsize=8.0)
    ax_cbr.set(xlim=(0, 15.5), ylim=(0, 108), xlabel="Simulation time (s)", ylabel="Local Channel Busy Ratio (%)",
               title="Channel Occupancy at eb_platoon0")
    ax_cbr.legend(loc="upper right", fontsize=8.1)
    ax_cbr.grid(True)

    x = np.arange(len(configs))
    gen = [agg.loc[c, "camGenerated:count"] for c, _, _ in configs]
    tx = [agg.loc[c, "camTransmitted:count"] for c, _, _ in configs]
    b1 = ax_bar.bar(x - 0.18, gen, width=0.34, color=NAVY, label="CAMs generated", zorder=3)
    b2 = ax_bar.bar(x + 0.18, tx, width=0.34, color=TEAL, label="CAMs transmitted", zorder=3)
    ax_bar.bar_label(b1, fmt="%.0f", padding=3, fontsize=8.4)
    ax_bar.bar_label(b2, fmt="%.0f", padding=3, fontsize=8.4)
    ax_bar.set(xticks=x, xticklabels=[lbl for _, lbl, _ in configs], ylabel="Fleet CAMs over 16 s",
               ylim=(0, max(gen) * 1.22), title="CAM Rate Adaptation Under Congestion")
    ax_bar.legend(loc="upper right", fontsize=8.2)
    ax_bar.grid(axis="y")

    fig.savefig(output_dir / "congestion-dcc-feedback.png", dpi=220)
    plt.close(fig)


def main():
    apply_style()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=Path("results"))
    parser.add_argument("--output", type=Path, default=Path("doc/media"))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)

    plot_topology_map(args.output)
    plot_denm_closed_loop(args.results, args.output)
    plot_cam_kinematics(args.results, args.output)
    plot_ramp_spatem(args.results, args.output)
    plot_profiles_and_obstacles(args.results, args.output)
    plot_congestion_dcc(args.results, args.output)
    print(f"Generated 6 refined figures in {args.output}")


if __name__ == "__main__":
    main()
