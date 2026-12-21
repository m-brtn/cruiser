#include "StrategyFoam.h"
#include "StrategyTraffic.h"

#include <cstdio>

using namespace demo::strategy;

int main() {
    int failures = 0;
    auto check = [&](bool pass, const char* description) {
        if (!pass) {
            std::fprintf(stderr, "Autopilot failed: %s\n", description);
            ++failures;
        }
    };
    Foam trail;
    trail.emit(0, {3, 0}, {1, 0}, 1, 8);
    const auto parcel = trail.tracks[0].parcels.front();
    const auto fresh = parcel.spread(0), scattered = parcel.spread(7), old = parcel.spread(13);
    check(fresh.offset == V(0) && glm::length(scattered.offset) > 0 && std::abs(scattered.offset.x) < 1e-5f,
          "foam spreads across the course without a current");
    check(scattered.width > fresh.width && old.width > scattered.width && fresh.density > scattered.density &&
              old.density < scattered.density && parcel.spread(Foam::lifetime).density == 0,
          "widening foam thins and dissolves before removal");
    trail.advance(10, {0, 1});
    trail.emit(4, {0, 2}, {1, 0}, 1, 12);
    check(trail.tracks[0].parcels.size() == 1 && trail.tracks[0].parcels.front().at + trail.drift == V(3, 10),
          "old boat foam drifts independently of the aircraft");
    trail.advance(10, {1, 0});
    check(trail.drift == V(0, 10), "pause stops drift");
    trail.advance(16, {0, 0});
    check(trail.tracks[0].parcels.empty() && trail.tracks[4].parcels.size() == 1, "foam expires by age");
    trail.advance(0, {0, 0});
    check(trail.tracks[4].parcels.empty() && trail.drift == V(0), "rewind clears foam");

    Autopilot pilot;
    constexpr NavigationHull bowrider{.35f, 1.f, 2.9f, 9.f};
    constexpr NavigationHull cruiser{.52f, 1.7f, 5.51f, 13.5f};
    constexpr NavigationHull yacht{1.08f, 3.85f, 18.5f, 68.f};
    // Crossing, overtake, end-on. Routes and water physics stay live
    // while only the automatically controlled vessel limits its speed.
    Traffic traffic;
    Traffic::Fleet tracks{{
        {{{-25, 0}, glm::radians(90.f), 6}, bowrider, true},
        {{{0, 42}, 0, 10}, cruiser, true},
        {{{800, 50}, 0, 0}, yacht, false},
    }};
    traffic.update(tracks);
    check(traffic.yielding(0) && !traffic.yielding(1) && traffic.limits[0].speed < 6,
          "smaller crossing vessel slows before entering the lane");
    tracks[0].pose.speed = 1;
    traffic.update(tracks);
    check(traffic.yielding(0), "braking does not cancel the agreement");
    tracks[1].pose.position.y = -20;
    traffic.update(tracks);
    check(!traffic.yielding(0) && !traffic.yielding(1), "clear astern");
    tracks[0].pose.speed = 6;
    tracks[0].automatic = false;
    tracks[1].pose.position.y = 42;
    traffic.update(tracks);
    check(!traffic.yielding(0) && traffic.yielding(1), "manual boat keeps the helm");
    tracks[0].automatic = true;
    tracks[0].pose = {{0, 0}, 0, 4};
    tracks[1].pose = {{0, 24}, 0, 11};
    traffic.update(tracks);
    check(!traffic.yielding(0) && traffic.yielding(1) && traffic.limits[1].speed < 11, "overtaking boat slows");
    tracks[1].pose.position.x = 12;
    traffic.update(tracks);
    check(!traffic.yielding(1), "parallel lanes");
    tracks[0].pose = {{0, 34}, 0, 8};
    tracks[1].pose = {{0, -30}, glm::radians(180.f), 8};
    traffic.update(tracks);
    check(traffic.limits[0].lane && traffic.limits[1].lane &&
              traffic.limits[0].aim(tracks[0].pose.position, tracks[0].hull.turnRadius)->x > 0 &&
              traffic.limits[1].aim(tracks[1].pose.position, tracks[1].hull.turnRadius)->x < 0,
          "meet port to port with clear water on both starboard sides");
    tracks[0].pose.position.y = -20;
    tracks[1].pose.position.y = 15;
    traffic.update(tracks);
    check(!traffic.yielding(0) && !traffic.yielding(1), "passing ends once both sterns clear");
    tracks[0].pose.position.y = 34;
    tracks[1].pose.position.y = -30;
    tracks[1].automatic = false;
    traffic.update(tracks);
    check(traffic.limits[0].lane && !traffic.yielding(1), "automatic vessel takes the whole passing offset");
    tracks[0].pose.capsized = true;
    traffic.update(tracks);
    check(!traffic.yielding(0) && !traffic.yielding(1), "no helm for a capsized hull");

    pilot.survey([](V) { return -12.f; });
    pilot.configure(cruiser, 0, {});
    Pose boat{};
    check(pilot.order({0, -100}) && pilot.order({20, -100}, {}, true) && pilot.order({20, -50}, {}, true),
          "order three chart stops");
    check(pilot.itinerary().size() == 3 && pilot.distanceFrom({}) == 170, "total distance follows each stop");
    check(!pilot.order({20, -50}, {}, true) && pilot.itinerary().size() == 3, "duplicate does not cancel the leg");
    pilot.undo();
    check(pilot.itinerary().size() == 2, "undo only the last stop");
    pilot.steer({{0, -100}}, 0);
    check(pilot.destination() == V(20, -100) && pilot.itinerary().size() == 1, "handover after real arrival");
    pilot.order({20, 0}, {}, false, 1);
    pilot.order({20, 30}, {}, true);
    pilot.steer({{20, 0}}, 0);
    check(pilot.waiting() && pilot.service() == 1 && pilot.itinerary().size() == 2, "hold alongside");
    pilot.order({-15, 48}, {20, 0}, true, 2);
    pilot.order({-25, 10}, {20, 0}, true, 1);
    pilot.order({-15, 48}, {20, 0}, true, 2);
    pilot.locate(2, {-41, 39}, {20, 0});
    check(pilot.waiting() && pilot.service() == 1 && pilot.itinerary().size() == 5 &&
              pilot.itinerary()[2].path.front() == V(-41, 39) && pilot.itinerary().back().request == V(-41, 39),
          "early search fix alters both future legs without releasing the current pickup");
    for (int i = 0; i < 3; i++) pilot.undo();
    pilot.intercept({21, 0}, {20, 0});
    check(!pilot.waiting() && pilot.itinerary().size() == 2 && pilot.destination() == V(21, 0),
          "track a moving contact");
    pilot.depart({21, 0});
    check(pilot.destination() == V(20, 30) && pilot.service() == -1, "cast off to next stop");
    pilot.stop();
    for (int i = 1; i <= Autopilot::limit; i++) check(pilot.order({0, -10.f * i}, {}, true), "append within capacity");
    check(!pilot.order({0, -100}, {}, true) && pilot.itinerary().size() == Autopilot::limit, "no overflow");
    pilot.order({0, -100});
    check(pilot.itinerary().size() == 1, "normal order replaces whole trip");
    const std::array anchorages{Anchorage{{18, 35}, {1, 0}, yacht.halfBeam, yacht.halfLength}};
    pilot.setMoorings(anchorages);
    const auto& berthed = anchorages.front();
    check(berthed.room({28, 35}) == 0 && berthed.room({38, 35}) == 1.5f, "mooring follows the keel");
    check(pilot.order({31, 30}) && berthed.room(*pilot.destination()) >= cruiser.standOff(),
          "leave braking room at a point on another vessel");
    check(pilot.order({18, 80}) && pilot.legs() > 1, "plan around a moored hull");
    boat = {{18, 25.45f}, glm::radians(166.f)};
    check(pilot.order({51, 54}, boat.position, false, -1, boat.forward()) && pilot.steer(boat, 0).throttle < 0,
          "cast off astern after handing over against the yacht");
    boat = {};
    pilot.setMoorings({});
    check(pilot.order({18, 80}) && pilot.legs() == 1, "vacated anchorage allows direct course");
    pilot.order({0, -100});
    auto cmd = pilot.steer(boat, 0);
    check(cmd.throttle == 1 && cmd.rudder == 0, "ahead");
    check(pilot.steer(boat, .3f).rudder < 0, "countersteer before crossing the bearing");
    pilot.order({-40, 0});
    check(pilot.steer(boat, 0).rudder == -1, "port");
    pilot.order({40, 0});
    check(pilot.steer(boat, 0).rudder == 1, "starboard");
    pilot.order({-1, 100});
    boat.heading = glm::radians(179.f);
    cmd = pilot.steer(boat, 0);
    check(cmd.rudder > 0 && cmd.rudder < .2f, "shortest arc across south");
    boat.heading = 0;
    boat.speed = 14;
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder == -1, "brake and turn when retasked at speed");
    boat.speed = 0;
    pilot.order({5, 0});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder < 0, "back off for a close starboard target");
    pilot.order({0, -50});
    check(pilot.steer(boat, 0).throttle == 1, "new order cancels backing");
    pilot.order({0, 50});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle > 0 && std::abs(cmd.rudder) == 1, "forward arc to distant point astern");
    pilot.order({0, 5});
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle < 0 && cmd.rudder == 0, "reverse to a close target astern");
    boat.position = {0, 4.5f};
    boat.speed = -1;
    check(pilot.steer(boat, 0).throttle > 0 && !pilot.destination(), "brake on arrival");
    boat.speed = 0;
    cmd = pilot.steer(boat, 0);
    check(cmd.throttle == 0 && cmd.rudder == 0, "idle");
    check(onChart({-800, 700}) == V(-extent, extent), "chart limits");
    // A one-cell reef dropping straight into a deep channel must turn
    // into a ramp on both axes, including across the waterline.
    std::vector<float> bank(21 * 21, -14.f);
    bank[10 * 21 + 10] = .9f;
    grade(bank, {21, 21}, {1, 2}, .16f);
    check(bank[10 * 21 + 10] > .7f && bank[10 * 21 + 17] < 0, "beach crosses water level");
    for (int z = 3; z < 18; ++z)
        for (int x = 3; x < 18; ++x) {
            const int k = z * 21 + x;
            check(std::abs(bank[k] - bank[k + 1]) <= .161f &&
                  std::abs(bank[k] - bank[k + 21]) <= .321f, "limit bank grade in metres");
        }

    for (const auto& key : keys) {
        for (std::size_t j = 0; j < key.ridge.size(); ++j) {
            const auto station = key.ridge[j];
            const V p = V(station) * key.radii;
            const float width = station.z * key.radii.y;
            check(key.inland(p) >= width - .001f, "ridge centre inside the beach");
            check(glm::length(p) + width + 8.f < key.exclusion(), "room for the hull beyond the spit");
            if (j) {
                const auto prev = key.ridge[j - 1];
                check(std::abs(prev.z - station.z) * key.radii.y < glm::distance(p, V(prev) * key.radii),
                      "valid beach taper between ridge stations");
            }
        }
    }

    // A small point to port lies on the straight extension of the keel.
    // The entire starboard turn clears it. A headland across the turn
    // must still make the pilot back off instead of cutting the corner.
    pilot.configure(bowrider, 0, {});
    for (bool outside : {true, false}) {
        const Anchorage point{{outside ? -.45f : 1.2f, -9.f}, {0, -1}, outside ? .45f : 1.2f, 1.f};
        pilot.setMoorings(std::span(&point, 1));
        check(pilot.order({150, 0}), "plot starboard departure");
        for (auto v : {0.f, .25f, .8f, 1.9f}) {
            const auto response = pilot.steer({{}, 0, v}, 0);
            check(outside ? response.throttle > 0 : response.throttle < 0,
                  outside ? "turn past the point without shifting astern" : "back off a blocked turn");
        }
    }

    // Same order, same centreline, different displacement. Both ends are
    // deep, so sampling only the destination would miss the reef entirely.
    const V from(-80, 0), to(80, 0);
    const auto reef = [](V p) { return glm::length(p) <= 23.f ? -1.6f : -10.f; };
    pilot.survey(reef);
    pilot.configure(bowrider, 0, from);
    pilot.order(to, from);
    check(pilot.legs() == 1, "Bowrider crosses the 1.6 m reef");
    pilot.configure(yacht, 0, from);
    check(pilot.destination() == to && pilot.legs() > 1, "Motor Yacht goes around the 1.6 m reef");
    pilot.configure(cruiser, 0, from);
    check(pilot.legs() == 1, "Sport Cruiser crosses the 1.6 m reef");
    auto loaded = cruiser;
    loaded.draft = 1.45f;
    pilot.configure(loaded, 0, from);
    check(pilot.destination() == to && pilot.legs() > 1, "replot around a reef after loading");
    pilot.configure(loaded, .9f, from);
    check(pilot.legs() == 1, "rising water opens the passage");
    Soundings chart;
    chart.survey(reef);
    chart.update(loaded, 0);
    const auto turns = chart.route(from, to, loaded);
    check(turns.size() > 1 && turns.front() == to, "route around the shoal");
    auto last = from;
    for (auto it = turns.rbegin(); it != turns.rend(); ++it) {
        check(chart.passage(last, *it, loaded), "entire hull clears each leg");
        last = *it;
    }
    const auto beach = chart.destination(from, {}, loaded);
    check(beach.x < -23 && beach.x > from.x && chart.room(beach) >= loaded.approach(),
          "stop on the approach side of an unsafe goal");

    // A gap in a continuous shoal admits the narrow boat only.
    chart.survey([](V p) { return std::abs(p.x) < 10 && std::abs(p.y) >= 6 ? 0.f : -8.f; });
    chart.update(cruiser, 0);
    auto wide = cruiser;
    wide.halfBeam = 5.f;
    check(chart.route(from, to, cruiser).size() == 1, "beam fits the channel");
    check(chart.destination(from, {}, cruiser) == V(0), "stop inside an aligned channel");
    check(chart.route(from, to, wide).empty(), "no route through an undersized gap");
    check(!chart.clear({0, 0}, {0, 10}, cruiser.halfBeam), "blocked on the beam");
    chart.survey([](V p) { return p.x >= 90 ? 0.f : -8.f; });
    chart.update(cruiser, 0);
    auto longBoat = cruiser;
    longBoat.halfLength = 14;
    check(chart.passage(from, to, cruiser) && !chart.passage(from, to, longBoat), "bow overhang");
    check(!chart.passage(to, from, longBoat), "stern overhang");
    pilot.configure(loaded, 0, from);
    pilot.order(to, from);
    pilot.stop();
    check(!pilot.destination() && pilot.steer({}, 0).throttle == 0, "stop cancels the detour");

    // Heading into a bank when the player hands over the helm.
    pilot.survey([](V p) { return p.x >= 10.f ? 0.f : -8.f; });
    pilot.configure(cruiser, 0, {});
    pilot.order({0, 60});
    boat = {{}, glm::radians(90.f), 0};
    check(pilot.steer(boat, 0).throttle < 0 && pilot.destination(), "back away before turning");
    boat.position.x = -12;
    check(pilot.steer(boat, 0).throttle > 0 && pilot.destination(), "resume course after retreat");

    const Archipelago sea(16000);
    check(sea.islands.size() == 260 && sea.islandAt(-1, 0) < 0 && sea.islandAt(8, 0) < 0,
          "home and out-of-bounds sectors have no generated island");
    for (int i = int(keys.size()); i < int(sea.islands.size()); ++i) {
        const auto cell = glm::ivec2(glm::floor(sea.islands[i].centre / 1000.f));
        check(sea.islandAt(cell.x, cell.y) == i, "sector lookup finds its island");
    }

    // The shallow patch straddles four navigation tiles. Its depth must be
    // reclassified on a draft change even when no scene geometry exists.
    chart.survey([](V) { return -12.f; });
    const V shoal(2048, 0), west(1500, 0), east(2600, 0);
    int queries = 0;
    chart.extend(sea.radius, [&](V origin, int step, int side, float cutoff, std::vector<float>& d) {
        ++queries;
        if (-1.6f < cutoff) return;
        d.assign(side * side, -200.f);
        for (int z = 0; z < side; ++z)
            for (int x = 0; x < side; ++x)
                if (glm::distance(origin + V(x, z) * float(step), shoal) < 23.f)
                    d[z * side + x] = 0.f;
    });
    chart.update(cruiser, 0);
    check(queries == 0 && chart.passage(west, east, cruiser), "distant soundings are lazy");
    const int first = queries;
    check(first > 0 && chart.passage(west, east, cruiser) && queries == first, "reuse the chart tiles");
    chart.update(loaded, 0);
    check(!chart.passage(west, east, loaded), "loaded boat cannot cross a tile corner shoal");
    const auto detour = chart.route(west, east, loaded);
    check(detour.size() > 1 && detour.front() == east, "long route avoids a distant shoal");
    last = west;
    for (auto it = detour.rbegin(); it != detour.rend(); ++it) {
        check(chart.passage(last, *it, loaded), "coarse search still checks the entire leg");
        last = *it;
    }
    chart.update(loaded, .9f);
    check(chart.passage(west, east, loaded), "tide invalidates distant clearance tiles");
    return failures != 0;
}
