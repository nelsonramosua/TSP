#!/usr/bin/env python3
"""Plots solution quality against running time from the CSV of the command line tool.

    ./TSP -f instances/berlin52.tsp -a all -r 20 -o 7542 --csv > results.csv
    python3 tools/plot_results.py results.csv results.png

One panel per instance; each point is an algorithm's mean gap and mean time, and the bar spans its best and worst runs.
Rows with no known optimum are measured against the best cost in the file.
Needs matplotlib.
"""
import csv
import sys
from collections import defaultdict
from statistics import mean

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: plot_results.py RESULTS.csv OUTPUT.png")

    runs = defaultdict(lambda: defaultdict(list))  # instance -> algorithm -> rows
    with open(sys.argv[1], newline="") as f:
        for row in csv.DictReader(f):
            runs[row["instance"]][row["algorithm"]].append(row)
    if not runs:
        sys.exit("no results in " + sys.argv[1])

    fig, axes = plt.subplots(1, len(runs), figsize=(7.5 * len(runs), 5.5), squeeze=False, layout="constrained")
    for ax, (instance, algorithms) in zip(axes[0], runs.items()):
        rows = [r for rs in algorithms.values() for r in rs]
        known = all(r["gap_percent"] for r in rows)
        best = min(float(r["cost"]) for r in rows)
        for name, rs in algorithms.items():
            gaps = [float(r["gap_percent"]) if known else 100 * (float(r["cost"]) / best - 1) for r in rs]
            seconds = max(mean(float(r["seconds"]) for r in rs), 1e-6)  # 0 cannot go on a log axis
            gap = mean(gaps)
            ax.errorbar(seconds, gap, yerr=[[gap - min(gaps)], [max(gaps) - gap]], fmt="o", color="#0b7261", capsize=3)
            ax.annotate(name, (seconds, gap), xytext=(6, 5), textcoords="offset points", fontsize=9)
        ax.set_xscale("log")
        ax.set_title(f"{instance} ({rows[0]['n']} cities)")
        ax.set_xlabel("mean time per run (s)")
        ax.set_ylabel("gap to the optimum (%)" if known else "gap to the best tour found (%)")
        ax.grid(alpha=0.25)
        ax.spines[["top", "right"]].set_visible(False)
    fig.savefig(sys.argv[2], dpi=130)


if __name__ == "__main__":
    main()