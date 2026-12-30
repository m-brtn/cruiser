"""Measure offscreen Metal costs for two Cruiser builds. No display, settings or save data required."""

import argparse
import csv
import json
from math import log10
from pathlib import Path
import re
from statistics import median
import subprocess

SCRIPTS = Path(__file__).resolve().parents[1] / "scenarios" / "bench"
ROUTES = ("quay", "coast", "underway", "fleet")
BAY_ROUTES = ("yard", "approach", "gulls")
METRICS = ("p50", "p95", "p99", "cpu_p50", "cpu_p99", "gpu_game", "gpu_shadows", "gpu_water",
           "prepass", "gather", "probes", "sun_triangles", "peak_MiB", "bay_ms", "draws", "shadow_draws", "lights",
           "ray_instances", "ray_MiB", "texture_MiB")
QUALITY = {"standard": (2, 2048), "high": (3, 4096)}
MODES = ("sky", "screen", "hybrid")


def select_indirect(text, mode):
    # Keep the independent shore benchmark on the original renderer settings.
    if mode is None or "set helm 1" not in text.splitlines():
        return text
    header = text.splitlines(keepends=True)
    start = next(i for i, line in enumerate(header) if line.startswith(("wait ", "until ")))
    if mode == "sky":
        settings = "set indirect sky"
    else:
        # Share the exact light volume used by the single-build sweep.
        source = (SCRIPTS / "indirect.txt").read_text()
        settings = source[source.index("set indirect_range "):source.index("set indirect sky")] + f"set indirect {mode}"
    header.insert(start, settings + "\n")
    return "".join(header)


def check_indirect(path, scene, timing, mode):
    flags = [f"indirect={mode}"]
    if mode in ("screen", "hybrid"):
        flags.extend(["screen_indirect=1", "bounce_radius=2.20"])
    if mode == "hybrid":
        flags.extend(["probe_spacing=0.55", "probe_updates=4", "probe_cascades=1",
                      "probe_classification=1", "probe_relocation=1"])
    for flag in flags:
        if flag not in timing.split():
            raise ValueError(f"{scene} expected {flag} in {path}. Check hardware support.")


def run(exe, folder, scenario, size, quality, fixed=False, indirect=None):
    folder.mkdir(parents=True, exist_ok=False)
    text = select_indirect(scenario.read_text(), indirect)
    if quality == "standard":
        text = text.replace("set quality high", "set quality medium").replace(
            "set shadow_size 4096", "set shadow_size 2048")
    if fixed:
        # Performance regions advance at wall time, so later positions depend on throughput.
        # Replace them with their full, fixed-clock duration before checking the images.
        text = re.sub(r"^perf_(?:begin \w+|end)\n", "", text, flags=re.M)
    isles = scenario.stem in BAY_ROUTES
    scenario = folder / ("fixed.txt" if fixed else "route.txt")
    scenario.write_text(text)
    cmd = ["/usr/bin/time", "-lp", exe, "--offscreen", "--gpu-backend", "metal", "--window", size,
           "--no-audio", "--no-settings", "--user-dir", folder, "--script", scenario]
    if isles:
        cmd.append("--isles")
    print(folder.name, flush=True)
    with (folder / "log").open("w") as log:
        subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True)


def number(text, regex):
    match = re.search(regex, text)
    if not match:
        raise ValueError(f"Missing metric {regex!r} in {text[:80]}")
    return float(match[1])


def samples(log, route, size, quality, requested=None):
    text = log.read_text()
    if "FAIL line" in text or "0 failed" not in text:
        raise ValueError(f"Incomplete or failed run in {log}")
    peak = number(text, r"(\d+)\s+peak memory footprint") / 2**20
    section = "isles" if route in BAY_ROUTES else "water"
    ready = number(text, rf"section {section} ready in ([\d.]+) ms")
    script = log.with_name("route.txt")
    if not script.exists():
        script = SCRIPTS / f"{route}.txt"
    source = script.read_text()
    scenes = re.findall(r"^perf_begin (\w+)$", source, re.M)
    # Each fixed eye records its resident textures just before capture. Keep
    # streaming out of those timings and measure it separately under power.
    textures = re.findall(r"texture_mib > 0 \(actual ([\d.]+)\)", text)
    if "expect texture_mib > 0" in source and len(textures) != len(scenes):
        raise ValueError(f"Expected a resident texture reading for each scene in {log}")
    for i, name in enumerate(scenes):
        prefix = f" perf: {name}: "
        lines = [line.split(prefix)[1] for line in text.splitlines() if prefix in line]
        timing = next(line for line in lines if "frame ms avg" in line)
        water, shadows = QUALITY[quality]
        for expected in [f"render={size}", f"shadow_size={shadows}", f"water={water}", "aa=TAA"]:
            if expected not in timing.split():
                raise ValueError(f"{name} expected {expected} in {log}")
        gpu = next(line for line in lines if "GPU busy ms" in line).split(";")[0]
        passes = dict(re.findall(r"(\w+) ([\d.]+)\b", gpu))
        mode = next((f.split("=", 1)[1] for f in timing.split() if f.startswith("indirect=")), "unknown")
        if requested and route not in ("coast", *BAY_ROUTES):
            check_indirect(log, name, timing, requested)
        if "thermal nominal;" not in timing:
            print(f"Warning, check thermal status for {name} in {log}")
        # Older reference builds can lack individual counters. Leave those
        # cells empty rather than reporting a zero cost on that build.
        counters = {k: float(v) for k, v in re.findall(r"\b(\w+)=(\d+(?:\.\d+)?)\b", timing)}
        yield dict(scene=name, render=size, water=water, shadow_size=shadows, indirect=mode,
                   frames=int(number(timing, r"(\d+) frames;")),
                   p50=number(timing, r"frame ms avg .*?p50 ([\d.]+)"),
                   p95=number(timing, r"frame ms avg .*?p95 ([\d.]+)"),
                   p99=number(timing, r"frame ms avg .*?p99 ([\d.]+)"),
                   cpu_p50=number(timing, r"cpu ms avg .*?p50 ([\d.]+)"),
                   cpu_p99=number(timing, r"cpu ms avg .*?p99 ([\d.]+)"),
                   draws=counters.get("draws"), shadow_draws=counters.get("shadow_draws"), lights=counters.get("lights"),
                   ray_instances=counters.get("ray_instances"), ray_MiB=counters.get("ray_mb"),
                   texture_MiB=float(textures[i]) if textures else None,
                   gpu_game=number(gpu, r"\bgame ([\d.]+)"),
                   gpu_shadows=number(gpu, r"\bshadows ([\d.]+)"),
                   gpu_water=number(gpu, r"\bwater ([\d.]+)"),
                   prepass=float(passes.get("prepass", 0)), gather=float(passes.get("gather", 0)),
                   probes=float(passes.get("probes", 0)),
                   sun_triangles=int(number(timing, r"sun_triangles=(\d+)")),
                   peak_MiB=round(peak, 2), bay_ms=ready, thermal=timing.split("thermal ")[1].split(";")[0])


def write(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)


def report(out, rounds, size, quality, routes, modes):
    rows = []
    for i in range(rounds):
        for label in ("before", "after"):
            for route in routes:
                log = out / f"{label}_{i + 1}_{route}" / "log"
                rows.extend(dict(build=label, run=i + 1, route=route, **s)
                            for s in samples(log, route, size, quality, modes[label]))
    write(out / "samples.csv", rows)
    pairs = []
    print("Scene        frame p50 (ms)      change    p95 before/after")
    for name in dict.fromkeys(r["scene"] for r in rows):
        pair = dict(scene=name, route=next(r["route"] for r in rows if r["scene"] == name))
        for label in ("before", "after"):
            runs = [r for r in rows if r["scene"] == name and r["build"] == label]
            if len({r["indirect"] for r in runs}) != 1:
                raise ValueError(f"Inconsistent lighting for {label} {name} across runs")
            pair[f"{label}_indirect"] = runs[0]["indirect"]
            for metric in METRICS:
                values = [r[metric] for r in runs]
                pair[f"{label}_{metric}"] = median(values) if None not in values else None
        a, b = pair["before_p50"], pair["after_p50"]
        pair["change_percent"] = round(100 * (b / a - 1), 2)
        print(f'{name:10} {a:7.2f} {b:8.2f} {pair["change_percent"]:+9.1f}% '
              f'{pair["before_p95"]:9.2f} {pair["after_p95"]:7.2f}')
        pairs.append(pair)
    write(out / "medians.csv", pairs)
    return pairs


def check_images(out, routes):
    from PIL import Image, ImageChops
    rows = []
    for route in routes:
        script = out / f"before_1_{route}" / "route.txt"
        source = (script if script.exists() else SCRIPTS / f"{route}.txt").read_text()
        for name, scene in re.findall(r"^capture (\S+)\nperf_begin (\w+)$", source, re.M):
            images = [Image.open(out / f"{label}_fixed_{route}" / name).convert("RGB")
                      for label in ("before", "after")]
            if images[0].size != images[1].size:
                raise ValueError(f"Resolution mismatch for {name}")
            delta = ImageChops.difference(*images)
            hist = delta.histogram()
            count = sum(hist)
            mse = sum(n * (i % 256)**2 for i, n in enumerate(hist)) / count
            psnr = round(10 * log10(255**2 / mse), 2) if mse else "identical"
            rows.append(dict(scene=scene, file=name, psnr_dB=psnr, max_error=max(b for a, b in delta.getextrema()),
                             rgb_over_5_percent=round(100 * sum(n for i, n in enumerate(hist)
                                                               if i % 256 > 5) / count, 4)))
            print(name, psnr)
    write(out / "frames.csv", rows)
    return rows


def viewer(out, rounds, pairs, frames, quality):
    """Keep the original captures accessible in a local, self-contained comparison directory."""
    images = {f["scene"]: f for f in frames}
    scenes = [dict(p, **images[p["scene"]]) for p in pairs]
    log = (out / f"after_1_{pairs[0]['route']}" / "log").read_text()
    device = re.search(r"gpu: backend metal, driver [^,]+, device '([^']+)'", log)
    data = dict(device=device[1] if device else "Metal", rounds=rounds, scenes=scenes,
                quality=quality.capitalize(), shadows=QUALITY[quality][1])
    template = Path(__file__).with_name("fleet_report.html").read_text()
    (out / "index.html").write_text(template.replace("/*FLEET_DATA*/", json.dumps(data).replace("<", "\\u003c")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--before", type=Path)
    parser.add_argument("--after", type=Path)
    for label in ("before", "after"):
        parser.add_argument(f"--{label}-indirect", choices=MODES,
                            help=f"Set and verify light mode on {label} helm routes. Omit for older builds.")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--size", default="1440x810")
    parser.add_argument("--quality", choices=QUALITY, default="high")
    parser.add_argument("--rounds", type=int, default=2)
    parser.add_argument("--frames", action="store_true", help="Also compare matched fixed-clock frames with Pillow")
    parser.add_argument("--summarize", action="store_true", help="Read existing logs only")
    parser.add_argument("--routes", nargs="+", choices=(*ROUTES, "bridge", *BAY_ROUTES), default=ROUTES,
                        help="Yard, approach and gulls need the great bay. Bridge requires live helms and matching views in both builds.")
    args = parser.parse_args()
    modes = dict(before=args.before_indirect, after=args.after_indirect)
    if len(set(args.routes)) != len(args.routes):
        parser.error("Choose each route once")
    if args.rounds < 2 or args.rounds % 2:
        parser.error("Use an even number of rounds for a balanced comparison")
    out = args.out.resolve()
    if not args.summarize:
        if not (args.before and args.after):
            parser.error("Supply both executables")
        if args.frames:
            from importlib.util import find_spec
            if find_spec("PIL") is None:
                parser.error("--frames requires Pillow")
        pair = (("before", args.before.resolve()), ("after", args.after.resolve()))
        for i in range(args.rounds):
            for label, exe in (reversed(pair) if i % 2 else pair):
                for route in args.routes:
                    run(exe, out / f"{label}_{i + 1}_{route}", SCRIPTS / f"{route}.txt",
                        args.size, args.quality, indirect=modes[label])
        if args.frames:
            for label, exe in pair:
                for route in args.routes:
                    run(exe, out / f"{label}_fixed_{route}", SCRIPTS / f"{route}.txt",
                        args.size, args.quality, fixed=True, indirect=modes[label])
    pairs = report(out, args.rounds, args.size, args.quality, args.routes, modes)
    if args.frames:
        viewer(out, args.rounds, pairs, check_images(out, args.routes), args.quality)


if __name__ == "__main__":
    main()
