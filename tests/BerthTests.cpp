#include "Berth.h"
#include "WarpGuide.h"

#include <array>
#include <cstdio>

int main() {
    using namespace demo::harbour;
    int failed = 0;
    const auto check = [&](bool ok, const char* message) {
        if (!ok) {
            std::fprintf(stderr, "Berth clearance failed for %s\n", message);
            ++failed;
        }
    };
    const Berth sport{0, {-2294, -2794.55f}, -90, {1.88f, 6.7f}, {2.09f, 7.73f}};
    Berth jet{9, {-2294, -2802.56f}, 90, {1.16f, 2.77f}, {1.20f, 2.90f}};
    const auto clear = [](const Berth& a, const Berth& b) { return clearToMoor(a, {}, std::array{b}); };
    check(sport.solid() == sport.alongside, "the bathing step");
    check(clear(jet, sport) && clear(sport, jet), "opposite sides of a pier");
    check(clear(sport, sport), "returning to the same boat");
    jet.at = sport.at;
    check(!clear(jet, sport), "the occupied berth");
    jet.at.x += 12.5f;
    check(!clear(jet, sport), "overhangs and drives end to end");
    jet.at.x += .2f;
    check(clear(jet, sport), "two metres clear end to end");
    jet.at = sport.at + glm::vec2(0, 4.4f);
    check(clear(jet, sport), "one metre between beams");
    jet.yaw = 0;
    check(!clear(jet, sport), "the same centres with a boat across the berth");
    jet.yaw = 32.f;
    jet.at = sport.at + glm::vec2(10.5f, 5.3f);
    check(!clear(jet, sport) && !clear(sport, jet), "overlapping corners on a diagonal");
    jet.at = sport.at + glm::vec2(11.7f, 6.f);
    check(clear(jet, sport) && clear(sport, jet), "a diagonal separation on the smaller boat's axis");
    jet.at = sport.at + glm::vec2(0, -8.f);
    jet.alongside = {};
    check(jet.solid() == jet.half && !clear(jet, sport), "swinging at anchor");
    check(!clearToMoor(sport, std::array{jet}, {}), "a reset berth");
    const Berth plane{7, sport.at + glm::vec2(0, 13.f), 15, {1.37f, 2.45f}};
    check(!clear(sport, plane), "a floatplane wing");

    // Recorded leads in the pier frame, first on the low Jet 190 quarter
    // and then on an Angler spring. Check the three tangents in yard.hlsl.
    const demo::bay::WarpGuide guide{1.42f,
                                     2.9f,
                                     .0105f,
                                     .175f,
                                     {{{1.679f, 1.01f}, {1.771f, .9485f}, {1.833f, .919f}}},
                                     {1.799f, 1.867f, .143f, .899f},
                                     {1.862f, 2.09f, .1405f, .884f}};
    const auto offset = [](glm::vec4 bend, float t) {
        return bend.w < -.5f ? std::min({t * bend.x, (1.f - t) * bend.y, bend.z * t - 1.f - bend.w}) : 0.f;
    };
    const glm::vec3 eye(1.2614f, 1.169f, 1.61548f), quarter(-5.17017f, -1.36961f, .90527f);
    const auto low = guide.bend(eye, quarter);
    const auto height = [&](float t) { return eye.y + t * quarter.y - guide.sag * t * (1.f - t) + offset(low, t); };
    check(offset(low, 0) == 0.f && offset(low, 1) == 0.f, "fixed ends on a moving hull");
    check(height(.17f) > .96f && height(.24f) > .929f, "over the waling and rubbing strip");
    check(height(.45f) < .70f, "no unsupported bend past the edge");
    check(guide.bend(eye, {0, .2f, .99f}) == glm::vec4(0), "clear lead from a higher cleat");
    const glm::vec3 spring(1.26992f, 1.169f, 1.64844f), run(-3.25366f, -.65185f, 1.06494f);
    const auto across = guide.bend(spring, run);
    const auto corner = guide.exit(spring, run, guide.rubber, true);
    check(corner > .385f && corner < .421f && offset(across, corner) > .03f, "bearing on the round fender");
    check(guide.exit({.3f, 1.169f, 1.67f}, {0, -.7f, 1.f}, guide.rubber, true) == 0.f,
          "missing the fender to one side");
    return failed ? 1 : 0;
}
