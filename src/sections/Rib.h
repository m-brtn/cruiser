#pragma once

// The Squall 33, a rigid inflatable with a wheelhouse and two Saltwind 400 outboards: where her gear stands, how it moves
// and what her collar does in the water.
#include "OutboardTilt.h"
#include "RadioCord.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace demo {

// Saltwind lists the same places in the tables of her packs (Library/packs/squall-33, saltwind-400) and has the formulas in
// Library/saltwind400_motion.py and hatch_motion.py. There X is starboard, Y forward and Z up from the design water plane,
// with the origin 5.20 m aft of the collar's nose. The body's lies another .74 m aft, near her centre of mass. Everything
// below is in the frame of the hull in the game: X starboard, Y up from the design water plane, Z aft.
struct RibFrame {
    using V = glm::vec3;
    using M = glm::mat4;
    using P = glm::vec2;

    static constexpr float aft = .74f;
    static constexpr V at(float x, float y, float z) { return {x, z, -y - aft}; } // a place of Saltwind's tables
    static constexpr V way(float x, float y, float z) { return {x, z, -y}; }      // a direction
};

struct Rib : RibFrame {
    // Origins of the packs in the cooked models: draw a member at minus these.
    static constexpr V packOrigin{0, .560415f, .037732f}, origin = packOrigin + V(0, 0, aft);
    static constexpr V engineOrigin{0, .810719f, -4.750895f + aft};

    // ---- members

    enum Member {
        PortLever, StarboardLever, Door, Lid, LidBar,
        PortWiperArm, StarboardWiperArm, PortWiperLink, StarboardWiperLink, PortWiperBlade, StarboardWiperBlade,
        PortSash, StarboardSash, PortSlide, StarboardSlide, PortSide, StarboardSide, PortScreen, StarboardScreen,
        PortKey, StarboardKey, Cord, Windlass, Anchor, Chain, PortHarness, StarboardHarness,
        // One of each for either engine, port first.
        Pedestal, Head = Pedestal + 2, Rams = Head + 2, Rods = Rams + 2, Leg = Rods + 2, Screw = Leg + 2,
        Members = Screw + 2
    };
    static constexpr std::array<std::string_view, Members> names{
        "squall-33-lever-port", "squall-33-lever-stbd", "squall-33-door", "squall-33-hatch", "squall-33-hatch-handle",
        "squall-33-wiper-arm-port", "squall-33-wiper-arm-stbd", "squall-33-wiper-link-port", "squall-33-wiper-link-stbd",
        "squall-33-wiper-blade-port", "squall-33-wiper-blade-stbd", "squall-33-sash-port", "squall-33-sash-stbd",
        "squall-33-slide-port", "squall-33-slide-stbd", "squall-33-side-port", "squall-33-side-stbd",
        "squall-33-screen-port", "squall-33-screen-stbd", "squall-33-key-port", "squall-33-key-stbd",
        "squall-33-radio-cord", "squall-33-windlass", "squall-33-anchor", "squall-33-chain",
        "squall-33-harness-port", "squall-33-harness-stbd",
        "saltwind-400-mount", "saltwind-400-mount", "saltwind-400-head", "saltwind-400-head",
        "saltwind-400-ram", "saltwind-400-ram", "saltwind-400-rod", "saltwind-400-rod",
        "saltwind-400-drive", "saltwind-400-drive", "saltwind-400-prop-left", "saltwind-400-prop",
    };
    // The keys and the lead of the radio are too small for the farthest cut.
    static constexpr int levels(int member) { return member >= PortKey && member <= Cord ? 3 : 4; }
    static constexpr bool engine(int member) { return member >= Pedestal; }
    // Light comes through the panes. Their frames are in the same members, and the hull's posts stand beside them.
    static constexpr bool pane(int member) { return member >= PortSide && member <= StarboardScreen; }

    // ---- the two engines

    static constexpr std::array sides{-.335f, .335f};
    // Offsets (up, aft) from the tilt tube as in OutboardTilt, angles from the leg upright.
    static constexpr V tube = at(0, -4.348f - .0162f, .291f + .1215f);
    static constexpr float kingpin = .042f, lean = .05759587f;  // aft of the tube, and how far its top leans aft
    static constexpr P foot{-.3465f - .1215f, .0600f - .0162f}, head{.0054f - .1215f, .1813f - .0162f};
    static constexpr float down = -.10821041f, up = 1.11701072f; // the stops: -6.2 and 64 degrees
    static constexpr float limit = up - down;                    // of OutboardTilt::angle, which counts from the lower stop
    static constexpr float lock = .46076692f;                    // 26.4 degrees
    static constexpr V hub = at(0, -4.961f, -.556f), intake = at(0, -4.670f, -.438f);
    static constexpr V flank = hub + V(0, .007f, -.24f);         // middle of the lower unit's side
    static constexpr float diameter = .381f;
    static constexpr float idle = 650.f, rated = 6600.f;

    static M about(V p, const M& turn) { return glm::translate(glm::translate(M(1), p) * turn, -p); }
    static M turn(V p, V axis, float angle) { return about(p, glm::rotate(M(1), angle, axis)); }

    // Both engines are modelled on the centreline. The whole head steers on its pedestal and the engine tilts inside the
    // head: the other way round than on the engines with clamp brackets (OutboardTilt::engine).
    static M steered(float x, float steer) {
        const V axis(0, std::cos(lean), std::sin(lean));
        return glm::translate(M(1), V(x, 0, 0)) * turn(tube + V(0, 0, kingpin), axis, steer);
    }
    static M raised(float x, float tilt, float steer) { return steered(x, steer) * turn(tube, V(1, 0, 0), -(tilt + down)); }
    // Lean of the cylinders from upright.
    static float cylinder(float a) {
        const P d = OutboardTilt::turn(head, a) - foot;
        return std::atan2(d.y, d.x);
    }
    struct Gear {
        M rams, rods;
    };
    static Gear gear(float x, float tilt, float steer) {
        const float a = tilt + down, r = cylinder(a) - cylinder(0);
        const M frame = steered(x, steer), roll = glm::rotate(M(1), r, V(1, 0, 0));
        const auto pin = [](P p) { return tube + V(0, p.x, p.y); };
        const P now = OutboardTilt::turn(head, a);
        return {frame * about(pin(foot), roll), frame * glm::translate(glm::translate(M(1), pin(now)) * roll, -pin(head))};
    }
    // The screw to port is the mirror image of the one to starboard and turns against it.
    static M screw(const M& leg, int engine, float phase) {
        return leg * turn(hub, V(0, 0, 1), engine == 0 ? -phase : phase);
    }

    // The share of the rated revs that an engine can hold against its propeller at this way (m/s in the direction of the
    // push): the propeller law of BoatDynamics solved for the revs. Fitted to 60 to 63 knots and to measured starts of boats
    // of her class (estimates). At rest that is about half the revs, as on a real engine held by its propeller.
    static constexpr float screwThrust = 42000.f, screwPitch = 38.f; // N at rest at rated revs, m/s without slip
    static constexpr float pull = 9600.f, fade = 100.f;              // N at rest, m/s at which that would end
    static constexpr float slow = .30f;                              // of the lever beyond the trim range: 2000 rpm
    static constexpr float stern = .22f;                             // and astern
    static float revs(float way) {
        const float slip = .5f * way / screwPitch;
        return std::min(1.f, slip + std::sqrt(slip * slip + pull * std::clamp(1.f - way / fade, 0.f, 1.f) / screwThrust));
    }

    // The rigging hoses leave the walls of the well high on their own sides and both reach the starboard front corner of
    // their cowl, so they are no mirror images.
    struct Hose {
        V seat, out, plug, back;
        P reach;
    };
    static constexpr std::array<Hose, 2> hoses{{{at(-.65185f, -4.0458f, .47895f), way(.905766f, .176735f, -.385167f),
                                                 at(-.185f, -4.389f, .515f), way(0, .860129f, -.510077f), {.32f, .28f}},
                                                {at(.65185f, -4.0458f, .47895f), way(-.905766f, .176735f, -.385167f),
                                                 at(.485f, -4.389f, .515f), way(0, .860129f, -.510077f), {.27f, .2f}}}};
    static std::array<M, OutboardTilt::bones> hosePose(int i, float tilt, float steer) {
        struct Rest {
            float length;
            OutboardTilt::Sleeve::Joints joints;
        };
        // The model shows the leg upright, amidships.
        static const std::array<Rest, 2> rest = [] {
            std::array<Rest, 2> all;
            for (int k = 0; k < 2; ++k) {
                all[k].length = OutboardTilt::Sleeve::measure(ends(k, -down, 0), hoses[k].reach);
                all[k].joints = OutboardTilt::Sleeve::along(ends(k, -down, 0), hoses[k].reach, all[k].length);
            }
            return all;
        }();
        return OutboardTilt::Sleeve::carried(rest[i].joints,
                                             OutboardTilt::Sleeve::along(ends(i, tilt, steer), hoses[i].reach, rest[i].length));
    }
    static OutboardTilt::Sleeve::Ends ends(int i, float tilt, float steer) {
        const auto& h = hoses[i];
        const M leg = raised(sides[i], tilt, steer);
        return {h.seat, h.out, V(leg * glm::vec4(h.plug - V(sides[i], 0, 0), 1)), glm::mat3(leg) * h.back};
    }

    // ---- the helm

    static constexpr V wheel = at(.618f, .591f, .995f), column = way(0, -.857167f, .515038f);
    static constexpr float wheelTurn = 2.35f;
    static constexpr V levers = at(.879f, .4426f, .9754f);
    static constexpr float ahead = .92f, astern = .55f; // rad from neutral to the end of the levers' way
    static constexpr V chart = at(.60f, .955f, 1.20f);

    static M lever(float command) { return turn(levers, V(1, 0, 0), command > 0 ? -ahead * command : -astern * command); }

    // The eyes of whoever stands at the wheel, as far behind it as at the other helms (43 to 59 cm).
    static constexpr V eye = wheel + V(-.018f, .66f, .52f);
    static constexpr V overview{0, 1.62f, .10f};

    // The room under her roof, open aft: the box in which an eye stands in the shade of the house.
    static bool inside(V p) { return std::abs(p.x) < .93f && p.y > .0f && p.y < 1.95f && p.z > -2.1f && p.z < 1.1f; }

    // ---- the collar

    // Short cylinders of a side, from the centre of mass to starboard. They push only where they are in the water, so on the
    // plane the collar does nothing while she runs upright. Its form is the prototype's, lift and friction are estimates.
    struct Tube {
        V centre;
        float length;
    };
    static constexpr float tubeRadius = .2675f;
    static constexpr std::array tubes{Tube{{1.031f, .402f, -3.54f}, 1.8f}, Tube{{1.144f, .262f, -1.64f}, 2.0f},
                                      Tube{{1.147f, .228f, .46f}, 2.2f}, Tube{{1.147f, .228f, 2.81f}, 2.5f}};
    static constexpr float collarLength() {
        float sum = 0;
        for (const auto& tube : tubes) sum += tube.length;
        return sum;
    }
};

// The sliding hatch in her roof. It is worked by hand: the bar swings down and aft and lifts the lid off its seal, the lid
// runs aft on its rails, the bar swings forward again and locks it. Shutting is the same way back.
struct RoofHatch {
    using V = glm::vec3;
    using M = glm::mat4;

    static constexpr float time = 3.2f, gather = .3f; // s each way, s to turn round on the way
    static constexpr V origin = Rib::at(0, .904f, 1.977528f);
    static constexpr V aft = Rib::way(0, -.99885f, .047945f), up = Rib::way(0, .047945f, .99885f);
    static constexpr float pivotX = .1137f, pivotZ = -.0142f; // of the bar's cranks in the lid
    static constexpr float cam = .0060f, free = glm::pi<float>();
    static constexpr float vent = .1057f, travel = .6118f, heel = .8396f;
    static constexpr float rise = .0077f, rampFrom = .0004f, rampTo = .0112f, rest = .0050f;

    bool open = false; // the crew's wish
    float share = 0;   // of the way
    float rate = 0;

    bool moving() const { return open ? share < 1 : share > 0; }
    void place(float to) {
        share = glm::clamp(to, 0.f, 1.f);
        open = share > .5f;
        rate = 0;
    }
    void advance(float dt) {
        if (!moving()) {
            rate = 0;
            return;
        }
        const float goal = (open ? 1.f : -1.f) / time;
        if (share == 0 || share == 1) rate = goal;
        rate += glm::clamp(goal - rate, -2 * dt / (time * gather), 2 * dt / (time * gather));
        share = glm::clamp(share + rate * dt, 0.f, 1.f);
    }

    static float way(float s) { return travel * glm::smoothstep(.265f, .790f, s); }
    static float swing(float s) { return free * (glm::smoothstep(0.f, .275f, s) - glm::smoothstep(.785f, 1.f, s)); }
    static float fore(float s) {
        const float lift = cam * (1 - std::cos(swing(s)));
        return way(s) > .5f * vent ? std::max(lift, rest) : lift;
    }
    // The lid, and the bar in it. The identity while it is shut.
    static std::array<M, 2> pose(float s) {
        const float front = fore(s), back = rise * glm::smoothstep(rampFrom, rampTo, way(s));
        const float tip = std::atan2(front - back, heel - pivotX);
        const V pin = origin + pivotX * aft + pivotZ * up, x(1, 0, 0);
        const M lid = glm::translate(M(1), way(s) * aft + front * up) * Rib::turn(pin, x, tip);
        return {lid, lid * Rib::turn(pin, x, -swing(s))};
    }
};

} // namespace demo
