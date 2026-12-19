"""Generate a Cruiser stress scenario or summarize its offscreen perf log."""

import argparse
import csv
import re
import sys
from collections import defaultdict
from pathlib import Path

CASES = (1, 5, 10, 50, 100, "rocks100")
MODES = ("full", "classic", "cluster")
VISIBILITY = ("batched", "lists", "current", "history", "cluster")


def scenario(order):
    print("""section water
windows off
set view street
set clouds off
set clock 4
set wind 0
set sun_elevation 38
set sun_azimuth 32
camera 180 35 360 1150 4 -900
until saltmarsh == 1 30
until house_lod == 0 30
set freeze 1
set saltmarsh_render hidden
set cluster_gpu on
set cluster_audit off
expect lod_gpu_supported == 1""")
    for case in CASES:
        rocks_only = case == "rocks100"
        count = 100 if rocks_only else case
        print("set cluster_lod off")
        print(f"set stress_count {count}")
        if rocks_only:
            print("set stress_houses off")
        print("wait 0.4")
        # Even the nearest cell must qualify for the game's far house LOD.
        print("expect stress_span > 71")
        for run, modes in enumerate((order, reversed(order))):
            for mode in modes:
                classic = mode == "classic"
                adaptive = mode not in ("full", "classic")
                far = classic and not rocks_only
                print("set cluster_lod off")
                print("set house_lod", "far" if far else "full")
                print("set stress_rocks", "coarse" if classic else "dense")
                print(f"until house_lod == {2 if far else 0} 30")
                print("expect house_triangles ==", 209408 if far else 395914)
                if adaptive:
                    print("set cluster_gpu", "off" if mode == "cpu" else "on")
                    if order == VISIBILITY:
                        print("set cluster_driven", "off" if mode == "batched" else "on")
                        print("set cluster_temporal", "on" if mode in ("history", "cluster") else "off")
                        print("set cluster_adaptive", "on" if mode == "cluster" else "off")
                        print("set cluster_hiz", "off" if mode == "lists" else "on")
                    print("set cluster_lod on")
                print("wait 0.7")
                print("expect lod_gpu_input", "> 0" if mode in VISIBILITY else "== 0")
                if order == VISIBILITY and mode != "batched":
                    # Read only the previous submitted frame, outside the timed interval.
                    print("set cluster_readback on")
                    print("wait 0.3")
                print(f"perf_begin {mode}_{case}_{run}")
                print("wait 2")
                print("perf_end")
                if not run and case in (50, 100) and mode != "cpu":
                    print(f"capture {mode}_{case}.png")
        # The CPU audit estimates a cut before scene-depth refinement.
        if order == VISIBILITY:
            print("set cluster_driven on")
            print("set cluster_hiz on")
            print("set cluster_temporal on")
            print("set cluster_adaptive on")
        print("set cluster_gpu on")
        print("set cluster_audit on")
        print("set cluster_lod on")
        print("wait 0.3")
        print("expect lod_saved > 0")
        print(f"perf_begin audit_{case}_0")
        print("wait 0.2")
        print("perf_end")
        print("set cluster_audit off")
    print("set stress_count 0")
    print("quit")


def summarize(path, order):
    runs = defaultdict(dict)
    for line in Path(path).read_text().splitlines():
        match = re.search(
            r"perf: (\w+)_(\w+)_(\d+): (\d+) frames; frame ms avg ([\d.]+)"
            r".*? p95 ([\d.]+).*?cpu ms avg ([\d.]+).*?thermal (\w+)", line)
        if not match:
            continue
        mode, case, run, n, ms, p95, cpu, thermal = match.groups()
        counters = {k: int(v) for k, v in re.findall(r"\b(\w+)=(\d+)\b", line)}
        runs[case, mode][run] = dict(counters, frames=int(n), ms=float(ms),
                                     p95=float(p95), cpu=float(cpu), thermal=thermal)

    extra = ("lod_dispatches", "lod_shared", "lod_reserved", "lod_budget", "lod_matched_input",
             "lod_lists", "lod_commands", "lod_levels", "lod_zdraws", "lod_temporal", "lod_history",
             "lod_resident", "lod_upload", "lod_cached", "lod_bypass", "lod_sample", "lod_saved_bp")
    writer = csv.writer(sys.stdout)
    writer.writerow(("case", "mode", "frames", "mean_ms", "fps", "cpu_ms", "ms_a", "ms_b",
                     "p95_a", "p95_b", "draws", "gpu_input", "cpu_input", "audit_selected",
                     "audit_eligible", "thermal", *extra, "audit_hiz", "list_triangles"))
    for case in CASES:
        audit = runs[str(case), "audit"]["0"]
        eligible = audit["lod_input"]
        for mode in order:
            adaptive = mode not in ("full", "classic")
            pair = runs[str(case), mode]
            a, b = pair["0"], pair["1"]
            for row in (a, b):
                total = row["lod_gpu_input"] + row["lod_input"]
                if "lod_dispatches" in row:
                    if row["lod_reserved"] > row["lod_budget"] or row["lod_matched_input"] > row["lod_gpu_input"]:
                        raise ValueError(f"Inconsistent budget or shared input for {case} {mode}")
                    expected = int(mode in VISIBILITY)
                    if order == VISIBILITY and mode != "batched":
                        if not row.get("lod_last_readback") or not row.get("lod_lists"):
                            raise ValueError(f"No native GPU results for {case} {mode}")
                        if mode != "cluster" and bool(row["lod_levels"]) != (mode in ("history", "current")):
                            raise ValueError(f"Wrong Hi-Z setting for {case} {mode}")
                    if row.get("lod_commands"):
                        if mode not in VISIBILITY[1:] or not 0 < row["lod_lists"] <= row["lod_commands"]:
                            raise ValueError(f"Native command list missing for {case} {mode}")
                        if not row["lod_resident"] or row["lod_upload"]:
                            raise ValueError(f"Geometry not resident after warmup for {case} {mode}")
                        if mode == "cluster" and not row["lod_sample"]:
                            raise ValueError(f"No adaptive depth sample for {case}")
                        if row["lod_bypass"] and (mode != "cluster" or row["lod_levels"] or row["lod_history"]):
                            raise ValueError(f"Inconsistent cooldown for {case} {mode}")
                        if row["lod_temporal"] and (row["lod_zdraws"] or not row["lod_levels"]):
                            raise ValueError(f"Extra prepass or missing pyramid for {case} {mode}")
                        if mode == "history" and not row["lod_history"]:
                            raise ValueError(f"Missing forced history for {case}")
                        if mode == "current" and (row["lod_temporal"] or not row["lod_zdraws"]):
                            raise ValueError(f"Missing current depth pass for {case}")
                        expected = 0 if row["lod_cached"] else 4
                        if row["lod_history"] or row["lod_zdraws"]:
                            expected += 4
                    if row["lod_dispatches"] != expected:
                        raise ValueError(f"Unexpected dispatch count for {case} {mode}")
                if total != (eligible if adaptive else 0):
                    raise ValueError(f"Inconsistent input for {case} {mode}")
            frames = a["frames"] + b["frames"]

            def mean(key):
                return (a[key] * a["frames"] + b[key] * b["frames"]) / frames

            writer.writerow((case, mode, frames, round(mean("ms"), 3), round(1000 / mean("ms"), 2),
                             round(mean("cpu"), 3), a["ms"], b["ms"], a["p95"], b["p95"],
                             a["draws"], a["lod_gpu_input"], a["lod_input"],
                             audit["lod_drawn"] if adaptive else "",
                             eligible if adaptive else "",
                             "/".join(sorted({a["thermal"], b["thermal"]})),
                             *(a.get(key, "") for key in extra),
                             audit.get("lod_hiz", "") if adaptive else "",
                             a["lod_last_readback"] if order == VISIBILITY and mode != "batched" else ""))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--visibility", action="store_true", help="compare batching, native lists, current, previous and adaptive depth")
    group.add_argument("--selection", action="store_true", help="compare CPU-only and GPU-preferred selection")
    parser.add_argument("log", nargs="?", help="summarize the matching log as CSV instead of generating a script")
    args = parser.parse_args()
    modes = VISIBILITY if args.visibility else ("cpu", "cluster") if args.selection else MODES
    if args.log:
        summarize(args.log, modes)
    else:
        scenario(modes)
