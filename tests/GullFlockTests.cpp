#include "GullCoast.h"
#include "GullHarbour.h"

#include <algorithm>
#include <cmath>
#include <iostream>

using namespace demo::gulls;

namespace {
constexpr float tick = 1.f / 120.f;
int failures = 0;
void check(bool ok, const char* message) {
    if (!ok && ++failures < 10) std::cerr << "FAIL " << message << '\n';
}

void approach() {
    Flock flock = harbour::flock();
    Conditions boat{.boat = {124, 41}, .velocity = {-15, 0}, .engine = true};
    int first = -1, last = -1;
    for (int i = 0; i < 240; ++i) {
        boat.boat += boat.velocity * tick;
        const auto before = flock.flushed;
        flock.step(tick, boat);
        if (flock.flushed != before) {
            if (first < 0) first = i;
            last = i;
        }
    }
    check(first >= 0 && last > first + 5, "a passing boat should startle the group in stages");
    check(flock.birds[0].phase >= Bird::Lift && flock.birds[1].phase >= Bird::Lift, "south pier still occupied");
    check(flock.birds[2].phase >= Bird::Lift, "resting neighbour did not follow");
    for (const int high : {3, 4, 9}) check(flock.birds[high].phase == Bird::Settled, "high perch disturbed");

    boat.boat = {84, 40};
    boat.velocity = {};
    for (int i = 0; i < 120 * 180; ++i) {
        flock.step(tick, boat);
        for (auto& b : flock.birds)
            if (b.phase == Bird::Settled)
                check(glm::distance(b.at, glm::vec3(84, 0, 40)) > 9.f, "settled on a boat at the pier");
    }
    check(flock.settledHigh && flock.touchedWater, "missing high or water landings");

    Flock leaving = harbour::flock();
    for (int i = 0; i < 240; ++i)
        leaving.step(tick, {.boat = {124, 41}, .velocity = {15, 0}, .engine = true});
    check(!leaving.flushed, "a boat heading away cleared the pier");
}

void goAround() {
    // A landing on the ridge is interrupted by the bird beside it.
    const auto air = harbour::roofs();
    Flock flock = harbour::flock();
    auto& neighbour = flock.birds[4];
    neighbour.phase = Bird::Alert;
    neighbour.course = {1, 0, 0};
    neighbour.duration = .65f;
    auto& incoming = flock.birds[9];
    incoming.phase = Bird::Approach;
    incoming.at = {-32.66f, 23.35f, 2.13f};
    incoming.heading = {-.6f, 0, .8f};
    incoming.play("Cruise");
    flock.step(tick, {});
    check(incoming.phase == Bird::Roam, "continued landing through a departing neighbour");
    for (int i = 0; i < 120 * 4; ++i) {
        flock.step(tick, {});
        check(incoming.at.y > air.at({incoming.at.x, incoming.at.z}) + 1.f, "descended through a roof on a go-around");
    }
}

void crossing() {
    // A landing occupies the end of its slide before the next bird
    // clears the water. Keep the reservation clear during the run.
    Flock skerry = harbour::flock();
    skerry.birds.resize(2);
    auto& incoming = skerry.birds[0];
    incoming.phase = Bird::Land;
    incoming.site = 45;
    incoming.water = true;
    incoming.course = {0, 0, -1};
    incoming.duration = 2.4f;
    incoming.cruise = 6.f;
    incoming.contact = 1.1f;
    incoming.age = .35f;
    incoming.at = {35.27f, 1.3f, 163.01f};
    auto& leaving = skerry.birds[1];
    leaving.site = 43;
    leaving.at = {34.7f, 0, 173.03f};
    leaving.water = true;
    leaving.play("Float");
    leaving.stay = 0;
    skerry.step(tick, {});
    const auto offset = skerry.site(incoming.site).at - leaving.at;
    check(leaving.phase == Bird::Alert &&
          glm::length(offset - leaving.course * glm::dot(offset, leaving.course)) > 1.f,
          "launch across an occupied landing");

    Flock harbour = harbour::flock();
    auto& passing = harbour.birds[10];
    passing.at = {2.5f, 13.f, 11.f};
    passing.heading = {0, 0, 1};
    passing.goal = {2.5f, 6.f, 80.f};
    // Over the beam or round its tip.
    const auto& jib = harbour.site(3);
    float furthest = 0;
    for (int i = 0; i < 120 * 12; ++i) {
        harbour.step(tick, {});
        const auto d = passing.at - jib.at;
        const float back = -glm::dot(d, jib.out);
        const float aside = glm::length(glm::vec2(d.x + back * jib.out.x, d.z + back * jib.out.z));
        if (back > -.5f && back < 16.f && aside < 1.f) check(passing.at.y > 16.f, "flew through the middle of the crane jib");
        furthest = std::max(furthest, passing.at.z);
    }
    check(furthest > 40.f, "missed the crane crossing");

    // On the same heading the leading bird can break formation to
    // land in a quiet cove, even if the follower is processed first.
    for (int lead : {0, 1}) {
        Flock cove({1, 0}, 42);
        cove.birds.resize(2);
        for (int i = 0; i < 2; ++i) {
            auto& bird = cove.birds[i];
            bird.phase = Bird::Roam;
            bird.play("Glide");
            bird.stay = 0;
            bird.at = {i == lead ? 32.f : 36.f, 8, 0};
            bird.goal = {29, 8, 0};
            bird.course = {1, 0, 0};
            bird.heading = -bird.course;
        }
        cove.step(tick, {});
        check(cove.birds[lead].phase == Bird::Approach && cove.birds[1 - lead].phase == Bird::Roam,
              "circling pair blocked one another or landed together");
    }
}

void clearBow(float wind, float speed, float lane) {
    // A fast approach on the raft's centreline leaves the last bird
    // less than three seconds. Use a generous box round the test hull.
    Flock flock = harbour::flock();
    Conditions boat{.boat = {166, lane}, .velocity = {-speed, 0}, .breeze = wind * glm::vec2(.6f, -.8f), .engine = true};
    while (boat.boat.x > 31.f) {
        boat.boat += boat.velocity * tick;
        flock.step(tick, boat);
        for (const auto& b : flock.birds)
            check(std::abs(b.at.x - boat.boat.x) > 5.5f || b.at.y > 3.5f || std::abs(b.at.z - lane) > 2.1f,
                  "gull still in the path of a planing hull");
    }
}

// Longer, optional trials for changes to the site plan or flight paths.
// Check the bird centres against the measured profiles of the three
// workshop roofs and the two crane beams in the frame of the quay.
void patrol(float wind, bool squalls) {
    Flock f = harbour::flock();
    Conditions c;
    constexpr struct { float front, z, half, eave, rise; } shops[] = {
        {-28, 53, 16, 12.25f, 3.8f}, {-34, 8, 21, 15.85f, 4.7f}, {-30, -40, 15, 12.95f, 3.7f}};
    float closest = 1000.f;
    for (int step = 0; step < 120 * 1800; ++step) {
        const float t = step * tick;
        c.breeze = wind * glm::vec2(std::cos(.2f * t), std::sin(.2f * t));
        if (squalls) {
            c.breakers = c.quiet = step % (120 * 360) < 120 * 180;
        } else {
            c.engine = true;
            c.boat = {96.f + 62 * std::cos(.133f * t), 40 * std::sin(.211f * t)};
            c.velocity = {-62 * .133f * std::sin(.133f * t), 40 * .211f * std::cos(.211f * t)};
        }
        f.step(tick, c);
        for (int i = 0; i < Flock::count; ++i) {
            const auto p = f.birds[i].at;
            for (int j = 0; j < i; ++j) closest = std::min(closest, glm::distance(p, f.birds[j].at));
            if (p.x > 15.f || p.x < -60.f) continue; // the sheds of the harbour end there
            for (const auto& s : shops) {
                const float side = std::abs(p.z - s.z);
                if (p.x < s.front + .3f && side < s.half + .3f)
                    check(p.y > s.eave + s.rise * (1 - side / s.half) + .11f, "crossed a roof");
            }
            for (int index : {3, 19}) {
                const Site& jib = f.site(index);
                const auto d = p - jib.at;
                const float back = -glm::dot(d, jib.out);
                const auto offset = d + back * jib.out;
                if (back >= -.15f && back <= 16.1f && glm::length(glm::vec2(offset.x, offset.z)) < .46f)
                    check(d.y >= -.05f || d.y <= -1.6f, "crossed a crane beam");
            }
        }
    }
    check(closest > .52f, "overlap on patrol");
    std::cout << (squalls ? "Squalls" : "Passing boat") << ", wind " << wind << " m/s, " << f.landed
              << " landings, closest pair " << closest << " m\n";
}

void stances(const Flock& flock) {
    for (int i = 0; i < Flock::count; ++i) {
        const auto& b = flock.birds[i];
        if (b.phase != Bird::Settled || b.water) continue;
        for (int j = 0; j < i; ++j) {
            const auto& other = flock.birds[j];
            if (other.phase == Bird::Settled && !other.water && glm::distance(b.at, other.at) < 2.35f)
                check(glm::dot(b.heading, other.heading) < .85f, "parallel stances in calm air");
        }
    }
}

void group() {
    Flock flock = harbour::flock();
    const auto& group = flock.birds;
    check(group[0].clip == "Perch" && group[1].clip == "Inspect" && group[2].clip == "Rest",
          "identical actions along the edge");
    check(group[0].rate() != group[1].rate() && group[0].surveyOffset != group[1].surveyOffset,
          "synchronised glances");
    stances(flock);
    for (int i = 0; i < 120 * 7; ++i) {
        flock.step(tick, {});
        const auto& birds = flock.birds;
        check(birds[2].clip == "Rest" && birds[4].clip == "Rest", "a resting bird kept getting up");
        check(birds[3].clip != "Rest", "lying down across the crane stays");
        for (int j : {0, 1}) check(glm::distance(birds[j].at, birds[2].at) < 1.2f, "pier group split");
        for (int j : {5, 6, 7, 8}) {
            check(glm::distance(birds[j].at, birds[5].at) < 4.f, "broken raft");
            check(birds[j].waveShare() == 1, "raft lost the local surface");
        }
    }
    check(flock.birds[0].phrase && flock.birds[1].phrase, "missing call and response");
    check(flock.birds[2].phrase == 0, "sleeping caller");

    Flock breeze = harbour::flock();
    breeze.step(tick, {.breeze = {5.f, -1.f}});
    const auto intoWind = glm::normalize(glm::vec3(-5, 0, 1));
    for (int i : {0, 1, 2, 5, 6, 7, 8})
        check(glm::dot(breeze.birds[i].heading, intoWind) > .85f, "not facing into the breeze");

    Flock drift = harbour::flock();
    auto& swimmer = drift.birds[8];
    swimmer.at.x += 1.4f;
    swimmer.heading = {0, 0, 1};
    drift.step(tick, {});
    check(swimmer.clip == "Paddle left", "missing asymmetric paddle stroke");
    for (int i = 0; i < 337; ++i) drift.step(tick, {});
    check(swimmer.heading.x < -.99f && !swimmer.arc, "turn not transferred to the new heading");

    // Disturb just the first neighbour. The others have to see it leave.
    Flock edge = harbour::flock();
    for (int i = 0; i < 3; ++i) edge.birds[i].flightDistance = i == 0 ? 14.f : 10.f;
    for (int i = 0; i < 120 * 3; ++i) edge.step(tick, {.boat = {94, 47}});
    check(edge.flushed == 3, "the alarm did not spread along the pier");
}

void spacing() {
    // Two neighbours just finished paddling into the same current.
    const auto drift = [](float wind, bool quiet) {
        Flock raft = harbour::flock();
        raft.step(tick, {});
        raft.birds = {raft.birds[5], raft.birds[6]};
        for (auto& b : raft.birds) {
            b.heading = {1, 0, 0};
            b.play("Float");
            b.activity = 30;
        }
        for (int i = 0; i < 120 * 8; ++i) {
            const auto before = raft.birds[0].heading;
            raft.step(tick, {.breeze = {-wind, 0}, .quiet = quiet});
            check(glm::distance(raft.birds[0].heading, before) < .121f * tick, "abrupt turn while floating");
        }
        return glm::dot(raft.birds[0].heading, raft.birds[1].heading);
    };
    const float calm = drift(0, false), wind = drift(12, false);
    check(calm < .9f && calm > .75f && wind > .95f && wind < .9999f, "raft lost its separate bearings");
    check(drift(0, true) > .9999f, "sleeping raft turned to look around");

    // Two water runs would meet three metres from the start. Only one
    // bird can use the crossing until the first is clear of the surface.
    Flock pair = harbour::flock();
    pair.step(tick, {});
    pair.birds = {pair.birds[5], pair.birds[6]};
    for (int i = 0; i < 2; ++i) {
        auto& b = pair.birds[i];
        b.at = {74, 0, 31.f + 3.6f * i};
        b.course = b.heading = {.8f, 0, i == 0 ? .6f : -.6f};
        b.age = b.duration = 0;
        b.phase = Bird::Alert;
        b.scared = true;
    }
    for (int i = 0; i < 120 * 3; ++i) {
        pair.step(tick, {});
        check(glm::distance(pair.birds[0].at, pair.birds[1].at) > 1.6f, "birds crossed on the water run");
    }
    check(pair.flushed == 2, "one bird never left the raft");

    // A lookout is more than four metres away at the start of the flare
    // but will be right beside the incoming bird on the pier.
    Flock edge = harbour::flock();
    edge.step(tick, {});
    edge.birds = {edge.birds[0], edge.birds[2]};
    edge.birds[0].heading = {0, 0, 1};
    auto& next = edge.birds[1];
    const auto& board = edge.site(next.site);
    next.phase = Bird::Approach;
    next.age = next.duration = 2;
    next.surveyOffset = 0;
    next.contact = 1.24f;
    next.cruise = 7;
    next.course = board.out;
    next.at = next.goal = board.at + 4.34f * board.out + glm::vec3(0, 1.9f, 0);
    for (int i = 0; i < 120 * 3; ++i) edge.step(tick, {});
    check(next.phase == Bird::Settled && glm::dot(next.heading, edge.birds[0].heading) < .85f,
          "ignored the neighbour at touchdown");
}

void runway() {
    Flock flock = harbour::flock();
    auto& bird = flock.birds[0];
    std::swap(bird, flock.birds[23]);
    check(bird.site == 20, "north landing missing");
    auto& site = flock.site(bird.site);
    bird.at = site.at;
    bird.play("Perch");
    bird.heading = site.out;
    bird.stay = 0;
    for (int i = 0; i < 120 * 2 && bird.phase != Bird::Lift; ++i) flock.step(tick, {});
    check(bird.clip == "Running takeoff", "missing runway launch");
    for (int i = 1; i <= 132; ++i) {
        flock.step(tick, {});
        const float run = 1.83708327f * bird.scale.z * std::pow(i / 132.f, 1.99202733f);
        check(glm::distance(bird.at, site.at + site.out * run) < .001f, "sliding foot or early release");
    }
    for (int i = 0; i < 12; ++i) flock.step(tick, {});
    check(bird.at.y > site.at.y, "run ended without climbing");
}

void rocks() {
    // In a squall the bird on the spare rock can follow the one below
    // it by a fifth of a second. Their first strokes must clear each other.
    Flock two = harbour::flock();
    two.step(tick, {});
    two.birds.resize(2);
    for (int i = 0; i < 2; ++i) {
        auto& b = two.birds[i];
        b.site = i == 0 ? 34 : 41;
        const auto& s = two.site(b.site);
        check(s.kind == Place::Boulder, "missing launch site");
        b.at = s.at;
        b.course = b.heading = s.out;
        b.phase = Bird::Alert;
        b.age = 0;
        b.duration = .2f * i;
    }
    for (int i = 0; i < 120 * 2; ++i) {
        two.step(tick, {});
        check(glm::distance(two.birds[0].at, two.birds[1].at) > 1.60f, "crossing launches on the skerry");
    }
    check(two.birds[0].airborne() && two.birds[1].airborne(), "no joint departure");

    Flock group = harbour::flock();
    int stones = 0, north = 0, south = 0, small = 0, large = 0;
    bool slim = false, heavy = false, warm = false, cool = false, pale = false, dark = false;
    for (const auto& b : group.birds) {
        const auto kind = group.site(b.site).kind;
        if (kind == Place::Boulder) {
            ++stones;
            check(!b.water && b.at.y > 1, "boulder below the wash");
        }
        if (kind == Place::Pier || kind == Place::Landing) ++(b.at.z < 0 ? north : south);
        slim |= b.scale.y < b.scale.z - .02f;
        heavy |= b.scale.y > b.scale.z + .02f;
        warm |= b.tint.r > b.tint.b + .04f;
        cool |= b.tint.b > b.tint.r + .04f;
        pale |= b.mantle > 1.25f;
        dark |= b.mantle < .75f;
        small += b.scale.z < .97f;
        large += b.scale.z > 1.03f;
        check(b.wingspan() >= 1.3f && b.wingspan() <= 1.6f, "wingspan outside adult range");
    }
    check(stones == 7 && north == 5 && south == 5 && small && large, "missing group or size spread");
    check(slim && heavy && warm && cool && pale && dark, "missing individual builds or tints");
    const auto initial = group.birds;
    for (int i = 0; i < 120 * 7; ++i) group.step(tick, {.boat = {19, 186}, .engine = true});
    check(group.flushed == 7, "the alarm failed to travel along the skerry");
    for (int i = 0; i < Flock::count; ++i) {
        const auto& b = group.birds[i];
        check(b.tint == initial[i].tint && b.scale == initial[i].scale && b.mantle == initial[i].mantle,
              "appearance changed during flight");
        if (initial[i].at.z > 150) check(b.at.z < 190 && b.at.y > 3, "takeoff into the rocks");
    }
}

void weather() {
    const Conditions fine{}, dusk{.sun = 5}, damp{.rain = .5f};
    check(fine.activity() > dusk.activity() && dusk.activity() > 0, "missing twilight");
    check(damp.activity() > 0 && damp.activity() < fine.activity(), "light shower treated as a storm");
    for (const auto& bad : {Conditions{.quiet = true}, Conditions{.breeze = {21, 0}}, Conditions{.rain = .9f}}) {
        Flock night = harbour::flock();
        night.step(tick, bad);
        check(std::count_if(night.birds.begin(), night.birds.begin() + 3,
                            [](const Bird& b) { return b.clip == "Rest"; }) < 3, "no lookout on the pier");
        for (int i = 1; i < 120 * 20; ++i) night.step(tick, bad);
        check(std::ranges::count(night.birds, "Rest", &Bird::clip) >= 5, "no roost");
        for (const auto& b : night.birds)
            check(!b.phrase && b.phase == Bird::Settled, "voluntary flight or call in bad weather");
        int asleep = 0;
        float first = 1, last = 0;
        for (const auto& b : night.birds) {
            if (b.clip != "Rest" || b.rate() >= .03f) continue;
            ++asleep;
            first = std::min(first, b.rate());
            last = std::max(last, b.rate());
        }
        check(asleep >= 5 && last > first, "eyes open or simultaneous waking at the roost");
        auto danger = bad;
        danger.boat = {80, 46};
        for (int i = 0; i < 120 * 4; ++i) night.step(tick, danger);
        check(night.flushed >= 3, "sleeping through an approaching boat");

        Flock sunset = harbour::flock();
        for (int i = 0; i < 120 * 4; ++i) sunset.step(tick, fine);
        const auto at = sunset.birds[10].at;
        sunset.step(tick, bad);
        check(glm::distance(at, sunset.birds[10].at) < .15f, "teleport at dusk");
        for (int i = 0; i < 120 * 100; ++i) sunset.step(tick, bad);
        for (const auto& b : sunset.birds) check(b.phase == Bird::Settled, "still circling after dusk");
    }
}

void breakers() {
    // The swell can outlast the wind. Birds on a ridge can then turn
    // away from the prevailing direction, as they do on the jetty.
    Flock swell = harbour::flock();
    swell.step(tick, {.breakers = true});
    stances(swell);

    const Conditions rough{.breeze = {10, -6}, .quiet = true, .breakers = true};
    Flock sheltered = harbour::flock();
    sheltered.step(tick, rough);
    int moved = 0;
    for (const auto& b : sheltered.birds) {
        const auto& home = sheltered.site(b.site);
        check(!home.exposed() && b.phase == Bird::Settled && (b.water || b.at == home.at),
              "started on an exposed pier");
        if (home.refuge) ++moved;
    }
    check(moved == 17 && !sheltered.flushed, "incomplete storm roost");

    Flock turning = harbour::flock();
    for (int i = 0; i < 120 * 4; ++i) turning.step(tick, {});
    for (int i = 0; i < 120 * 150; ++i) {
        turning.step(tick, rough);
        for (const auto& b : turning.birds) {
            check(glm::distance(b.at, b.last) < .15f, "jump to storm roost");
            if (i > 120 * 4 && b.phase == Bird::Settled)
                check(!turning.site(b.site).exposed(), "came back to an awash perch");
        }
    }
    for (const auto& b : turning.birds) {
        check(b.phase == Bird::Settled, "still in the air two minutes after a squall");
        check(std::ranges::count(turning.birds, b.site, &Bird::site) == 1, "shared storm perch");
    }
    check(turning.flushed == 17, "birds remained on the pier or skerry");
    for (int i = 0; i < 120 * 240; ++i) turning.step(tick, {});
    check(std::ranges::any_of(turning.birds, [&](const Bird& b) { return turning.site(b.site).exposed(); }),
          "unused piers and skerry after the sea fell");
}

void coast() {
    const std::array yard{glm::vec2(2000, 2000)};
    const auto beach = [](glm::vec2 p) { return -.15f * p.x; };
    const auto sea = [](glm::vec2) { return -15.f; };
    const auto cliff = [](glm::vec2) { return 11.f; };
    // Crossing deep water should only survey the new part of the view.
    int soundings = 0;
    Coast channel(7127);
    const auto deep = [&](glm::vec2 p) { ++soundings; return sea(p); };
    channel.visit({80, 2, 70}, yard, deep);
    const int first = soundings;
    soundings = 0;
    channel.visit({130, 2, 70}, yard, deep);
    check(first > 0 && soundings < first / 2 && !channel.active(), "resurveyed a deep channel");
    Coast shore(7127);
    shore.visit({33, 2, 45}, yard, beach);
    check(shore.active(), "no guests off a beach");
    for (const auto& c : shore.coves) {
        if (!c) continue;
        check(c->flock.birds.size() >= 2 && c->flock.birds.size() <= 3, "crowded coast");
        for (const auto& b : c->flock.birds)
            check(b.water && beach(c->at + glm::vec2(b.at.x, b.at.z)) < 0, "raft on dry land");
    }
    auto same = shore.coves;
    shore.visit({62, 1, 120}, yard, beach);
    for (int i = 0; i < Coast::groups; ++i)
        if (same[i]) check(shore.coves[i] && same[i]->at == shore.coves[i]->at, "flickering raft");
    shore.visit({740, 2, 45}, yard, sea, 1000.f);
    check(shore.active(), "dropped the raft in a magnified view");
    shore.visit({1700, 2, 1000}, yard, cliff);
    check(!shore.active(), "birds left behind on a cliff");
    shore.visit({0, 2, 0}, yard, sea);
    check(!shore.active(), "resting group in deep water");

    Conditions route{.boat = {0, 0}, .velocity = {0, 8}, .engine = true};
    float nearest = 999;
    bool called = false;
    Coast storm(7127), rock(7127);
    for (int i = 0; i < 120 * 70; ++i) {
        route.boat += route.velocity * tick;
        rock.step(tick, route, yard, cliff);
        shore.step(tick, route, yard, sea);
        auto squall = route;
        squall.rain = 1;
        storm.step(tick, squall, yard, sea);
        if (!shore.passing) continue;
        const auto& b = *shore.passing;
        called |= b.call == 0;
        nearest = glm::min(nearest, glm::distance(b.at, glm::vec3(route.boat.x, 0, route.boat.y)));
        check(b.at.y > 4 && b.clipTime <= b.age, "low flyby");
    }
    check(shore.crossings == 1 && !shore.passing && nearest < 26, "missing or repeated flyby");
    check(called, "missing flyby call");
    check(!storm.crossings && !rock.crossings, "crossing through a storm or a headland");

    // Follow the crossing with a detached eye. The hull is already
    // out of earshot at the end of the glide. The bird must stay in
    // the frame and make its two contacts with the water.
    Coast follow(7127);
    route.boat = {};
    bool seen = false, landed = false;
    glm::vec3 previous{}, scale{};
    float mantle = 0;
    for (int i = 0; i < 120 * 70; ++i) {
        route.boat += route.velocity * tick;
        follow.step(tick, route, yard, sea);
        if (follow.passing) {
            const auto& b = *follow.passing;
            previous = b.at;
            scale = b.scale;
            mantle = b.mantle;
            seen = true;
        } else if (seen) {
            const auto& end = follow.coves.back();
            if (!end || end->flock.birds.size() != 1) break;
            const auto& b = end->flock.birds.front();
            const auto at = glm::vec3(end->at.x, 0, end->at.y) + b.at;
            check(b.scale == scale && b.mantle == mantle, "bird changed on the way down");
            check(glm::distance(previous, at) < .125f, "jump at the end of a crossing");
            previous = at;
            if (b.phase == Bird::Settled) {
                landed = b.water && b.splashes == 2 && b.at.y == 0;
                break;
            }
        }
        follow.visit(previous + glm::vec3(3, 1, 1), yard, sea);
    }
    check(landed, "a passing bird vanished beside the free camera");
    follow.visit({2000, 3, 2000}, yard, sea);
    check(!follow.active(), "kept a far-off visitor");
}

void islet() {
    // At the western islet a pair stays by the shore while one bird
    // wheels around it. The course home must never cut through the hill.
    for (unsigned key : {7127u, 89122u, 42u, 604u}) {
        Flock cove({1, 0}, key);
        cove.circle({-81, -6}, 124);
        check(cove.birds.size() == 3, "missing islet pair and lookout");
        const auto& b = cove.birds.back();
        float distance = 0;
        for (int i = 0; i < 120 * 180; ++i) {
            cove.step(tick, {.quiet = i > 120 * 14});
            const float radius = glm::length(glm::vec2(b.at.x + 81, b.at.z + 6));
            check(glm::length(b.velocity) < 14.f, "jump over the islet");
            check(radius > 72.f, "cut across the islet");
            if (b.orbit) {
                check(std::abs(radius - 124) < .02f && b.at.y > 9.f, "low islet circuit");
                distance += glm::distance(b.at, b.last);
            }
        }
        check(distance > 110.f && !b.orbit && b.phase == Bird::Settled && b.water, "missing return to the raft");

        Flock dark({1, 0}, key);
        dark.circle({-81, -6}, 124);
        dark.step(tick, {.rain = 1.f});
        const auto& asleep = dark.birds.back();
        check(!asleep.orbit && asleep.clip == "Float" && asleep.at.y == 0, "circling in a squall");
    }
}

void island() {
    // Wherever on a small island the search begins, it finds the middle. A large one has no lookout.
    const glm::vec2 middle(140, -60);
    for (const float size : {60.f, 85.f, 165.f}) {
        const auto ground = [&](glm::vec2 p) { return glm::clamp(.2f * (size - glm::distance(p, middle)), -9.f, 12.f); };
        for (float a = 0; a < 6.28f; a += .4f)
            for (const float off : {0.f, .4f, .8f}) {
                const auto found = demo::gulls::islet(middle + off * size * glm::vec2(std::cos(a), std::sin(a)), ground);
                check(found.has_value() == (size < 100), "wrong size of an island for a lookout");
                if (!found || size > 100) continue;
                check(glm::distance(found->centre, middle) < 9.f, "circuit off the middle of the island");
                check(std::abs(found->radius - size - 24) < 9.f, "circuit too near or too far");
            }
    }
}

void watch() {
    Flock flock = harbour::flock();
    float speed = 0, turn = 0;
    int phrases = 0;
    unsigned callers = 0;
    bool crane = false, shed = false, run = false, bank = false, turned = false;
    for (int i = 0; i < 120 * 600; ++i) {
        const auto before = flock.birds;
        flock.step(tick, {.breeze = {4, -2}});
        int calls = 0;
        for (int n = 0; n < Flock::count; ++n) {
            const auto& b = flock.birds[n];
            const auto& prev = before[n];
            const auto& site = flock.site(b.site);
            speed = std::max(speed, glm::distance(b.at, b.last) / tick);
            if (b.phase >= Bird::Lift) turn = std::max(turn, glm::distance(prev.heading, b.heading) / tick);
            check(std::isfinite(glm::length(b.at)) && b.at.y >= 0, "invalid position");
            check(std::abs(glm::length(b.heading) - 1) < .001f, "invalid heading");
            for (int j = 0; j < n; ++j) {
                check(b.site != flock.birds[j].site, "two gulls reserved the same perch");
                check(glm::distance(b.at, flock.birds[j].at) > .52f, "overlap");
            }
            if (b.phase == Bird::Settled && site.kind != Place::Water)
                check(b.at == site.at, "feet moved off the perch");
            if (b.phase == Bird::Land && b.age >= b.contact && site.kind == Place::Water)
                check(b.at.y == 0 && b.waveShare() == 1, "feet left the sea during the landing slide");
            if (prev.phase == Bird::Land && prev.age >= prev.contact && !prev.water)
                check(glm::dot(b.heading, prev.heading) > .9999f, "spun after landing");
            if (b.phase == Bird::Settled && prev.phase == Bird::Land) {
                crane |= site.kind == Place::Crane;
                shed |= site.kind == Place::Roof;
                turned |= site.kind == Place::Pier && glm::dot(b.heading, -b.course) < .96f;
            }
            run |= b.clip == "Water run";
            bank |= b.clip.starts_with("Bank ");
            if (b.arc) check(std::abs(b.bank) < .001f, "double bank");
            if (b.phase == Bird::Settled && site.kind == Place::Water)
                check(b.clip == "Float" || b.clip.starts_with("Paddle"), "land pose afloat");
            calls += b.call >= 0;
            if (b.phrase != prev.phrase) {
                ++phrases;
                callers |= 1u << n;
                check(b.call >= 0 && b.take != prev.take && prev.quiet <= tick, "repeated call");
            }
        }
        check(calls <= 1, "overlapping phrases");
    }
    check(speed < 16 && turn < 10, "jump or reversal in flight");
    check(flock.landed > 20 && flock.landed < 65 && crane && shed, "missing or excessive flights");
    check(turned, "no turn before settling on the pier");
    check(run && bank, "missing water run or banking clip");
    check(phrases > 8 && phrases < 55 && (callers & (callers - 1)), "chorus too frequent or only one caller");
    std::cout << flock.landed << " landings, " << flock.touchedWater << " on water, " << phrases
              << " phrases, fastest " << speed << " m/s, peak turn " << turn << " rad/s\n";

    Flock dark = harbour::flock();
    for (int i = 0; i < 120 * 90; ++i) dark.step(tick, {.quiet = true});
    for (auto& b : dark.birds) check(!b.phrase && b.phase == Bird::Settled, "night should go quiet");
}
} // namespace

int main(int argc, char** argv) {
    group();
    spacing();
    rocks();
    breakers();
    coast();
    islet();
    island();
    weather();
    runway();
    approach();
    for (float lane : {29.f, 30.f, 31.f, 35.f, -32.f}) {
        clearBow(8.f, 14.f, lane);
        clearBow(28.f, 29.f, lane);
    }
    crossing();
    goAround();
    watch();
    if (argc == 2 && std::string_view(argv[1]) == "--stress") {
        for (float wind : {0.f, 8.f, 16.f, 28.f}) {
            for (float speed : {4.f, 9.f, 14.f, 22.f, 29.f})
                for (int lane = 0; lane < 8; ++lane) {
                    clearBow(wind, speed, 29.f + lane);
                    clearBow(wind, speed, -28.f - lane);
                }
            patrol(wind, false);
        }
        for (float wind : {0.f, 8.f, 12.f, 20.f}) patrol(wind, true);
    }
    if (argc == 2 && std::string_view(argv[1]) == "--sweep") {
        for (int i = 0; i <= 76; ++i) {
            patrol(.25f * i, false);
            patrol(.25f * i, true);
        }
    }
    return failures ? 1 : 0;
}
