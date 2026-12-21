"""Compare live Quench indirect light modes at the same scale, shadow size and cameras."""

import argparse
from pathlib import Path
import re
from statistics import median

from bench_fleet import MODES, QUALITY, SCRIPTS, check_indirect, number, run, write

METRICS = ("p50", "p95", "cpu_p50", "gpu_game", "prepass", "gather", "probes", "peak_MiB")


def collect(path, mode, size, quality, scenes):
    text = (path / "log").read_text()
    if "0 failed" not in text or "FAIL line" in text:
        raise ValueError(f"Scenario failed, see {path / 'log'}")
    water, shadows = QUALITY[quality]
    for scene in scenes:
        prefix = f" perf: {scene}: "
        timing, gpu = (s.split(prefix, 1)[1] for s in text.splitlines() if prefix in s)
        check_indirect(path, scene, timing, mode)
        flags = [f"render={size}", f"shadow_size={shadows}", f"water={water}", "aa=TAA", "sun_shadows=maps"]
        for flag in flags:
            if flag not in timing.split():
                raise ValueError(f"{scene} expected {flag} in {path}. Check hardware support.")
        if "thermal nominal;" not in timing:
            print(f"Warning, check thermal status for {scene} in {path}")
        passes = dict(re.findall(r"(\w+) ([\d.]+)\b", gpu.split(";")[0]))
        if mode != "sky" and "gather" not in passes or mode == "hybrid" and "probes" not in passes:
            raise ValueError(f"Indirect GPU timing not recorded for {scene} in {path}")
        yield dict(scene=scene, mode=mode, render=size, quality=quality,
                   frames=int(number(timing, r"(\d+) frames;")),
                   p50=number(timing, r"frame ms avg .*?p50 ([\d.]+)"),
                   p95=number(timing, r"frame ms avg .*?p95 ([\d.]+)"),
                   cpu_p50=number(timing, r"cpu ms avg .*?p50 ([\d.]+)"),
                   gpu_game=float(passes["game"]), prepass=float(passes.get("prepass", 0)),
                   gather=float(passes.get("gather", 0)), probes=float(passes.get("probes", 0)),
                   peak_MiB=round(number(text, r"(\d+)\s+peak memory footprint") / 2**20, 2),
                   nominal="thermal nominal;" in timing, run=path.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--quality", choices=QUALITY, default="high")
    parser.add_argument("--size", default="1920x1080")
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--screen-only", action="store_true", help="omit hardware probe tracing")
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("--rounds must be positive")
    modes = MODES[:2] if args.screen_only else MODES
    base = (SCRIPTS / "indirect.txt").read_text()
    scenes = re.findall(r"^perf_begin (\w+)$", base, re.M)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    rows = []
    for i in range(args.rounds):
        # Rotate the order to share cold starts and thermal load.
        start = i % len(modes)
        for mode in modes[start:] + modes[:start]:
            folder = out / f"{mode}_{i+1}"
            scenario = out / f"{mode}.txt"
            scenario.write_text(base.replace("set indirect sky", "set indirect " + mode, 1))
            run(args.executable.resolve(), folder, scenario, args.size, args.quality)
            rows.extend(collect(folder, mode, args.size, args.quality, scenes))
            write(out / "samples.csv", rows)
    stats = []
    for scene in scenes:
        for mode in modes:
            samples = [r for r in rows if r["scene"] == scene and r["mode"] == mode]
            row = {k: round(median(s[k] for s in samples), 3) for k in METRICS}
            if mode == "sky":
                sky = row["p50"]
            delta = round(row["p50"] - sky, 3)
            print(f"{scene:14} {mode:7} {row['p50']:6.2f} ms  {delta:+5.2f} ms")
            stats.append(dict(scene=scene, mode=mode, render=args.size, quality=args.quality,
                              delta_ms=delta, nominal=all(s["nominal"] for s in samples), **row))
    write(out / "medians.csv", stats)


if __name__ == "__main__":
    main()
