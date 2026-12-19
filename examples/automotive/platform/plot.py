# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot verified single-run measurements from check.py."""


def plot(rows, output):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    blue, amber, green, navy = "#2164a6", "#cf620c", "#128170", "#16334a"
    fig, grid = plt.subplots(2, 2, figsize=(11.5, 7.1), layout="constrained")
    a, b, c, d = grid.flat
    for ax in grid.flat:
        ax.spines[["top", "left", "right"]].set_visible(False)
        ax.spines["bottom"].set_color("#adbccc")
        ax.tick_params(length=0, pad=5, colors=navy)
        ax.grid(axis="y", color="#dce4ec", linewidth=0.8)
        ax.set_axisbelow(True)
        ax.set_ylim(bottom=0)

    def title(ax, text):
        ax.set_title(text, loc="left", color=navy, fontsize=12, weight="bold", pad=12)

    title(a, "A   From warning to actuator at 810 ms")
    layouts = ["Distributed", "Domain", "Zonal"]
    base = [0.0] * len(layouts)
    for field, label, color in [("radio_ms", "Radio", blue), ("can_ms", "CAN", green), ("ecu_ms", "ECU", navy),
                                ("ethernet", "Other links and gates", amber)]:
        values = [rows[name][field] if field != "ethernet" else rows[name]["egress_ms"] + rows[name]["uplink_ms"]
                  for name in layouts]
        a.bar(layouts, values, bottom=base, label=label, width=0.55, color=color)
        base = [x + y for x, y in zip(base, values)]
    for i, value in enumerate(base):
        a.text(i, value + 0.06, f"{value:.3f}", ha="center", color=navy)
    a.set_ylim(0, 3.1)
    a.set_ylabel("Elapsed time (ms)")
    a.legend(loc="upper left", frameon=False, ncol=4, fontsize=9, columnspacing=1.1, handlelength=1.1)

    title(b, "B   First slower speed with a 100 ms traffic step")
    for offset, suffix, label, color in [(-0.18, "", "810 ms event", blue), (0.18, "Late", "898 ms event", amber)]:
        bars = b.bar([i + offset for i in range(3)], [rows[name + suffix]["reaction_ms"] for name in layouts],
                     width=0.36, label=label, color=color)
        b.bar_label(bars, padding=3, color=navy, fontsize=9)
    b.set_xticks(range(3), layouts)
    b.set_ylabel("Time after warning (ms)")
    b.set_ylim(0, 270)
    b.legend(loc="upper left", frameon=False, ncol=2, fontsize=9)

    title(c, "C   Traffic step and incident phase, distributed")
    steps = [1, 5, 10, 20, 50, 100]
    for suffix, label, color, marker in [("", "810 ms event", blue, "o"), ("Late", "898 ms event", amber, "s")]:
        values = [rows[f"Step{x}ms{suffix}"]["reaction_ms"] for x in steps[:-1]] + [rows["Distributed" + suffix]["reaction_ms"]]
        c.plot(range(6), values, color=color, marker=marker, linewidth=2, label=label)
    c.set_xticks(range(6), steps)
    c.set_xlabel("SUMO step (ms, discrete levels)")
    c.set_ylabel("Time to first slower speed (ms)")
    c.set_ylim(0, 205)
    c.legend(loc="upper left", frameon=False, fontsize=9)

    title(d, "D   One missed FlexRay slot with 1 ms service")
    names = ["Cycle2500us", "Gateway1ms", "Cycle10ms"]
    labels = ["2.5", "5", "10"]
    received = rows["Domain"]["actuator_ms"]
    d.bar(labels, [received] * 3, width=0.55, color=navy, label="Original slot")
    values = [rows[n]["actuator_ms"] - received for n in names]
    d.bar(labels, values, bottom=received, width=0.55, color=green, label="One extra cycle")
    for i, value in enumerate(values):
        d.text(i, received + value + 0.25, f"{received + value:.3f}", ha="center", color=navy)
    d.set_ylim(0, 14)
    d.set_xlabel("FlexRay cycle (ms)")
    d.set_ylabel("Time to actuator (ms)")
    d.legend(loc="upper left", frameon=False, fontsize=9)
    fig.savefig(output, dpi=160)
    plt.close(fig)
