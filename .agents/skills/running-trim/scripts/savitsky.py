"""Running angle of a planing hull in calm water after Savitsky (1964), to choose a row of RunningTrim.

    python3 savitsky.py MASS_KG CHINE_BEAM_M DEADRISE_DEG LCG_FROM_TRANSOM_M LENGTH_M [KNOTS ...]
    python3 savitsky.py 1410 1.95 18 1.98 5.35

LENGTH is the waterline at rest. Bare prismatic hull: no trim of the engines, no air drag, no steps or strakes. The
method holds from a beam Froude number of about 0.6 and from 2 to 15 degrees. Outside that a row is marked.
"""
import math
import sys


def bisect(high, too_low):
    low = 0.0
    for _ in range(80):
        middle = (low + high) / 2
        if too_low(middle):
            low = middle
        else:
            high = middle
    return high


def running(mass, beam, deadrise, lcg, length, speed):
    froude = speed / math.sqrt(9.81 * beam)
    lift = mass * 9.81 / (0.5 * 1025 * speed**2 * beam**2)
    flat = bisect(lift + 5, lambda c: c - 0.0065 * deadrise * c**0.6 < lift)

    def centre(wet):  # of pressure, ahead of the transom
        return wet * beam * (0.75 - 1 / (5.21 * (froude / wet) ** 2 + 2.39)) if wet else 0.0

    longest = 1.3 * length / beam
    wet = bisect(longest, lambda w: centre(w) < lcg)
    angle = (flat / (0.0120 * wet**0.5 + 0.0055 * wet**2.5 / froude**2)) ** (1 / 1.1)
    holds = froude >= 0.6 and wet <= min(4, 0.999 * longest) and 2 <= angle <= 15
    return froude, wet * beam, angle, holds


def main():
    values = [float(a) for a in sys.argv[1:]]
    if len(values) < 5:
        sys.exit(__doc__)
    print("   kn  beam Froude  wet length m  bow deg")
    for knots in values[5:] or (8, 10, 12, 14, 16, 18, 20, 25, 30, 35, 40, 50, 60):
        froude, wet, angle, holds = running(*values[:5], knots / 1.94384)
        print(f"{knots:5.0f}  {froude:11.2f}  {wet:12.2f}  {angle:7.1f}{'' if holds else '  outside the method'}")


if __name__ == "__main__":
    main()
