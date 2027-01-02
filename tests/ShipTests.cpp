// The large ships without the game: how they are read, how they float, who takes which berth and how the lines run.
#include "ShipBerths.h"
#include "ShipDisplay.h"
#include "ShipLines.h"
#include "ShipMotion.h"
#include "ShipPlan.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <tuple>

using namespace demo::bay;
using Use = ShipPlan::Use;
using Side = ShipPlan::Side;

namespace {
int failures = 0;

void check(bool good, const std::string& what, double value = 0) {
    if (good) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s (%.3f)\n", what.c_str(), value);
}

std::string read(const char* path) {
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}

void bridgeControls(const ShipPlan& plan) {
    using Way = ShipPlan::Joint::Way;
    for (const auto& h : plan.hulls) {
        if (h.kind != "liner") continue;
        int n = 0, wheels = 0;
        int ends[2]{};
        for (const auto& j : h.joints) {
            if (j.way != Way::Control) continue;
            const auto& c = j.control;
            check(c.valid(), "valid travel on the control");
            if (c.thruster()) {
                const bool bow = c.input == ShipControl::Input::Bow;
                const float hard = bow ? 30.f : -30.f;
                ++ends[bow ? 0 : 1];
                check(c.limit == 30.f && c.full == 16.f && c.clutch == 0.f && c.rate == 65.f, "thruster lever limits");
                check(c.order(c.transverse(20.f, 0.f)) == hard && c.order(c.transverse(-16.f, 1.f)) == -hard, "collective has both stops");
                check(c.order(c.transverse(8.f, 2.f)) == .5f * hard && c.order(c.transverse(8.f, -4.f)) == .25f * hard,
                      "tunnel thrust falls with way on, ahead and astern");
                check(c.transverse(8.f, 6.f) == 0 && c.transverse(-20.f, -16.f) == 0, "parked at speed");
                for (float tick : {1.f/30, 1.f/60, 1.f/120}) {
                    float grip = -hard;
                    for (int k = 0; k < int(1.f/tick); ++k) {
                        const float next = c.advance(grip, c.transverse(16.f, 0.f), tick);
                        check((next-grip)*hard>=0 && std::abs(next-grip)<=c.rate*tick+.00001f, "a thruster grip follows the linkage");
                        grip = next;
                    }
                    check(grip == hard && c.advance(grip, 0.f, 0.f) == hard, "a pitch reversal reaches the other stop");
                }
                continue;
            }
            if (c.rudder >= 0) {
                ++wheels;
                check(c.rudder == h.display.rudder, "the LCD and wheel use the same rudder");
                const float rate = h.joints[std::size_t(c.rudder)].helmRate;
                check(rate == 2.3f, "the steering gear has its own travel rate", rate);
                if (rate <= 0) continue;
                check(c.order(-40) == -150.f && c.order(50.f) == 150.f, "the steering unit has two stops");
                check(std::abs(j.axis.z + .86163f) < .00001f && std::abs(j.axis.y + .50754f) < .00001f, "a starboard order turns the wheel clockwise");
                for (float tick : {1.f/30, 1.f/60, 1.f/120}) {
                    float rudder = -35.f, rim = c.order(rudder);
                    while (rudder < 35.f) {
                        rudder = std::min(35.f, rudder + rate*tick);
                        rim = c.advance(rim, rudder, tick);
                        check(std::abs(rim / 3.75f - rudder) < .0001f, "illuminated scale agrees with the joint");
                    }
                }
                continue;
            }
            ++n;
            check(c.order(0) == 0 && c.order(.01f) > 20.f, "the telegraph engages at the first detent");
            check(c.order(-6.f) == -34.5f && c.order(24.f) == 78.f && c.order(-50.f) == -78.f, "both directions and hard stops");
            for (float tick : {1.f/30, 1.f/60, 1.f/120}) {
                float a = -78.f;
                for (int k = 0; k < int(1.6f/tick); ++k) {
                    const float b = c.advance(a, 24.f, tick);
                    check(b >= a && b <= 78.f && b-a <= c.rate*tick+.00001f, "a reversal follows the rate of the grip");
                    a = b;
                }
                check(a == 78.f && c.advance(a, 0, 0) == a, "a lever reaches its stop and pauses");
            }
        }
        check(ends[0] == 3 && ends[1] == 3, "one stick per end on the bridge and at both wings");
        check(!h.display.meters.empty() && h.display.bow >= 0 && h.display.stern >= 0, "pitch indicators connected");
        check(wheels == 1, "one steering wheel on the centre line", wheels);
        check(n == 3, "one pair of power handles at the main console and one on each wing", n);
    }
    const auto text = read(ASSETS "/ships/ships.txt");
    const std::string meters = "meters ship-liner-thrust-meters bow-main stern-main";
    const auto at = text.find(meters);
    check(at != std::string::npos, "installed panel");
    if (at != std::string::npos)
        for (const char* row : {"meters unknown bow-main stern-main", "meters ship-liner-watch bow-main stern-main",
                                "meters ship-liner-thrust-meters stern-main bow-main", "meters ship-liner-thrust-meters - stern-main",
                                "meters ship-liner-thrust-meters bow-main power-main", "meters ship-liner-thrust-meters bow-main"}) {
            auto broken = text;
            broken.replace(at, meters.size(), row);
            check(!ShipPlan::parse(broken), "bad pitch indicator rejected");
        }
    const std::string drive = "78 20 24 115 64 -";
    auto where = text.find(drive);
    check(where != std::string::npos, "installed telegraph drive");
    if (where != std::string::npos)
        for (const char* row : {"78 80 24 115 64 -", "0 0 24 115 64 -", "78 0 0 115 64 -", "78 0 24 0 64 -",
                                "78 20 24 115 0 -", "78 0 24 115 64 scanner-1", "78 0 24 115 64 absent"}) {
            auto broken = text;
            broken.replace(where, drive.size(), row);
            check(!ShipPlan::parse(broken), "bad bridge drive rejected");
        }
    auto rate = text.find("joint rudder-starboard - helm ");
    if (rate != std::string::npos) rate = text.find(" 2.3\n", rate);
    check(rate != std::string::npos, "installed steering rate");
    if (rate != std::string::npos)
        for (const char* value : {"0", "-2", "none", "2.3 second"}) {
            auto broken = text;
            broken.replace(rate + 1, 3, value);
            check(!ShipPlan::parse(broken), "bad steering rate rejected");
        }
}

void repeaters() {
    ShipDisplay r;
    r.contact({1, 0}, {0, -1});
    auto data = r.pack();
    check(int(data.x) % 2048 == 0 && int(data.y) % 262144 == 0, "a set in standby has neither trace nor target");
    r.live = true;
    const auto range = ShipDisplay::range;
    r.contact({0, -1.01f * range}, {0, -1});
    check(int(r.pack().y) % 262144 == 0, "a ship outside the last ring is not pinned to its edge");
    r.contact({range, 0}, {0, -1});
    check(int(r.pack().y) % 262144 == 511 + 256 * 512, "starboard plots on the right, even at full range");
    r.contact({0, -range * .75f}, {0, -1});
    r.contact({-.25f * range, 0}, {0, -1});
    r.contact({-.9f * range, 0}, {0, -1});
    for (int k = -120; k <= 120; ++k) {
        r.rudder = k / 3.f;
        r.rpm = 1.25f * k;
        r.bearing = k * 5.85f;
        data = r.pack();
        check(data.z < 0 && glm::all(glm::lessThan(glm::abs(data), glm::vec3(4194304))), "no glare card, at most 22 bits");
        const int x = int(data.x), y = int(data.y), z = int(-data.z);
        check((y % 262144) == 192 + 256 * 512 && (z % 262144) == 256 + 65 * 512, "the nearest two ship positions survive every helm angle");
        check((y >> 18) + 16 * (z >> 18) == k + 120, "rudder order across the full scale");
        check(std::abs(((x >> 11) - 450) / 3.f - r.rpm) <= .167f, "shaft speed on the astern and ahead scales");
        const auto angle = ((x % 2048) - 1) * (360.f / 2047.f);
        check(angle >= 0 && std::abs(std::remainder(angle - r.bearing, 360.f)) < .089f, "the leading edge follows the antenna through north");
    }
    r = {.live = true};
    r.contact({.5f * range, 0}, {1, 0});
    check(int(r.pack().y) % 262144 == 256 + 128 * 512, "the same ship moves to the top when the bow comes round");
}

// ---- the installed ships
ShipPlan plan() {
    const auto text = read(ASSETS "/ships/ships.txt");
    auto ships = ShipPlan::parse(text);
    check(bool(ships), "the installed ships can be read" + (ships ? "" : ": " + ships.error()));
    if (!ships) return {};
    const auto polished = ShipPlan::parse("relief 0.25 Test / Plating\n" + text);
    check(polished && polished->relief.size() == ships->relief.size() + 1 && polished->relief.at("Test / Plating") == .25f, "a finish has the relief of its maker");
    check(!ShipPlan::parse("relief 0 Test / Plating\n" + text), "a relief of nothing is a fault");
    // A cabin field moves with the hull. A repeated chair, moving joint or unrelated lamp circuit
    // cannot identify the one fixed frame in which the artist baked the light.
    const std::string watch = "daylight bridge ship-liner-watch";
    auto where = text.find(watch);
    if (where != std::string::npos) {
        for (const auto* invalid : {"daylight bridge", "daylight deck ship-liner-watch", "daylight bridge absent",
                                    "daylight bridge ship-liner-dining", "daylight bridge ship-liner-skylight-1",
                                    "daylight saloon ship-liner-pantry", "daylight", "sky"}) {
            auto broken = text;
            broken.replace(where, watch.size(), invalid);
            check(!ShipPlan::parse(broken), std::string("reject a misplaced room field with ") + invalid);
        }
    }
    const auto panel = text.find("display ship-liner-watch ");
    check(panel != std::string::npos, "a live display on the bridge");
    if (panel != std::string::npos) {
        const auto row = text.substr(panel, text.find('\n', panel) - panel);
        for (const auto& invalid : std::array<std::string, 7>{
                 "display ship-liner-watch - 0 propeller-port rudder-port",
                 "display ship-liner-watch scanner-1 0 rudder-port propeller-port",
                 "display ship-liner-pantry scanner-1 0 propeller-port rudder-port",
                 "display ship-liner-watch scanner-1 none propeller-port rudder-port",
                 "display absent scanner-1 0 propeller-port rudder-port",
                 "display ship-liner-watch scanner-1 0 propeller-port absent", row + "\n" + row}) {
            auto broken = text;
            broken.replace(panel, row.size(), invalid);
            check(!ShipPlan::parse(broken), "bad bridge instruments rejected");
        }
    }
    std::set<std::string> names;
    for (const auto& ship : ships->ships) {
        const auto& hull = ships->hullOf(ship);
        names.insert(ship.name);
        for (const auto& lead : hull.leads) {
            check(std::abs(lead.at.x) < .5f * hull.beam + .3f && std::abs(lead.at.z) < .5f * hull.length + .3f && lead.at.y > 0 && lead.at.y < hull.top,
                  ship.id + ": a fairlead lies on her", lead.at.z);
            const bool sides = lead.side == Side::Port ? lead.at.x < 0 && lead.out.x <= 0 : lead.side != Side::Starboard || (lead.at.x > 0 && lead.out.x >= 0);
            check(sides, ship.id + ": a fairlead looks out of its own side", lead.at.x);
        }
        for (const auto side : {Side::Port, Side::Starboard})
            check(std::ranges::count(hull.leads, side, &ShipPlan::Lead::side) >= 2, ship.id + ": she can lie with either side");
        for (const auto& lamp : hull.lamps)
            check(!demo::shiplamps::marks(lamp.circuit) || lamp.arc > 0, ship.id + ": a running light has a sector", lamp.arc);
        if (hull.kind == "liner") {
            using namespace demo::shiplamps;
            check(hull.display.model == "ship-liner-watch" && std::abs(hull.display.bearing + 109.806f) < .001f,
                  "the X-band set reads from the mounted face");
            for (const auto& j : hull.joints)
                if (j.way == ShipPlan::Joint::Way::Shaft && hull.display.shaft >= 0)
                    check(j.spin == hull.joints[std::size_t(hull.display.shaft)].spin, "the two shafts use one commanded speed");
            check(hull.rooms.size() == 4, ship.id + ": the lounge, watch floor, pantry and pool bar have independent light fields");
            std::set<std::string> maps;
            for (const auto& r : hull.rooms) {
                check(r.daylight && !r.twin && r.low.x < 0 && r.high.x > 0 && maps.insert(r.field).second, "distinct daylight on both sides of each room");
                const bool onWatch = r.model == "ship-liner-watch";
                check(r.circuit == (onWatch ? Bridge : Saloon), "room follows its own switch");
                int n = 0;
                for (const auto& l : hull.lamps)
                    if (l.circuit == r.circuit && l.throws() && glm::all(glm::greaterThanEqual(l.at, r.low)) && glm::all(glm::lessThanEqual(l.at, r.high))) ++n;
                check(n == (r.model.empty() ? 77 : r.model == "ship-liner-pool-bar" ? 38 : 5), "the room has only its own lamps", n);
            }
            int tables = 0, beds = 0, slings = 0, towels = 0;
            for (const auto& fixture : hull.parts) {
                const auto n = int(fixture.places.size());
                if (fixture.model == "ship-liner-dining") tables += n;
                if (fixture.model.starts_with("ship-liner-frame-")) beds += n;
                const bool cloth = fixture.model.starts_with("ship-liner-sling-");
                const bool towel = fixture.model.starts_with("ship-liner-baltic-") || fixture.model.starts_with("ship-liner-lagoon-");
                if (!cloth && !towel) continue;
                if (cloth) slings += n;
                if (towel) towels += n;
                check((fixture.tint == glm::vec3(1)) == towel, "only the seat cloth takes the tint");
                const auto frame = std::ranges::find(hull.parts, "ship-liner-frame-" + fixture.model.substr(fixture.model.rfind('-') + 1), &ShipPlan::Part::model);
                if (frame == hull.parts.end()) {
                    check(false, ship.id + ": cloth without a sun bed");
                    continue;
                }
                check(fixture.levels == frame->levels && fixture.reach == frame->reach && fixture.low == frame->low && fixture.high == frame->high,
                      "the cloth and frame change detail together");
                for (const auto& p : fixture.places)
                    check(std::ranges::count_if(frame->places, [&](const auto& q) { return p.pose() == q.pose(); }) == 1, "each piece has exactly one support");
            }
            check(tables == 60 && beds == 244 && slings == beds && towels == 26, ship.id + ": all the chairs, sun beds and linen are aboard");
            // The cabin layouts give every balcony two angled seats and its own table.
            std::set<std::tuple<int, int, int, int>> cabinPlaces;
            std::set<std::string> balconyModels;
            int open = 0, recessed = 0;
            for (const auto& fixture : hull.parts) {
                if (!fixture.model.starts_with("ship-liner-balcony-")) continue;
                const bool table = fixture.model.starts_with("ship-liner-balcony-table-");
                const auto cuts = table ? std::array<float, 3>{7, 17, 38} : std::array<float, 3>{6, 14, 39};
                check(fixture.levels == cuts && fixture.reach == 139 && fixture.joint == -1 && fixture.tint == glm::vec3(1),
                      "each balcony fitting takes its own unscaled catalogue levels");
                check(balconyModels.insert(fixture.model).second && !fixture.places.empty(), "one shared model for each setting");
                for (const auto& p : fixture.places) {
                    const int deck = int(std::round((p.at.y - 18.67f) / 2.7f)), side = p.at.x < 0 ? -1 : 1;
                    const int room = int(std::round((p.at.z + 89.9f) / 2.7f));
                    const float offset = p.at.z - (2.7f * room - 89.9f);
                    check(deck >= 0 && deck < 4 && std::abs(p.at.y - (18.67f + 2.7f * deck)) < .0001f &&
                              room >= 0 && room < 72 && std::abs(p.at.x) < 16 && p.pitch == 0,
                          "the feet stand on the drain tile");
                    if (table) {
                        check((deck == 1) == fixture.model.ends_with("-slatted") && std::abs(offset) < .0001f && p.yaw == 0,
                              "a low slatted table stands on B and a pierced one in each recess");
                        (deck == 1 ? open : recessed)++;
                    } else {
                        const auto front = glm::vec3(p.pose()[2]);
                        check(front.x * side > .6f && front.z * offset < -.32f && std::abs(std::abs(offset) - .71f) < .02f,
                              "both seats face the table and the sea");
                        check(deck == 1 || !fixture.model.ends_with("-33"), "full recline requires the deeper deck");
                    }
                    check(cabinPlaces.emplace(deck, side, room, table ? 0 : (offset > 0 ? 1 : -1)).second, "a fitting has one place");
                }
            }
            check(balconyModels.size() == 6 && cabinPlaces.size() == 1278 && open == 140 && recessed == 286,
                  ship.id + " carries 852 chairs and 426 tables");
            for (auto [deck, side, room, end] : cabinPlaces)
                check(cabinPlaces.contains({deck, side, room, 0}), "each chair shares a balcony with a table");
            // Each socket sits on a shelf, above a different waterline. Local -z is the dry end of a flight.
            std::set<std::tuple<int, int>> sockets;
            for (const auto& fixture : hull.parts) {
                if (!fixture.model.starts_with("ship-liner-pool-ladder-")) continue;
                const bool deep = fixture.model == "ship-liner-pool-ladder-8";
                check(deep || fixture.model == "ship-liner-pool-ladder-5", "use the two workshop ladder sizes");
                check(fixture.levels == std::array<float, 3>{5, 16, 42} && fixture.reach == 135 && fixture.joint == -1 &&
                          fixture.tint == glm::vec3(1), "each pool uses the four supplied levels");
                for (const auto& p : fixture.places) {
                    const int side = p.at.x < 0 ? -1 : 1;
                    const float station = p.at.z + 135;
                    const int cm = int(std::round(station * 100));
                    const bool terrace = cm > 20000;
                    const float wall = terrace ? 2.13f : deep ? 3.08f : 2.85f;
                    const float shelf = terrace ? 16.332f : deep ? 27.038f : 26.941f;
                    check(p.pitch == 0 && std::abs(std::sin(p.yaw) + side) < .00001f && std::abs(std::cos(p.yaw)) < .00001f &&
                              std::abs(p.at.x - side * wall) < .0001f && std::abs(p.at.y - shelf) < .0001f,
                          "the tread faces the water and the plugs bear on the wall");
                    check(sockets.emplace(side, cm).second && std::abs(float(cm) / 100 - station) < .0001f,
                          "one ladder at each measured station");
                    check(deep ? cm == (side > 0 ? 15533 : 15645) : terrace ? cm == (side > 0 ? 25823 : 26376) : cm == 11332 || cm == 11754,
                          "only the deep indoor pool has eight steps");
                }
            }
            check(sockets.size() == 8, ship.id + " carries eight pool ladders");

            // The local upward axis runs from a pipe into the water on both types of fitting.
            std::set<std::tuple<int, int>> returns, drains;
            for (const auto& fixture : hull.parts) {
                const bool wall = fixture.model == "ship-liner-pool-return";
                if (!wall && fixture.model != "ship-liner-pool-outlet") continue;
                check(fixture.levels == std::array<float, 3>{2.8f, 7.5f, 17} && fixture.reach == 65 && fixture.joint == -1,
                      "underwater fittings use the four catalog levels");
                for (const auto& p : fixture.places) {
                    const float side = p.at.x < 0 ? -1.f : 1.f;
                    const float station = p.at.z + 135;
                    const bool terrace = station > 200, pavilion = !terrace && station > 140;
                    const float x = terrace ? 2.13f : pavilion ? 3.08f : 2.85f;
                    const float water = terrace ? 16.113f : pavilion ? 26.827f : 26.757f;
                    const float floor = terrace ? 15.039f : pavilion ? 24.727f : 25.586f;
                    const auto insertion = glm::vec3(p.pose()[1]);
                    if (wall) {
                        check(glm::length(insertion - glm::vec3(-side, 0, 0)) < .00001f &&
                                  std::abs(p.at.x - side * (x - .0008f)) < .00005f && std::abs(p.at.y - (water - .410f)) < .00005f,
                              "return jets face inboard with the seal against the tiles");
                        check(returns.emplace(int(side), int(std::round(station * 1000))).second, "one jet in each opening");
                    } else {
                        const float s = terrace ? 258.87f : pavilion ? 154.7f : 112.36f;
                        check(glm::length(insertion - glm::vec3(0, 1, 0)) < .00001f && std::abs(p.at.x - side * .82f) < .00005f &&
                                  std::abs(p.at.y - (floor + .006f)) < .00005f && std::abs(station - s) < .00005f,
                              "both outlets seat on the flat floor ahead of the slope");
                        check(drains.emplace(int(side), int(s)).second, "one strainer in each well");
                    }
                }
            }
            check(returns.size() == 16 && drains.size() == 6, ship.id + " carries 16 returns and six bottom outlets");
            // The stools share the deck plane. A light follows the tilt of its own beam or its yoke.
            int stools = 0, seatsAtRail = 0, round = 0, sloped = 0, floods = 0;
            for (const auto& fixture : hull.parts) {
                if (fixture.model == "ship-liner-pool-stool") {
                    for (const auto& p : fixture.places) {
                        ++stools;
                        const float s = p.at.z + 135;
                        if (s > 107) ++seatsAtRail;
                        const float row = s > 107 ? 107.47f - .0021f * p.at.x * p.at.x : 105.668f;
                        check(p.at.y == 27.75f && p.pitch == 0 && std::abs(s - row) < .00004f, "bar stools follow the two counters");
                    }
                    continue;
                }
                const bool flood = fixture.model == "ship-liner-floodlight-44";
                if (!flood && fixture.model != "ship-liner-downlight-95") continue;
                for (const auto& p : fixture.places) {
                    const glm::mat3 frame(p.pose());
                    const glm::vec3 aim = frame * (flood ? glm::vec3(0, -.529919f, .848048f) : glm::vec3(0, -1, 0));
                    const glm::vec3 lens = p.at + (flood ? glm::vec3(frame[2]) * .161f + aim * .054f : aim * .0048f);
                    check(std::ranges::count_if(hull.lamps, [&](const auto& l) {
                        return l.circuit == (flood ? Deck : Saloon) && l.throws() && l.joint == -1 &&
                               glm::distance(l.at, lens) < .0009f && glm::distance(l.aim, aim) < .001f;
                    }) == 1, "one beam centred on the fitted lens");
                    if (flood) {
                        ++floods;
                    } else {
                        ++round;
                        if (p.pitch != 0) ++sloped;
                    }
                }
            }
            check(stools == 18 && seatsAtRail == 10 && round == 38 && sloped == 13 && floods == 2, "bar places and lighting on both liners");
            int bulbs = 0;
            for (const auto& lamp : hull.lamps) {
                if (!lamp.glowOnly) continue;
                ++bulbs;
                check(!lamp.throws() && lamp.watts > 0 && lamp.circuit == Saloon && lamp.joint == -1, "a globe on the fixed wire needs no light slot");
                check(shows(lamp.when, State::Anchor, true) && shows(lamp.when, State::Port, true) &&
                          !shows(lamp.when, State::Sea, true) && !shows(lamp.when, State::Port, false),
                      "the chain lights up at the quay and at anchor on a dark night");
            }
            check(bulbs == 134, ship.id + ": every globe has a distant image", bulbs);
        }
        check(!hull.boxes.empty() && hull.rope > 0, ship.id + ": she has solids and ropes");
    }
    check(names.size() == ships->ships.size(), "no two ships share a name");
    // A row that is wrong is named.
    auto broken = text;
    const auto at = broken.find("\nlead ");
    check(at != broken.npos, "there are fairleads");
    broken.insert(at + 6, "x");
    const auto refused = ShipPlan::parse(broken);
    check(!refused && refused.error().find("line") != std::string::npos, "a wrong row is refused with its number");
    return std::move(*ships);
}

// ---- the motion
ShipPlan::Hull hull(const char* kind, float length, float beam, float draught, float mass = 0, float gm = 0) {
    ShipPlan::Hull h{};
    h.kind = kind, h.length = length, h.beam = beam, h.draught = draught, h.mass = mass, h.gm = gm, h.top = .2f * length;
    return h;
}

// The largest heave and pitch in a regular swell that comes from ahead, after the start has died out.
glm::vec2 inSwell(const ShipPlan::Hull& h, float seconds, float height) {
    auto m = ShipMotion::of(h);
    const float w = glm::two_pi<float>() / seconds, k = w * w / 9.81f;
    glm::vec2 most(0);
    for (int i = 0; i < 9000; ++i) {
        const float t = float(i) / 30.f;
        m.feel([&](float ahead, float) { return .5f * height * std::cos(k * ahead + w * t); });
        m.step(1.f / 30.f);
        if (t > 150) most = glm::max(most, glm::abs(glm::vec2(m.at.z, glm::degrees(m.at.y))));
    }
    return most;
}

void mastDrives(const ShipPlan& ships) {
    using Way = ShipPlan::Joint::Way;
    for (const auto& h : ships.hulls) {
        if (h.kind != "liner") continue;
        int xBand = 0, sBand = 0, cups = 0, vanes = 0;
        const auto housing = std::ranges::find(h.parts, "ship-liner-wind-head", &ShipPlan::Part::model);
        check(housing != h.parts.end() && housing->joint == -1, "fixed wind instrument on the mast arm");
        for (const char* model : {"ship-liner-wind-cups", "ship-liner-wind-vane"}) {
            const auto part = std::ranges::find(h.parts, model, &ShipPlan::Part::model);
            check(housing != h.parts.end() && part != h.parts.end() && part->joint >= 0 &&
                      part->levels == housing->levels && part->reach == housing->reach &&
                      part->low == housing->low && part->high == housing->high,
                  "both rotors and their common support share one switching box");
        }
        // The fixed drive must stay under each moving array until the whole ship carries its pedestal.
        for (const bool large : {false, true}) {
            const auto gearbox = std::ranges::find(h.parts, large ? "ship-liner-radar-gearbox-s" : "ship-liner-radar-gearbox-x", &ShipPlan::Part::model);
            check(gearbox != h.parts.end(), "a catalogue drive for each band");
            if (gearbox == h.parts.end()) continue;
            check(gearbox->joint == -1 && gearbox->reach == 0.f && gearbox->places.size() == (large ? 1u : 2u),
                  "fixed radar drives share both X positions and stay through the hull handover");
            for (const auto& place : gearbox->places) {
                const auto pivot = place.at + glm::vec3(0, large ? .537f : .373f, 0);
                const auto array = std::ranges::find_if(h.parts, [&](const auto& p) {
                    if (p.joint < 0) return false;
                    const auto& j = h.joints[std::size_t(p.joint)];
                    return j.way == Way::Scanner && j.spin == (large ? 23.5f : 30.f) && glm::distance(pivot, j.pivot) < .00002f;
                });
                check(array != h.parts.end(), "catalogue spindle under the right scanner");
                if (array == h.parts.end()) continue;
                check(std::abs(gearbox->high.y + place.at.y - array->low.y) < .00003f, "bearing and rotating flange meet");
                check(std::abs(glm::degrees(place.yaw) - 90.f) < .0001f && place.pitch == 0.f && gearbox->when == array->when,
                      "longitudinal gearbox at berth, at anchor and at sea");
                check(gearbox->levels == std::array<float, 3>{7, 22, 60} && array->levels == std::array<float, 3>{10, 32, 112},
                      "drive details yield to the larger array");
            }
        }
        for (const auto& j : h.joints) {
            const auto& d = j.mast;
            if (j.way == Way::Scanner) {
                check(d.valid() && j.axis == glm::vec3(0, -1, 0), "the arrays turn clockwise as seen from above");
                if (j.spin == 30.f) ++xBand;
                if (j.spin == 23.5f) ++sBand;
                for (int hz : {30, 60, 120}) {
                    float rpm = 0, angle = 127.f, travelled = 0;
                    for (int i = 0; i < 10 * hz; ++i) {
                        const float last = angle;
                        angle = d.scan(rpm, angle, j.spin, i < 6 * hz, 1.f / float(hz));
                        if (i == 5 * hz) check(rpm == j.spin, "scanner reaches service speed");
                        const float step = std::remainder(angle - last, 360.f);
                        check(step >= 0 && step <= 6.f * j.spin / float(hz) + .0001f, "a scanner never reverses or overspeeds", step);
                        travelled += step;
                    }
                    const float sweep = 6.f * j.spin * (6.f + .5f * (d.coast - d.runUp));
                    check(std::abs(travelled - sweep) < .02f, "scanner sweep includes both ramps", travelled - sweep);
                    check(rpm == 0 && d.scan(rpm, angle, j.spin, false, 1.f) == angle, "stays parked at the berth");
                }
            } else if (j.way == Way::Cups) {
                ++cups;
                float rpm = 0, angle = 0;
                check(d.cups(rpm, angle, j.spin, .79f, 3.f) == 0, "stationary below starting speed");
                for (int i = 0; i < 1200; ++i) angle = d.cups(rpm, angle, j.spin, 7.f, 1.f / 120.f);
                const float gain = 60.f / (glm::two_pi<float>() * 3.f * .100f);
                check(std::abs(j.spin - gain) < .00001f && std::abs(rpm - 7.f * gain) < .05f, "100 mm arms at 7 m/s", rpm);
                check(housing != h.parts.end() && std::abs(j.pivot.y - housing->low.y - .474f) < .00001f, "cups above both fins");
                const auto before = rpm;
                check(d.cups(rpm, angle, j.spin, 17.f, 0) == angle && rpm == before, "cups stop in a pause");
                for (int i = 0; i < 1200; ++i) angle = d.cups(rpm, angle, j.spin, 0, 1.f / 120.f);
                check(rpm == 0, "cups settle in calm air");
            } else if (j.way == Way::Vane) {
                ++vanes;
                check(housing != h.parts.end() && std::abs(j.pivot.y - housing->low.y - .315f) < .00001f, "vane on the lower bearing");
                float angle = d.vane(178.f, {-.4f, -9.f}, .1f);
                check(angle > 178.f || angle < -177.f, "the vane takes the short way past north", angle);
                for (int i = 0; i < 600; ++i) angle = d.vane(angle, {8, 0}, 1.f / 60.f);
                check(angle == 90 && d.vane(angle, {0, 0}, 5) == angle, "vane tail points downwind and keeps its last bearing in a calm");
                check(std::abs(d.vane(angle, {0, 7}, 12)) < .01f, "in still air under way the tail points aft");
            }
        }
        check(xBand == 2 && sBand == 1 && cups == 1 && vanes == 1, "three radar drives and both wind bearings");
    }
}

void poolRoof(const ShipPlan& ships) {
    using Way = ShipPlan::Joint::Way;
    for (const auto& h : ships.hulls) {
        if (h.kind != "liner") continue;
        int n = 0;
        float last = 0;
        for (const auto& j : h.joints) {
            if (j.way != Way::Cover) continue;
            const auto& leaf = j.cover;
            check(leaf.valid() && j.axis == glm::vec3(0, 0, 1), "aft on a horizontal track");
            if (n++) check(std::abs(last - leaf.travel - 5.16f) < .001f, "a 140 mm stagger on the 5.30 m pitch at the open stop");
            last = leaf.travel;
            ShipRoof drive;
            check(drive.advance(leaf, false, 0, 0) == 1, "open on a fair day");
            check(std::abs(drive.advance(leaf, true, 0, leaf.seconds * .5f) - .5f) < .00001f, "half shut at half time");
            check(drive.advance(leaf, false, 0, 0) == .5f, "a pause holds all the panes");
            check(drive.advance(leaf, true, 0, leaf.seconds * .5f) == 0, "shut at sea");
            check(drive.advance(leaf, false, 0, 11) == 0 && drive.advance(leaf, false, .03f, 2) == 0, "a break in a shower");
            check(drive.advance(leaf, false, 0, 12) == 0, "wait for clear weather");
            check(std::abs(drive.advance(leaf, false, 0, leaf.seconds * .25f) - trackPosition(.25f, leaf.ramp)) < 1.e-6f,
                  "the model's travel law on opening");
            float old = drive.opening(leaf.ramp);
            check(drive.advance(leaf, false, .8f, .01f) > old, "slow down before reversing under load");
            check(drive.advance(leaf, false, .8f, 2 * leaf.seconds) == 0, "fully shut again");
            for (float dt : {1.f/120.f, 1.f/30.f, .103f}) {
                ShipRoof wet;
                check(wet.advance(leaf, false, .3f, 0) == 0, "initial rain");
                wet.advance(leaf, false, 0, 12);
                float previous = 0;
                for (int k = 1; k < int(leaf.seconds / dt) + 3; ++k) {
                    const float x = wet.advance(leaf, false, 0, dt);
                    const float t = std::min(1.f, float(k)*dt/leaf.seconds);
                    check(x >= previous && x <= 1 && x - previous <= dt/((1.f-leaf.ramp)*leaf.seconds)+1e-6f,
                          "the cover stays between the buffers and within the drive speed");
                    check(std::abs(x-trackPosition(t,leaf.ramp)) < 1e-6f, "all steps follow the same travel");
                    previous = x;
                }
                check(previous == 1 && wet.advance(leaf, false, 0, 1) == 1, "no creeping at the open stop");
            }
        }
        check(n == 4, "four telescoping bays above the indoor pool");
    }
}

void bridgeWipers(const ShipPlan& ships) {
    using Way = ShipPlan::Joint::Way;
    for (const auto& hull : ships.hulls) {
        if (hull.kind != "liner") continue;
        check(std::ranges::count(hull.joints, Way::Wipe, &ShipPlan::Joint::way) == 31, "two wings and twenty-five forward panes");
        for (const auto& j : hull.joints) {
            if (j.way != Way::Wipe) continue;
            const auto& w = j.wiper;
            check(w.valid() && std::abs(j.axis.y) < .00001f && std::abs(glm::length(j.axis) - 1.f) < .00001f, "a horizontal drive");
            check(w.offset(0) == 0 && w.offset(2) == 0 && std::abs(w.offset(1) - w.stroke) < .00001f, "the two stops");
            const float beat = w.stroke / ((1.f - w.ramp) * w.speed);
            float phase = 0;
            check(w.advance(phase, 0, 5) == 0 && phase == 0, "parked in fine weather");
            const float halfway = w.advance(phase, 1, beat * .25f);
            check(std::abs(halfway - w.stroke * .5f) < .00001f, "the carriage crosses the middle at double speed in a storm");
            check(std::abs(w.advance(phase, 1, 0) - halfway) < .00001f, "a pause holds the blade");
            check(w.advance(phase, 0, beat * .3f) > halfway, "a passing shower ends while she still wipes outwards");
            check(w.advance(phase, 0, beat * 1.25f) == 0 && phase == 0, "a last return ends at park");
            for (float rain : {.1f, 1.f}) {
                float last = 0;
                for (int i = 0; i < 1200; ++i) {
                    const float x = w.advance(phase, rain, 1.f / 120.f);
                    check(x >= 0 && x <= w.stroke + 1e-6f && std::abs(x - last) <= w.speed * (1.f + rain) / 120.f + 1e-5f,
                          "the carriage stays on the rail and within the belt speed");
                    last = x;
                }
                check(w.advance(phase, 0, 2 * beat) == 0, "park after repeated turns");
            }
        }
    }
}

void motion(const ShipPlan& ships) {
    const auto liner = hull("liner", 270, 32.2f, 7.9f, 40320, 1.96f), cat = hull("catamaran", 23.9f, 7.92f, .85f);
    const auto big = ShipMotion::of(liner), small = ShipMotion::of(cat);
    check(big.period.x > 15 && big.period.x < 22, "a liner rolls in some 18 s", big.period.x);
    check(big.period.z > 6 && big.period.z < 11, "and heaves in 6 to 11 s", big.period.z);
    check(small.period.z > 1.8f && small.period.z < 4.2f, "a catamaran of 24 m heaves in 2 to 4 s", small.period.z);
    // A swell of 7 s is 76 m long: three waves and a half under the liner, a hill under the catamaran.
    const auto still = inSwell(liner, 7, 1), rocked = inSwell(cat, 7, 1);
    check(still.x < .08f && still.y < .1f, "the liner hardly stirs in a swell of 1 m", still.x);
    check(rocked.x > .42f && rocked.x < .75f, "the catamaran rides over it", rocked.x);
    check(rocked.y > 8 * still.y, "and pitches with it", rocked.y);
    // The ramp of a landing craft lies on the land, whatever she does.
    auto craft = ShipMotion::of(hull("landing-craft", 22.3f, 6.4f, 1.2f));
    const glm::vec3 hinge(0, 1.09f, -10.93f);
    float off = 0;
    for (const auto at : {glm::vec3(0), glm::vec3(.03f, .02f, .2f), glm::vec3(-.05f, -.03f, -.25f), glm::vec3(0, .035f, 0)}) {
        craft.at = at;
        const auto pose = craft.pose({40, -7}, 2.1f, 5);
        const float angle = ShipMotion::lay(pose, hinge, 4.53f, 6.28f);
        off = std::max(off, std::abs((pose * glm::vec4(hinge + 4.53f * glm::vec3(0, std::sin(angle), -std::cos(angle)), 1)).y - 6.28f));
    }
    check(off < .001f, "the end of a ramp lies on the landing while she stirs", off);
    // A small open boat follows every wave that is longer than she is (Site::launch).
    const auto pirogue = hull("boat", 8.4f, 2, .36f, 1.76f, .57f);
    check(ShipMotion::of(pirogue).period.x > 2 && ShipMotion::of(pirogue).period.x < 3.5f, "an open boat rolls in some 3 s", ShipMotion::of(pirogue).period.x);
    check(inSwell(pirogue, 4, .4f).x > .15f && inSwell(pirogue, 4, .4f).x < .3f, "and rides over waves of 25 m", inSwell(pirogue, 4, .4f).x);
    // In a swell as long as she is tall in the chart room of the world, 20 s, the liner goes up and down with it as well.
    check(inSwell(liner, 22, 1).x > .3f, "only a very long swell lifts the liner", inSwell(liner, 22, 1).x);
    for (const auto& ship : ships.ships) {
        auto m = ShipMotion::of(ships.hullOf(ship));
        check(m.period.x > 1.5f && m.period.x < 25 && m.period.y > 1 && m.period.z > 1, ship.id + ": periods of a ship", m.period.x);
        // One long frame and many short ones end at the same place, and nothing grows.
        auto one = m, many = m;
        one.pull = many.pull = {.1f, .05f, 1};
        one.step(3);
        for (int i = 0; i < 300; ++i) many.step(.01f);
        check(glm::distance(one.at, many.at) < 1e-3f, ship.id + ": a long frame changes nothing", glm::distance(one.at, many.at));
        for (int i = 0; i < 400; ++i) one.step(1);
        check(glm::distance(one.at, one.pull) < 1e-3f, ship.id + ": she comes to rest", glm::distance(one.at, one.pull));
    }
    // Her frame: the bow up and the starboard side down with positive angles, the yaw as for a boat.
    ShipMotion m;
    m.at = {.1f, .2f, .5f};
    const auto pose = m.pose({10, 20}, glm::radians(90.f), 2);
    const auto bow = glm::vec3(pose * glm::vec4(0, 0, -10, 1)), side = glm::vec3(pose * glm::vec4(10, 0, 0, 1));
    check(std::abs(bow.x) < .3f && std::abs(bow.z - 20) < .3f && bow.y > 4, "yaw 90 looks to -X, bow up", bow.y);
    check(side.y < 2.5f && std::abs(glm::determinant(glm::mat3(pose)) - 1) < 1e-4f, "starboard down", side.y);
}

// ---- who lies where
void berths() {
    ShipPlan ships;
    ships.hulls = {hull("ferry", 67, 16, 3.3f), hull("liner", 270, 32, 7.9f)};
    ships.ships = {{.id = "first", .name = "First", .hull = 0}, {.id = "second", .name = "Second", .hull = 0}, {.id = "big", .name = "Big", .hull = 1}};
    using Berth = SitePlan::ShipBerth;
    const auto berth = [](const char* name, const char* kind, float depth) {
        return Berth{.name = name, .kind = kind, .at = {100, 2}, .bow = 0, .side = Berth::Side::Port, .aft = 50, .ahead = 50, .depth = depth};
    };
    const std::vector<Berth> all{berth("a", "ferry", 5), berth("b", "ferry", 5), berth("c", "ferry", 5), berth("quay", "liner", 10), berth("pool", "ferry", 3)};
    const auto who = [&](std::string_view text, std::function<bool(const ShipPlan::Ship&)> engaged = {}) { return shipberths::arrange(ships, all, text, engaged); };
    check(who("all") == std::vector{0, 1, -1, 2, -1}, "all berths, in order, as far as there are ships");
    check(who("none") == std::vector{-1, -1, -1, -1, -1}, "none");
    check(who("c,quay") == std::vector{-1, -1, 0, 2, -1}, "single berths");
    check(who("a,c=first") == std::vector{1, -1, 0, -1, -1}, "a named sister goes first");
    check(!who("nowhere") && !who("a=nobody") && !who("a=big") && !who("a=first,b=first") && !who("pool=first"), "what cannot be is refused");
    check(who("all", [](const auto& s) { return s.id == "first"; }) == std::vector{1, -1, -1, 2, -1}, "a ship at anchor stays there");
    auto pair = std::vector{berth("free", "barge", 5), berth("side", "ferry", 5), berth("own", "ferry", 5)};
    pair[1].beside = 0;
    check(shipberths::arrange(ships, pair, "all") == std::vector{-1, -1, 0}, "nobody lies beside a ship that is not there");
    ships.hulls.push_back(hull("barge", 34, 10, 2));
    ships.ships.push_back({.id = "flat", .name = "Flat", .hull = 2});
    check(shipberths::arrange(ships, pair, "all") == std::vector{3, 0, 1} && shipberths::arrange(ships, pair, "side") == std::vector{-1, -1, -1}, "and with her there she does");
    pair[0].apart = 2, pair[2].apart = 0;
    check(shipberths::arrange(ships, pair, "all") == std::vector{3, 0, -1} && shipberths::arrange(ships, pair, "own,free") == std::vector{-1, -1, 0}, "two berths too close together are never both taken");
    // Port side to at angle 0: she looks along +X of the plan, the land is at +Z... and the water on her starboard side.
    const auto lie = all[0].lie(67, 16);
    check(glm::distance(lie, glm::vec2(100, 10)) < 1e-3f || glm::distance(lie, glm::vec2(100, -6)) < 1e-3f, "her side lies at the fenders", lie.y);
    auto slip = all[0];
    slip.side = Berth::Side::Both;
    check(slip.lie(67, 16) == slip.at, "in a slip her middle lies in the middle");
    slip.side = Berth::Side::Bow;
    check(glm::distance(slip.lie(67, 16), glm::vec2(66.5f, 2)) < 1e-3f, "with the bow on land the stem lies there", slip.lie(67, 16).x);
}

// ---- the lines
void rope() {
    for (const float d : {.02f, .048f, .072f}) {
        const float apart = 420 * d, hang = .01f * apart, length = shiplines::cut(apart, hang, d);
        const auto now = [&](float there) { return shiplines::sag(there, shiplines::pull(there, length, d), d); };
        check(std::abs(now(apart) - hang) < .02f * hang, "a rope hangs as it was cut", now(apart));
        check(now(apart + .002f * apart) < hang && now(apart - .002f * apart) > hang, "it tightens as she moves off and hangs as she comes back");
        const float slack = now(.98f * apart);
        check(std::abs(slack - std::sqrt(3.f * .98f * apart * (length - .98f * apart) / 8.f)) < .05f * slack, "a slack rope keeps its length", slack);
        check(shiplines::pull(1.01f * apart, length, d) < .35f * shiplines::strength(d), "one per cent more does not break it");
    }
}

// A quay along X with a bollard each 20 m, and a ship port or starboard side to.
void quay(const char* kind, float length, float beam, float high, float every, int want) {
    auto h = hull(kind, length, beam, .05f * length);
    h.rope = length > 200 ? .072f : length > 100 ? .064f : length > 50 ? .048f : .024f;
    for (const float side : {-1.f, 1.f})
        for (const float end : {-1.f, 1.f}) {
            const auto lead = [&](float x, float z, Use use) {
                h.leads.push_back({.at = {side * x * .5f * beam, high, end * z * .5f * length}, .out = {side, 0, 0}, .side = side < 0 ? Side::Port : Side::Starboard, .use = use, .lines = 2});
            };
            if (length < 35)
                lead(1, .8f, Use::Any);
            else {
                lead(1, .72f, Use::Spring);
                lead(.98f, .80f, Use::Breast);
                lead(.8f, .90f, Use::Any);
                lead(.5f, .97f, end < 0 ? Use::Head : Use::Stern);
                if (length > 200) lead(.3f, .985f, end < 0 ? Use::Head : Use::Stern);
            }
        }
    std::vector<shiplines::Post> posts;
    for (float x = -20.f * every; x <= 20.f * every; x += every) posts.push_back({{x, length < 35 ? 1.6f : 2.7f, -.9f}, .17f, length < 35 ? 10.f : 100.f});
    for (const bool port : {true, false}) {
        // The edge of the quay lies at z 0, the bollards .9 m behind it and the fenders 1.7 m in front. At yaw -90 she looks to +X.
        const float yaw = glm::radians(port ? -90.f : 90.f);
        shiplines::Berthed ship{.hull = h, .at = {3, 1.7f + .5f * beam}, .yaw = yaw, .port = port, .starboard = !port, .posts = posts};
        const auto lines = shiplines::lay(ship);
        const auto name = std::format("{} of {:.0f} m, {} side to", kind, length, port ? "port" : "starboard");
        check(int(lines.size()) == want, name + ": lines", double(lines.size()));
        const glm::vec2 ahead(-std::sin(yaw), -std::cos(yaw)), starboard(-ahead.y, ahead.x);
        std::array<int, 3> at{};
        for (const auto& line : lines) {
            const auto lip = ship.at + line.chock.x * starboard - line.chock.z * ahead;
            const auto a = shiplines::angle(lip, {line.eye.x, line.eye.z}, line.eye.y - line.chock.y, ahead, (port ? -1.f : 1.f) * starboard);
            check(port == (line.chock.x < 0), name + ": from the side that lies there", line.chock.x);
            check(a.steep < 50, name + ": not too steep", a.steep);
            if (line.use == Use::Spring) ++at[0], check(std::abs(a.off) > 57 && (a.off < 0) == (line.chock.z < 0), name + ": a spring runs along her", a.off);
            if (line.use == Use::Breast) ++at[1], check(std::abs(a.off) < 41, name + ": a breast line runs square", a.off);
            if (line.use == Use::Head || line.use == Use::Stern) ++at[2], check((a.off > 0) == (line.chock.z < 0), name + ": head lines lead ahead, stern lines astern", a.off);
            // She may go a metre up, down or off before a line breaks.
            const float apart = glm::distance(glm::vec3(lip.x, line.chock.y, lip.y), line.eye);
            if (std::getenv("LIST")) std::printf("%s: use %d from %.1f %.1f, %.0f m, %.0f off, %.0f steep\n", name.c_str(), int(line.use), line.chock.x, line.chock.z, a.run, a.off, a.steep);
            check(shiplines::sag(apart, shiplines::pull(apart, line.length, h.rope), h.rope) < .02f * apart, name + ": it hangs by less than a fiftieth", apart);
        }
        const auto wanted = shiplines::pattern(h);
        check(at[0] == 2 * wanted.springs && at[1] + at[2] == 2 * (wanted.breasts + wanted.ends) && at[2] >= 2 * wanted.ends, name + ": the pattern", at[0]);
        check(std::ranges::max(ship.taken) <= 3, name + ": no more than three eyes on a bollard");
    }
}

// A tug has one bitt or chock for each of her lines. Wherever she stops between two bollards, both ends of her are held.
void tug() {
    auto h = hull("tug", 28.67f, 10.43f, 4.9f);
    h.rope = .044f;
    for (const float side : {-1.f, 1.f})
        for (const auto& [x, y, z, use] : {std::tuple{4.54f, 4.09f, -8.74f, Use::Head}, {4.72f, 3.21f, -5.14f, Use::Spring}, {4.68f, 2.36f, 9.97f, Use::Stern}})
            h.leads.push_back({.at = {side * x, y, z}, .out = {side, 0, 0}, .side = side < 0 ? Side::Port : Side::Starboard, .use = use, .lines = 1});
    std::vector<shiplines::Post> posts;
    for (float x = -100; x <= 100; x += 20) posts.push_back({{x, 3, -.9f}, .17f, 30});
    for (float x = 0; x < 20; x += 2.5f) {
        shiplines::Berthed ship{.hull = h, .at = {x, 1.2f + 5.215f}, .yaw = glm::radians(-90.f), .port = true, .starboard = false, .posts = posts};
        const auto lines = shiplines::lay(ship);
        const auto held = [&](bool fore) { return std::ranges::any_of(lines, [&](const auto& l) { return (l.chock.z < 0) == fore; }); };
        if (std::getenv("LIST"))
            for (const auto& l : lines) std::printf("tug %.1f m past a bollard: use %d from %.1f to %.1f\n", x, int(l.use), x - l.chock.z, l.eye.x);
        check(lines.size() >= 2 && held(true) && held(false), std::format("a tug {:.1f} m past a bollard is held at both ends", x), double(lines.size()));
    }
}
// A tug at the outer side of a barge that lies at a quay: her lines go to the near chocks of the barge and none over her deck.
void beside() {
    auto barge = hull("barge", 34, 10, 2), tug = hull("tug", 28.67f, 10.43f, 4.9f);
    barge.rope = .04f, tug.rope = .044f;
    for (const float side : {-1.f, 1.f})
        for (const float z : {-15.f, -6.f, 6.f, 15.f}) {
            const auto hand = side < 0 ? Side::Port : Side::Starboard;
            barge.leads.push_back({.at = {side * 5, 1.9f, z}, .out = {side, 0, 0}, .side = hand, .use = Use::Any, .lines = 2});
            if (std::abs(z) > 10) tug.leads.push_back({.at = {side * 4.6f, 3, .65f * z}, .out = {side, 0, 0}, .side = hand, .use = Use::Any, .lines = 2});
        }
    const float yaw = glm::radians(37.f);
    const glm::vec2 at(70, -20), starboard(std::cos(yaw), -std::sin(yaw)), lies = at + 10.6f * starboard;
    const auto posts = shiplines::chocks(barge, at, yaw, lies);
    check(posts.size() == 4, "four chocks look at the tug", double(posts.size()));
    shiplines::Berthed ship{.hull = tug, .at = lies, .yaw = yaw + glm::pi<float>(), .port = false, .starboard = true, .posts = posts};
    const auto lines = shiplines::lay(ship);
    check(std::ranges::any_of(lines, [](const auto& l) { return l.chock.z < 0; }) && std::ranges::any_of(lines, [](const auto& l) { return l.chock.z > 0; }), "she is fast to the barge at both ends",
          double(lines.size()));
    for (const auto& l : lines) {
        const float across = glm::dot(glm::vec2(l.eye.x, l.eye.z) - at, starboard);
        check(std::abs(across - 4.5f) < .01f && l.chock.x > 0, "from the side that lies there to the near side of the barge", across);
    }
    auto boat = hull("fishing-boat", 9.6f, 3.05f, 1.05f);
    for (const float side : {-1.f, 1.f})
        boat.leads.push_back({.at = {side * 1.15f, 1.1f, 4.5f}, .out = {side, 0, 0}, .side = side < 0 ? Side::Port : Side::Starboard, .use = Use::Stern, .lines = 1});
    const auto cleats = shiplines::chocks(boat, at, yaw, at + 3.f * starboard);
    check(cleats.size() == 1 && std::abs(glm::dot(glm::vec2(cleats[0].neck.x, cleats[0].neck.z) - at, starboard) - 1.15f) < .01f, "a line to a boat goes round the cleat on her rail", double(cleats.size()));
}
} // namespace

int main() {
    const auto ships = plan();
    motion(ships);
    bridgeWipers(ships);
    poolRoof(ships);
    mastDrives(ships);
    repeaters();
    bridgeControls(ships);
    berths();
    rope();
    quay("catamaran", 24, 8, 1.9f, 4, 4);
    quay("coaster", 80, 12.8f, 6, 20, 8);
    quay("feeder", 160, 24.5f, 9.5f, 20, 12);
    quay("liner", 270, 32.2f, 11, 25, 16);
    tug();
    beside();
    if (!failures) std::puts("ships: all checks passed");
    return failures ? 1 : 0;
}
