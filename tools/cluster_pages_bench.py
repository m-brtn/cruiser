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


def run(exe, out, order, mode):
    label, loader, selection, budget = mode
    root = out / f"{order}_{label}"
    root.mkdir(exist_ok=True, parents=True)
    script = root / "route.txt"
    with script.open("w") as commands, contextlib.redirect_stdout(commands):
        scenario(selection, budget)
    with (root / "run.log").open("w") as log:
        subprocess.run(["/usr/bin/time", "-l", exe, f"--cluster-{loader}", "--frame-size", "1120x630",
                        "--offscreen", "--no-settings", "--no-audio", "--script", script, "--user-dir", root],
                       stdout=log, stderr=subprocess.STDOUT, check=True)


def results(out, order, mode):
    label, loader, _, _ = mode
    root = out / f"{order}_{label}"
    log = (root / "run.log").read_text()
    if "3 passed, 0 failed" not in log or not all((root / f"{s}.png").exists() for s in ("coast", "grid")):
        raise RuntimeError(f"Incomplete run in {root}")
    peak, rss = [int(re.search(r"(\d+) +" + name, log)[1]) / MIB
                 for name in ("peak memory footprint", "maximum resident set size")]
    for case in ("moving", "grid"):
        line = next(s for s in log.splitlines() if f"perf: {case}:" in s and " frames;" in s)
        frames, avg, p95, p99, worst = re.search(
            r"(\d+) frames; frame ms avg ([\d.]+).*?p95 ([\d.]+) p99 ([\d.]+) max ([\d.]+)", line).groups()
        counters = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
        if case == "grid" and (counters["stress_cells"], counters["dense_tris"], counters["house_tris"]) != (
                100, 123904, 391074):
            raise RuntimeError(f"Unexpected grid in {root}")
        if loader == "pages" and (counters["page_failures"] or not counters["page_uploads"]
                                  or counters["page_peak"] > 32 * MIB):
            raise RuntimeError(f"Stream check failed in {root}")
        yield [label, order, case, int(frames), float(avg), round(1000 / float(avg), 2), p95, p99, worst,
               round(peak, 2), round(rss, 2), round(counters["lod_workspace"] / MIB, 2),
               round(counters.get("page_peak", 0) / MIB, 2), round(counters.get("page_bytes", 0) / MIB, 2),
               counters.get("page_uploads", 0), counters.get("page_evictions", 0), counters.get("page_pending", 0)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("build/release/cruiser"))
    parser.add_argument("--out", type=Path, default=Path("build/clusters/pages"))
    parser.add_argument("--summarize", action="store_true", help="only parse existing logs")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    with (out / "memory.csv").open("w", newline="") as file:
        writer = csv.writer(file)
        writer.writerow("mode order case frames avg_ms fps p95_ms p99_ms max_ms process_peak_mib peak_rss_mib "
                        "workspace_end_mib detail_peak_mib detail_end_mib uploads evictions pending".split())
        for order, modes in [("forward", MODES), ("reverse", reversed(MODES))]:
            for mode in modes:
                if not args.summarize:
                    run(args.exe.resolve(), out, order, mode)
                for row in results(out, order, mode):
                    writer.writerow(row)
                    print(*row, flush=True)
                file.flush()


if __name__ == "__main__":
    main()
