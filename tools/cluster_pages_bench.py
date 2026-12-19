"""Repeat the coast and grid in isolated macOS processes, reversing order on the second pass."""

import argparse
import contextlib
import csv
from pathlib import Path
import re
import subprocess

from cluster_route import scenario

# Only the loader and explicit renderer switches change. Keep cameras, timing and grid identical.
MODES = [
    ("full", "lod", "off", 0),
    ("resident", "lod", "on", 0),
    ("pages", "pages", "on", 0),
    ("resident48", "lod", "on", 48),
    ("pages48", "pages", "on", 48),
    ("pages_ids", "pages", "ids", 0),
]
MIB = 1024**2


def run(exe, out, order, mode, close_grid=False):
    label, loader, selection, budget = mode
    root = out / f"{order}_{label}"
    root.mkdir(exist_ok=True, parents=True)
    script = root / "route.txt"
    with script.open("w") as commands, contextlib.redirect_stdout(commands):
        scenario(selection, budget)
    if label in ("cpu48", "gpu48", "hiz48", "flat48", "original48", "tree48"):
        # Same route and waits. Count only the timed regions and keep startup out of demand counts.
        controls = "set cluster_page_gpu " + ("off" if label == "cpu48" else "on")
        if label == "hiz48":
            controls += "\nset cluster_adaptive off"
        text = script.read_text().replace("set view street", "set view street\n" + controls)
        if close_grid:
            # Append a separate timed region, leaving both standard regions intact.
            text = text.replace("capture grid.png", """capture grid.png
camera 180 10 6 1173.5 0.6 -896.5
until page_dense > 0 15
wait 1.2
until page_pending == 0 15
perf_begin close
wait 3
perf_end
capture close.png""")
        script.write_text(text.replace("perf_begin ", "set page_reset_counters on\nperf_begin "))
    with (root / "run.log").open("w") as log:
        subprocess.run(["/usr/bin/time", "-l", exe, f"--cluster-{loader}", "--frame-size", "1120x630",
                        "--offscreen", "--no-settings", "--no-audio", "--script", script, "--user-dir", root],
                       stdout=log, stderr=subprocess.STDOUT, check=True)


def results(out, order, mode, close_grid=False):
    label, loader, _, budget = mode
    root = out / f"{order}_{label}"
    log = (root / "run.log").read_text()
    captures = ("coast", "grid", "close") if close_grid else ("coast", "grid")
    passed = "5 passed, 0 failed" if close_grid else "3 passed, 0 failed"
    if passed not in log or not all((root / f"{s}.png").exists() for s in captures):
        raise RuntimeError(f"Incomplete run in {root}")
    peak, rss = [int(re.search(r"(\d+) +" + name, log)[1]) / MIB
                 for name in ("peak memory footprint", "maximum resident set size")]
    grid_refinements = 0
    for case in ("moving", *captures[1:]):
        line = next(s for s in log.splitlines() if f"perf: {case}:" in s and " frames;" in s)
        frames, avg, p95, p99, worst = re.search(
            r"(\d+) frames; frame ms avg ([\d.]+).*?p95 ([\d.]+) p99 ([\d.]+) max ([\d.]+)", line).groups()
        cpu = re.search(r"cpu ms avg [\d.]+ p50 ([\d.]+).*?p99 ([\d.]+)", line)
        thermal = re.search(r"thermal (\w+)", line)
        counters = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
        if budget and (counters["lod_limit"] != budget * MIB or counters["lod_workspace"] > budget * MIB):
            raise RuntimeError(f"Workspace check failed in {root}")
        if label == "feedback48" and not counters.get("page_feedback"):
            raise RuntimeError(f"Missing renderer feedback in {root}")
        if label == "baseline48" and counters.get("page_feedback"):
            raise RuntimeError(f"Baseline already uses feedback in {root}")
        if label == "flat48" and "page_splits" in counters:
            raise RuntimeError(f"Expected a flat page build in {root}")
        if label in ("tree48", "original48") and not all(counters.get("page_" + key) for key in ("splits", "refinements", "source")):
            raise RuntimeError(f"Missing cumulative branch activity in {root}")
        if label in ("gpu48", "hiz48", "flat48", "original48", "tree48"):
            if not counters.get("page_gpu") or not counters.get("page_read") or counters["page_cpu"]:
                raise RuntimeError(f"GPU demand was not active throughout {case} in {root}")
            if label == "hiz48" and counters["page_hiz"] != counters["page_gpu"]:
                raise RuntimeError(f"Missing depth for {case} in {root}")
        if label == "cpu48" and (not counters.get("page_cpu") or counters["page_gpu"]):
            raise RuntimeError(f"CPU demand unavailable in {root}")
        if label == "prior48" and (not counters.get("page_feedback") or "page_gpu" in counters):
            raise RuntimeError(f"Expected previous CPU page build in {root}")
        if case == "grid":
            grid_refinements = counters.get("page_refinements", 0)
        if case == "close" and (not counters["page_dense"] or counters["page_pending"] or
                                (label in ("tree48", "original48") and counters["page_refinements"] <= grid_refinements)):
            raise RuntimeError(f"No settled dense detail in {root}")
        if case in ("grid", "close") and (counters["stress_cells"], counters["dense_tris"], counters["house_tris"]) != (
                100, 123904, 395914):
            raise RuntimeError(f"Unexpected grid in {root}")
        if loader == "pages" and (counters["page_failures"] or not counters["page_uploads"]
                                  or counters["page_peak"] > 32 * MIB):
            raise RuntimeError(f"Stream check failed in {root}")
        yield [label, order, case, int(frames), float(avg), round(1000 / float(avg), 2), p95, p99, worst,
               round(peak, 2), round(rss, 2), round(counters["lod_workspace"] / MIB, 2),
               round(counters.get("page_peak", 0) / MIB, 2), round(counters.get("page_bytes", 0) / MIB, 2),
               counters.get("page_uploads", 0), counters.get("page_evictions", 0), counters.get("page_pending", 0),
               counters.get("page_wanted", ""), *[counters.get("page_" + key, "") for key in
                   ("gpu", "cpu", "read", "hiz", "hidden", "buffers", "splits", "refinements", "source")],
               *(cpu.groups() if cpu else ("", "")), thermal[1] if thermal else ""]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("build/release/cruiser"))
    parser.add_argument("--out", type=Path, default=Path("build/clusters/pages"))
    parser.add_argument("--summarize", action="store_true", help="only parse existing logs")
    comparison = parser.add_mutually_exclusive_group()
    comparison.add_argument("--gpu-pages", action="store_true", help="compare CPU, GPU and always-on Hi-Z at 48 MiB")
    comparison.add_argument("--prior-exe", type=Path, help="also include the previous CPU feedback executable")
    comparison.add_argument("--baseline-exe", type=Path, help="compare a prior pages build to feedback and resident at 48 MiB")
    comparison.add_argument("--flat-exe", type=Path, help="compare flat GPU pages to hierarchical GPU pages at 48 MiB")
    comparison.add_argument("--tree-exe", type=Path, help="compare two hierarchical GPU builds at 48 MiB")
    parser.add_argument("--close-grid", action="store_true", help="append settled dense close-up to --flat-exe or --tree-exe runs")
    args = parser.parse_args()
    if args.close_grid and not (args.flat_exe or args.tree_exe):
        parser.error("--close-grid requires --flat-exe or --tree-exe")
    modes = MODES
    if args.gpu_pages or args.prior_exe:
        labels = (["prior48"] if args.prior_exe else []) + ["cpu48", "gpu48", "hiz48"]
        modes = [(label, "pages", "on", 48) for label in labels]
    if args.flat_exe or args.tree_exe:
        reference = "flat48" if args.flat_exe else "original48"
        modes = [(label, "pages", "on", 48) for label in (reference, "tree48")]
    if args.baseline_exe:
        modes = [("resident48", "lod", "on", 48), ("baseline48", "pages", "on", 48),
                 ("feedback48", "pages", "on", 48)]
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    with (out / "memory.csv").open("w", newline="") as file:
        writer = csv.writer(file)
        writer.writerow("mode order case frames avg_ms fps p95_ms p99_ms max_ms process_peak_mib peak_rss_mib "
                        "workspace_end_mib detail_peak_mib detail_end_mib uploads evictions pending wanted_end "
                        "gpu cpu reads hiz hidden feedback_bytes splits refinements source_bytes "
                        "cpu_p50_ms cpu_p99_ms thermal".split())
        for order, sequence in [("forward", modes), ("reverse", reversed(modes))]:
            for mode in sequence:
                if not args.summarize:
                    exe = args.baseline_exe if mode[0] == "baseline48" else args.exe
                    if mode[0] == "prior48":
                        exe = args.prior_exe
                    if mode[0] == "flat48":
                        exe = args.flat_exe
                    if mode[0] == "original48":
                        exe = args.tree_exe
                    run(exe.resolve(), out, order, mode, args.close_grid)
                for row in results(out, order, mode, args.close_grid):
                    writer.writerow(row)
                    print(*row, flush=True)
                file.flush()


if __name__ == "__main__":
    main()
