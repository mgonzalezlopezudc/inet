"""Rebuild the focused assertion ledger and the accompanying audit plot."""

import csv
from collections import Counter
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Patch


HERE = Path(__file__).resolve().parent


def load_tsv(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def key(row):
    return row["fixture"], row["group"]


def wifi_review():
    review = {}
    for row in load_tsv(HERE / "wifi-protocol-review.tsv"):
        review[key(row)] = (row["correctness"], row["usefulness"], row["evidence"])
    assert len(review) == 17
    return review


def make_ledger():
    wifi = wifi_review()
    module_unit = {key(row): row for row in load_tsv(HERE / "module-unit-review.tsv")}
    follow_up = {key(row): row for row in load_tsv(HERE / "follow-up-review.tsv")}
    assert len(module_unit) == 12
    assert len(follow_up) == 4
    repaired = {
        ("tests/protocol/wifi/11n/N_Ampdu.test", "1"): (
            "Useful", "6743b925fb", "Qualifying mixed-flow and aggregate-first controls establish the HT probe's observation boundary."
        ),
        ("tests/protocol/wifi/common/WifiDropFrame.test", "2"): (
            "Limited", "a2d7257fed", "The corrected description matches the observed drop and retry. The paired fixture checks interference."
        ),
        ("tests/protocol/wifi/common/WifiBasicPostBarReservation.test", "1"): (
            "Useful", "05b95321ba", "The revised observer rejects a wrong-TID zero-Duration response and requires a correlated Basic BA."
        ),
    }

    rows = []
    for old in load_tsv(HERE / "historical-assessments.tsv"):
        if old["prior usefulness"] != "Limited":
            continue
        group = key(old)
        prior_pending = old["basis"].startswith("Current execution")
        previous = "Awaiting review" if prior_pending else old["current usefulness"]
        row = dict(fixture=group[0], group=group[1], category=old["category"])
        row["747fb8c98f usefulness"] = old["prior usefulness"]
        row["2f24dc2da7 usefulness"] = previous
        row["747fb8c98f model correctness"] = old["prior model correctness"]
        row["2f24dc2da7 model correctness"] = old["current model correctness"]
        correctness, current = old["current model correctness"], previous
        basis = "Carried forward from the matched audit"
        evidence = old["current evidence or limit"]
        source = "historical-assessments.tsv"
        if group in wifi:
            assert prior_pending
            correctness, current, evidence = wifi.pop(group)
            basis, source = "Wi-Fi protocol re-audit", "wifi-protocol-review.tsv"
        elif group in module_unit:
            assert prior_pending
            review = module_unit.pop(group)
            correctness, current = "Correct", review["usefulness"]
            basis, source = "Module and unit re-audit", review["current source"]
            evidence = review["current evidence or limit"]
        elif group in repaired:
            assert not prior_pending
            current, commit, evidence = repaired.pop(group)
            correctness = "Correct"
            basis, source = "Published repair review", commit
        elif prior_pending and old["category"] == "misc" and group[0].startswith("tests/misc/ns3/"):
            assert "INET_NS3_REFERENCE" in old["prior assertion"]
            correctness, current = "Unresolved", "Historical diagnostic"
            basis, source = "Shared ns-3 comparator review", "tests/misc/ns3/lib/check_exchange.py:187"
            evidence = "Exact reference mode was skipped. The standalone workload passed its independent capture checks."
        row["05b95321ba disposition"] = current
        row["05b95321ba model correctness"] = correctness
        row.update(basis=basis, evidence=evidence, source=source)
        if group in follow_up:
            assert basis == "Carried forward from the matched audit" and correctness == "Unresolved"
            review = follow_up.pop(group)
            correctness, current = review["correctness"], review["usefulness"]
            row.update(basis="Targeted follow-up", evidence=review["evidence"], source=review["source"])
        row["2f80273e17 disposition"] = current
        row["2f80273e17 model correctness"] = correctness
        rows.append(row)

    assert not wifi and not module_unit and not repaired and not follow_up
    assert len({key(row) for row in rows}) == len(rows) == 313
    assert all(row["05b95321ba disposition"] != "Awaiting review" for row in rows)
    assert sum(row["basis"] == "Shared ns-3 comparator review" for row in rows) == 14
    with (HERE / "comparison.tsv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    return rows


def make_plot(rows, columns, styles, title, filename, footnote):
    labels = [
        "747fb8c98f\nInitial audit",
        "2f24dc2da7\nFollow-up audit",
        "05b95321ba\nUpdated comparison",
        "2f80273e17\nTargeted re-audit",
    ]
    matplotlib.rcParams["svg.hashsalt"] = "inet-80211-limited-review-05b95321ba"
    fig, ax = plt.subplots(figsize=(11.5, 4.7))
    fig.subplots_adjust(left=0.16, right=0.965, top=0.78, bottom=0.24)
    fig.text(0.03, 0.925, title, fontsize=18, weight="bold")
    fig.text(0.03, 0.85, "The same 313 assertion groups rated limited in the initial audit", fontsize=11)
    for y, column in enumerate(columns):
        counts = Counter(row[column] for row in rows)
        left = 0
        for label, (color, foreground) in styles.items():
            count = counts[label]
            if not count:
                continue
            ax.barh(y, count, left=left, color=color, height=0.52, edgecolor="white", linewidth=0.6)
            if count < 10:
                # Put narrow adjacent segments on opposite sides of the bar.
                above = label == "Incorrect"
                ax.annotate(str(count), (left + count / 2, y + (-0.22 if above else 0.22)),
                            (0, 10 if above else -11), textcoords="offset points",
                            ha="center", va="bottom" if above else "top", fontsize=9, color="#363d47")
            else:
                ax.text(left + count / 2, y, str(count), color=foreground, ha="center", va="center",
                        fontsize=10 if count < 20 else 12, weight="bold")
            left += count
        assert left == len(rows)
    ax.set_yticks(range(len(labels)), labels)
    ax.set_xlim(0, len(rows))
    ax.set_ylim(len(labels) - 0.55, -0.5)
    ax.spines[:].set_visible(False)
    ax.tick_params(left=False, bottom=False, labelbottom=False, pad=8)
    legend = [Patch(color=color, label=label) for label, (color, _) in styles.items()]
    fig.legend(handles=legend, loc="lower left", bbox_to_anchor=(0.024, 0.14), ncols=5, frameon=False)
    fig.text(0.03, 0.09, footnote, fontsize=10, color="#363d47")
    svg = HERE / f"{filename}.svg"
    fig.savefig(svg, metadata={"Date": None})
    svg.write_text("\n".join(line.rstrip() for line in svg.read_text().splitlines()) + "\n")
    fig.savefig(HERE / f"{filename}.png", dpi=180)
    plt.close(fig)
    for label, column in zip(labels, columns):
        print(label.replace("\n", " "), dict(Counter(row[column] for row in rows)))


if __name__ == "__main__":
    rows = make_ledger()
    make_plot(
        rows,
        ["747fb8c98f usefulness", "2f24dc2da7 usefulness", "05b95321ba disposition", "2f80273e17 disposition"],
        {
            "Useful": ("#08786f", "white"),
            "Limited": ("#e9bd68", "#252525"),
            "Tracking only": ("#775198", "white"),
            "Historical diagnostic": ("#486487", "white"),
            "Awaiting review": ("#d5d9de", "#252525"),
        },
        "Usefulness of model-specific Wi-Fi assertions",
        "comparison",
        "The latest row reassesses four groups. The 14 optional ns-3 comparisons were skipped.",
    )
    make_plot(
        rows,
        [f"{revision} model correctness" for revision in ["747fb8c98f", "2f24dc2da7", "05b95321ba", "2f80273e17"]],
        {
            "Correct": ("#08786f", "white"),
            "Incorrect": ("#b55045", "white"),
            "Unresolved": ("#e9bd68", "#252525"),
            "Not applicable": ("#775198", "white"),
        },
        "Correctness of model-specific Wi-Fi assertions",
        "correctness-comparison",
        "One cache-retention assertion and the 14 skipped ns-3 comparisons remain unresolved.",
    )
