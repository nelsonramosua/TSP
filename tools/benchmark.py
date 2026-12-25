#!/usr/bin/env python3
"""Runs the benchmark, adds it to the history that the benchmarks page shows, and says whether anything got worse.

    make TSP
    python3 tools/benchmark.py run --commit "$(git rev-parse HEAD)" history.json
    python3 tools/benchmark.py check history.json

`run` solves every instance below with every algorithm that takes its size, the random ones with SEEDS seeds each.
On the same machine and code, costs repeat exactly, because the seeds are fixed: so any change in quality comes from the code.
Times depend on the machine, and are only compared loosely.

`check` compares the last entry with the median of the ones before it, and fails (exit status 1) if an algorithm got worse.
It is a command of its own so that the new results can be published before failing.
"""
import argparse
import csv
import json
import os
import subprocess
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
from math import exp, log
from statistics import mean, median

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INSTANCES = {"eil51": 426, "berlin52": 7542, "brazil58": 25395, "pr76": 108159, "kroA100": 21282, "a280": 2579, "pcb442": 50778}
HEURISTICS = ["nn", "greedy", "nearest-ins", "farthest-ins", "savings", "christofides", "2opt", "oropt", "3opt", "lk",
              "tabu", "sa", "aco", "grasp", "ispo", "ga", "ils"]
EXACT = ["bnc"]
MAX_ENTRIES = 180

COMPARED = 7       # entries before the last one
GAP_POINTS = 0.1   # worse by more than this many percentage points...
GAP_RATIO = 1.1    # ...and by this ratio
TIME_RATIO = 2.0
TIME_FLOOR = 0.01  # seconds: faster than this, it is mostly noise


def solve(instance, algorithm, seeds, timeout):
    """[(gap in %, seconds)] of each run; [] if the algorithm does not take an instance of this size."""
    command = [os.path.join(ROOT, "TSP"), "--file", os.path.join(ROOT, "instances", instance + ".tsp"), "--algo", algorithm,
               "--runs", str(seeds), "--optimal", str(INSTANCES[instance]), "--csv"]
    done = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    if "above its limit" in done.stderr:
        return []
    rows = list(csv.DictReader(done.stdout.splitlines()))
    if done.returncode != 0:
        sys.exit(f"{algorithm} on {instance} failed:\n{done.stderr}")
    gaps = [100 * (float(row["cost"]) / INSTANCES[instance] - 1) for row in rows]
    if min(gaps, default=0) < -1e-6 or (algorithm in EXACT and max(gaps, default=0) > 1e-6):
        sys.exit(f"{algorithm} on {instance} gave a cost that cannot be right: {rows}")
    return [(gap, float(row["seconds"])) for gap, row in zip(gaps, rows)]


def run(options):
    history = []
    if os.path.exists(options.history):
        with open(options.history) as f:
            history = json.load(f)

    jobs = [(instance, algorithm) for instance in INSTANCES for algorithm in HEURISTICS + EXACT]
    with ThreadPoolExecutor(options.jobs) as pool:
        runs = list(pool.map(lambda job: solve(*job, options.seeds, options.timeout), jobs))

    results = defaultdict(dict)
    for (instance, algorithm), measured in zip(jobs, runs):
        if not measured:
            continue
        gaps = [gap for gap, _ in measured]
        results[algorithm][instance] = {
            "gap": round(mean(gaps), 4), "best": round(min(gaps), 4), "worst": round(max(gaps), 4),
            "seconds": round(mean(seconds for _, seconds in measured), 6), "runs": len(measured),
        }
    history.append({"date": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%MZ"), "commit": options.commit, "results": results})
    with open(options.history, "w") as f:
        json.dump(history[-MAX_ENTRIES:], f, separators=(",", ":"))
    print(f"{len(history[-MAX_ENTRIES:])} entries in {options.history}")


def check(options):
    with open(options.history) as f:
        *before, last = json.load(f)
    before = before[-COMPARED:]
    if not before:
        print("Nothing to compare with yet.")
        return

    problems = []
    for algorithm, by_instance in last["results"].items():
        slower = []
        for instance, now in by_instance.items():
            earlier = [entry["results"][algorithm][instance] for entry in before if instance in entry["results"].get(algorithm, {})]
            if not earlier:
                continue
            usual = median(e["gap"] for e in earlier)
            if now["gap"] > max(usual + GAP_POINTS, usual * GAP_RATIO):
                problems.append(f"{algorithm} on {instance}: {now['gap']:.2f}% above the optimum, and it was {usual:.2f}%")
            usual = median(e["seconds"] for e in earlier)
            slower.append(log(max(now["seconds"], TIME_FLOOR) / max(usual, TIME_FLOOR)))
        # over all instances, because one alone may just have been unlucky
        if slower and exp(mean(slower)) > TIME_RATIO:
            problems.append(f"{algorithm}: {exp(mean(slower)):.1f} times slower than it was")
    for algorithm in before[-1]["results"]:
        if algorithm not in last["results"]:
            problems.append(f"{algorithm}: no results any more")

    if problems:
        sys.exit("Worse than before:\n" + "\n".join("  " + p for p in problems))
    print(f"Nothing got worse, compared with {len(before)} earlier run(s).")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True)
    running = commands.add_parser("run")
    running.add_argument("history")
    running.add_argument("--commit", default="")
    running.add_argument("--seeds", type=int, default=10)
    running.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="at the same time (default: half of the processors)")
    running.add_argument("--timeout", type=float, default=1200, help="seconds for each algorithm and instance")
    running.set_defaults(action=run)
    checking = commands.add_parser("check")
    checking.add_argument("history")
    checking.set_defaults(action=check)
    options = parser.parse_args()
    options.action(options)


if __name__ == "__main__":
    main()
