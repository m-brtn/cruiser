"""Generate one repeatable offscreen camera sweep followed by the dense grid."""

import argparse
import math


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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("on", "off", "ids"))
    parser.add_argument("--mib", type=int, default=0, help="workspace cap, zero for engine default")
    args = parser.parse_args()
    if not 0 <= args.mib <= 512:
        parser.error("--mib must be in [0, 512]")
    scenario(args.mode, args.mib)
