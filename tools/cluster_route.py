"""Generate one repeatable offscreen camera sweep followed by the dense grid."""

import argparse
import math
from pathlib import Path


def scenario(mode, budget):
    print("""section water
windows off
set view street
set clouds off
set clock 4
set wind 0
set sun_elevation 38
set sun_azimuth 32
camera 180 5 26 -11.8 5.7 -110
until saltmarsh == 1 30
until house_lod == 0 30
set freeze 1
set cluster_gpu on
set cluster_audit off""")
    print("set cluster_lod", "off" if mode == "off" else "on")
    if mode == "ids":
        print("set cluster_visibility on")
    if budget:
        print("set cluster_memory_mib", budget)
    print("wait 1.0\nperf_begin moving")
    for step in range(160):
        t = step / 159
        yaw = 180 + 40 * math.sin(2 * math.pi * t)
        print(f"camera {yaw:.4f} {5+12*t:.4f} {26+45*t:.4f} {-11.8-40*t:.4f} 5.7 {-110-86*t:.4f}")
        print("wait 0.016")
    print("""perf_end
capture coast.png
camera 180 35 360 1150 4 -900
set saltmarsh_render hidden
set stress_count 100
set stress_rocks dense
wait 1.2
expect stress_span > 71
perf_begin grid
wait 3
perf_end
capture grid.png
set stress_count 0
wait 0.4
quit""")


def soak():
    """Repeat the branch scenario without captures in one macOS process, including warm-up."""
    source = Path(__file__).resolve().parents[1] / "scenarios" / "water_cluster_branches.txt"
    lines = source.read_text().splitlines()
    start = lines.index("mark page_splits")
    lap = lines[start:lines.index("set stress_count 0")]
    lap.remove("capture detail.png")
    print(*lines[:start], sep="\n")
    for step in range(1, 91):
        print(f"log lap_{step:02d}")
        print(*lap, sep="\n")
        print("""until page_pending == 0 15
wait 0.6
expect page_bytes == 0
expect gpu_resources > 0
expect memory_mb > 0
expect memory_cpu_mb > 0""")
        if step == 3:
            print("mark memory_mb\nmark memory_cpu_mb")
    print("""expect d_memory_cpu_mb < 128
expect d_memory_mb < 512
set stress_count 0
quit""")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("on", "off", "ids", "soak"))
    parser.add_argument("--mib", type=int, default=0, help="workspace cap, zero for engine default")
    args = parser.parse_args()
    if not 0 <= args.mib <= 512:
        parser.error("--mib must be in [0, 512]")
    if args.mode == "soak":
        if args.mib not in (0, 48):
            parser.error("the soak scenario uses the 48 MiB branch test")
        soak()
    else:
        scenario(args.mode, args.mib)
