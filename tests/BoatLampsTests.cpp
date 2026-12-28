#include "BoatLamps.h"

#include <glm/ext/matrix_transform.hpp>

#include <iostream>
#include <string_view>

namespace {
using namespace demo::boatlamps;

int failures = 0;
void check(bool ok, std::string_view what) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << '\n';
}
Switches at(Rig rig, Motion motion) {
    Switches lamps;
    // Twice, so that the threshold of the speed has settled.
    lamps.update(rig, motion);
    lamps.update(rig, motion);
    return lamps;
}
} // namespace

int main() {
    check(pool(170) == 1 && pool(200) == 1, "full deck light in a berth and on the close approach");
    check(pool(250) > pool(310) && pool(310) == .5f && pool(310) > pool(370), "deck lighting fades offshore");
    check(pool(420) == 0 && pool(4500) == 0, "distant glints need no deck lights");
    for (const Rig rig : {Rig::Motor, Rig::Sternlight, Rig::Sloop, Rig::Ketch}) {
        check(at(rig, {.lit = false, .manned = true}).on == 0, "nothing burns by day");
        const auto berth = at(rig, {.lit = true});
        check(!berth.burns(Side) && !berth.burns(Docking), "no side lamps and no docking lights at a berth");
        check(berth.burns(White) && berth.burns(Mast), "a white light at a berth");
        check(!berth.burns(MastAft) && !berth.burns(MastAhead), "the lamp on the mast shows all round at a berth");
        const auto slow = at(rig, {.lit = true, .manned = true, .speed = 1.f});
        check(slow.burns(Side) && slow.burns(Docking) && slow.burns(Underwater), "all circuits at manoeuvring speed");
        const auto fast = at(rig, {.lit = true, .manned = true, .speed = -8.f});
        check(fast.burns(Side) && !fast.burns(Docking) && !fast.burns(Underwater),
              "neither docking lights nor lamps under water at speed");
    }
    const Motion sailing{.lit = true, .manned = true, .motor = false, .speed = 4.f};
    check(at(Rig::Sloop, sailing).burns(MastAft), "the Sloop under sail shows her masthead lamp aft only");
    check(!at(Rig::Sloop, {.lit = true, .manned = true}).burns(MastAft), "and all round under power");
    check(!at(Rig::Ketch, sailing).burns(Mast), "the Tiki under sail has no masthead light");
    check(at(Rig::Ketch, sailing).burns(WhiteAft), "but a sternlight");
    check(at(Rig::Ketch, {.lit = true, .manned = true}).burns(MastAhead), "under power it shows ahead");

    const auto yacht = at(Rig::Yacht, {.lit = true, .manned = true, .speed = 6.f});
    check(yacht.burns(MastAhead) && yacht.burns(WhiteAft) && yacht.burns(Side), "the yacht under way");
    check(!yacht.burns(White), "without her anchor light");
    const auto anchored = at(Rig::Yacht, {.lit = true});
    check(anchored.burns(White) && !anchored.burns(MastAhead) && !anchored.burns(WhiteAft), "which burns alone at anchor");

    // The searchlight of the Squall has a switch of its own, by day too, and her displays follow the batteries.
    Switches bridge;
    bridge.search = bridge.power = true;
    bridge.update(Rig::Motor, {.manned = true, .speed = 20.f});
    check(bridge.on == Search, "the searchlight burns by day and at speed, and nothing else");
    check((unsigned(custom({}, bridge, 0).w + .5f) & Power) != 0, "the displays have power");
    bridge.search = bridge.power = false;
    bridge.update(Rig::Motor, {.lit = true, .manned = true, .speed = 20.f});
    check(!bridge.burns(Search) && bridge.burns(Side), "put out, it leaves the other lamps alone");
    check((unsigned(custom({}, bridge, 0).w + .5f) & Power) == 0, "no power, no displays");

    // The glare that stands for a lamp from afar keeps to her sector.
    const auto shows = [](const Switches& s, Circuit circuit, float bearing, float side = 0) {
        return sector(s, circuit, side).shows(bearing) > .5f;
    };
    const auto launch = at(Rig::Motor, {.lit = true, .manned = true});
    check(shows(launch, Side, -45, -1) && !shows(launch, Side, 45, -1) && !shows(launch, Side, -130, -1), "red to port");
    check(shows(launch, Side, 45, 1) && !shows(launch, Side, -45, 1) && !shows(launch, Side, 130, 1), "green to starboard");
    check(shows(launch, Side, 0, -1) && shows(launch, Side, 0, 1), "both from right ahead");
    for (const float bearing : {-180.f, -90.f, 0.f, 90.f, 180.f}) {
        const bool astern = std::abs(bearing) > 112.5f;
        const auto running = cruiserWhite(launch);
        check(shows(running, Mast, bearing) == !astern, "Sport Cruiser shows the upper white forward");
        check(shows(running, White, bearing) == astern, "Sport Cruiser shows the low white aft");
        const auto fast = cruiserWhite(at(Rig::Motor, {.lit = true}));
        check(shows(fast, Mast, bearing) && !shows(fast, White, bearing), "only her upper white when made fast");
        check(!cruiserWhite(at(Rig::Motor, {})).on, "both fittings dark by day");
        check(shows(launch, White, bearing), "the white light of a launch all round");
        check(shows(at(Rig::Sloop, sailing), Mast, bearing) == astern, "the Sloop's under sail aft");
        check(shows(at(Rig::Ketch, {.lit = true, .manned = true}), Mast, bearing) == !astern, "the Tiki's masthead ahead");
        check(shows(at(Rig::Ketch, sailing), White, bearing) == astern, "her sternlight");
        check(!shows(at(Rig::Motor, {}), White, bearing), "nothing by day");
    }

    // A wave does not switch the docking lights.
    Switches lamps;
    lamps.update(Rig::Motor, {.lit = true, .manned = true, .speed = 2.6f});
    check(lamps.burns(Docking), "on until 2.9 m/s");
    lamps.update(Rig::Motor, {.lit = true, .manned = true, .speed = 3.f});
    lamps.update(Rig::Motor, {.lit = true, .manned = true, .speed = 2.6f});
    check(!lamps.burns(Docking), "off until 2.3 m/s");

    // The heading from the yaw and from the matrix agree: the bow is -Z.
    for (const float yaw : {.1f, 1.4f, 3.f, 4.5f, 6.2f}) {
        const auto hull = glm::rotate(glm::mat4(1), yaw, glm::vec3(0, 1, 0));
        check(std::abs(turn(hull) - turn(yaw)) < 1e-4f, "the heading");
    }

    // The harbour boats read the switches back exactly, with the registration in the fraction.
    for (const float turns : {0.f, .37f, .9999f}) {
        const auto manned = at(Rig::Motor, {.lit = true, .manned = true});
        const float mode = harbour(manned, turns);
        const unsigned packed = unsigned(mode) >> 1;
        check((packed & 7u) == 7u && (packed >> 3) == unsigned(turns * 256.f), "the packed switches");
        // Anglers 883 to 885 use the same fractional field on the hard and afloat.
        for (const int number : {875, 876, 877, 883, 884, 885})
            for (float light : {-1.f, 0.f, mode}) {
                const float w = light + (number - 860) / 32.f;
                const auto code = std::round(32.f * (w - std::floor(w)));
                check(std::floor(w + 1.f / 64.f) == light && code == number - 860, "the light and the registration");
            }
    }
    return failures;
}
