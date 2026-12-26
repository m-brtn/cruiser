#include "PlaningTrim.h"

#include <iostream>

int main() {
    int failures = 0;
    auto check = [&](bool ok, const char* text) {
        if (!ok) {
            ++failures;
            std::cerr << "FAIL " << text << '\n';
        }
    };
    const auto trim = [](float speed, float support, float moment) {
        return demo::PlaningTrim::estimate(speed, support, 40000, 6, 2, .35f, moment);
    };
    const auto level = [](demo::PlaningTrim t) { return !t.lift && !t.drag && !t.arm; };
    check(level(trim(16, .54f, 0)), "A level or unloaded shaft keeps the hull curve");
    check(level(trim(0, .54f, 3000)), "No planing forces at rest");
    check(level(trim(-6, .54f, 3000)), "No planing astern");
    check(level(trim(16, 0, 3000)), "No planing in the air");
    const auto out = trim(16, .54f, 3000), in = trim(16, .54f, -3000);
    check(out.lift > 0 && in.lift < 0, "Shaft load changes support in either direction");
    check(out.arm < 0 && in.arm > 0, "Pressure opposes the change of pitch");
    check(trim(8, .25f, 3000).drag > 0, "Pressure costs speed at the hump");
    check(trim(22, .54f, 3000).drag < 0, "Less skin friction when running fast");
    check(trim(16, .54f, 1500).lift < out.lift, "A partly wet drive has less effect");
    for (int moment = -25000; moment <= 25000; moment += 50) {
        auto t = trim(16, .54f, float(moment));
        check(std::abs(t.lift) < 11000 && std::abs(t.drag) < 3000, "Bounded lift and drag");
        check(std::abs(t.arm * 40000) <= std::abs(moment), "No reversal of the shaft moment");
    }
    return failures != 0;
}
