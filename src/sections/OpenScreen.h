#pragma once

// The windscreens of the open boats with a walk-through gate, the Jet 190 and the Bowrider: a wing to each side that
// runs from the gate round the corner to its aft end, and the pane of the gate between them (ScreenGate.h). The ribs
// are those of Saltwind's exported hulls at their first level, the starboard wing. The port one is its mirror image.
// After a change to a screen there write them anew, the unit test `open_screen` compares them with the model.
#include "BentGlass.h"
#include "ScreenGate.h"

#include <array>

namespace demo {

struct OpenScreen {
    using V = glm::vec3;
    using P = glm::vec2;
    using Ribs = std::array<BentGlass::Rib, 31>;

    // Frame of the boat, metres from the design waterline, the bow at -z. From the post of the gate aft.
    static constexpr Ribs jet{{{{.2585f, .9715f, -.9120f}, {.2585f, 1.3320f, -.4760f}},
                               {{.3083f, .9715f, -.9124f}, {.3037f, 1.3318f, -.4747f}},
                               {{.3711f, .9715f, -.9132f}, {.3621f, 1.3312f, -.4712f}},
                               {{.4338f, .9715f, -.9132f}, {.4205f, 1.3301f, -.4656f}},
                               {{.4956f, .9715f, -.9116f}, {.4777f, 1.3286f, -.4585f}},
                               {{.5556f, .9715f, -.9075f}, {.5326f, 1.3266f, -.4502f}},
                               {{.6130f, .9715f, -.9000f}, {.5840f, 1.3240f, -.4410f}},
                               {{.6690f, .9715f, -.8896f}, {.6327f, 1.3213f, -.4310f}},
                               {{.7247f, .9715f, -.8771f}, {.6799f, 1.3186f, -.4200f}},
                               {{.7787f, .9715f, -.8622f}, {.7247f, 1.3153f, -.4077f}},
                               {{.8293f, .9715f, -.8442f}, {.7665f, 1.3111f, -.3940f}},
                               {{.8752f, .9715f, -.8226f}, {.8045f, 1.3055f, -.3789f}},
                               {{.9150f, .9715f, -.7970f}, {.8380f, 1.2980f, -.3620f}},
                               {{.9477f, .9706f, -.7695f}, {.8657f, 1.2892f, -.3468f}},
                               {{.9743f, .9617f, -.7409f}, {.8879f, 1.2796f, -.3341f}},
                               {{.9962f, .9473f, -.7087f}, {.9062f, 1.2686f, -.3198f}},
                               {{1.0148f, .9320f, -.6706f}, {.9226f, 1.2556f, -.3000f}},
                               {{1.0312f, .9196f, -.6238f}, {.9386f, 1.2399f, -.2708f}},
                               {{1.0470f, .9137f, -.5660f}, {.9560f, 1.2210f, -.2280f}},
                               {{1.0617f, .9112f, -.4968f}, {.9752f, 1.1982f, -.1688f}},
                               {{1.0744f, .9066f, -.4181f}, {.9950f, 1.1720f, -.0957f}},
                               {{1.0849f, .9000f, -.3308f}, {1.0144f, 1.1431f, -.0132f}},
                               {{1.0935f, .8915f, -.2359f}, {1.0326f, 1.1124f, .0745f}},
                               {{1.1002f, .8819f, -.1343f}, {1.0488f, 1.0807f, .1630f}},
                               {{1.1050f, .8722f, -.0270f}, {1.0620f, 1.0490f, .2480f}},
                               {{1.1070f, .8628f, .0981f}, {1.0720f, 1.0143f, .3363f}},
                               {{1.1060f, .8545f, .2440f}, {1.0793f, .9752f, .4329f}},
                               {{1.1031f, .8459f, .3967f}, {1.0846f, .9353f, .5302f}},
                               {{1.0994f, .8378f, .5419f}, {1.0884f, .8977f, .6210f}},
                               {{1.0960f, .8308f, .6653f}, {1.0914f, .8658f, .6977f}},
                               {{1.0940f, .8259f, .7530f}, {1.0940f, .8430f, .7530f}}}};
    static constexpr Ribs bowrider{{{{.2585f, 1.0425f, -1.2800f}, {.2585f, 1.4200f, -.8000f}},
                                    {{.3085f, 1.0425f, -1.2802f}, {.3046f, 1.4198f, -.7989f}},
                                    {{.3714f, 1.0425f, -1.2803f}, {.3636f, 1.4192f, -.7956f}},
                                    {{.4344f, 1.0425f, -1.2795f}, {.4227f, 1.4182f, -.7905f}},
                                    {{.4964f, 1.0425f, -1.2770f}, {.4808f, 1.4167f, -.7837f}},
                                    {{.5562f, 1.0425f, -1.2721f}, {.5369f, 1.4146f, -.7755f}},
                                    {{.6130f, 1.0425f, -1.2640f}, {.5900f, 1.4120f, -.7660f}},
                                    {{.6675f, 1.0425f, -1.2532f}, {.6411f, 1.4091f, -.7555f}},
                                    {{.7207f, 1.0425f, -1.2405f}, {.6912f, 1.4061f, -.7439f}},
                                    {{.7718f, 1.0425f, -1.2254f}, {.7393f, 1.4026f, -.7309f}},
                                    {{.8201f, 1.0425f, -1.2073f}, {.7845f, 1.3981f, -.7161f}},
                                    {{.8648f, 1.0425f, -1.1856f}, {.8257f, 1.3924f, -.6992f}},
                                    {{.9050f, 1.0425f, -1.1600f}, {.8620f, 1.3850f, -.6800f}},
                                    {{.9406f, 1.0426f, -1.1339f}, {.8923f, 1.3763f, -.6620f}},
                                    {{.9723f, 1.0440f, -1.1086f}, {.9172f, 1.3667f, -.6462f}},
                                    {{1.0003f, 1.0466f, -1.0797f}, {.9382f, 1.3558f, -.6284f}},
                                    {{1.0250f, 1.0498f, -1.0432f}, {.9567f, 1.3433f, -.6042f}},
                                    {{1.0468f, 1.0531f, -.9947f}, {.9741f, 1.3288f, -.5695f}},
                                    {{1.0660f, 1.0554f, -.9300f}, {.9920f, 1.3120f, -.5200f}},
                                    {{1.0821f, 1.0568f, -.8478f}, {1.0103f, 1.2919f, -.4529f}},
                                    {{1.0946f, 1.0580f, -.7511f}, {1.0278f, 1.2685f, -.3711f}},
                                    {{1.1041f, 1.0590f, -.6425f}, {1.0444f, 1.2431f, -.2787f}},
                                    {{1.1114f, 1.0599f, -.5244f}, {1.0596f, 1.2170f, -.1800f}},
                                    {{1.1172f, 1.0608f, -.3994f}, {1.0732f, 1.1916f, -.0790f}},
                                    {{1.1220f, 1.0616f, -.2700f}, {1.0850f, 1.1680f, .0200f}},
                                    {{1.1251f, 1.0620f, -.1223f}, {1.0947f, 1.1449f, .1259f}},
                                    {{1.1259f, 1.0612f, .0485f}, {1.1026f, 1.1211f, .2437f}},
                                    {{1.1250f, 1.0580f, .2263f}, {1.1088f, 1.0979f, .3638f}},
                                    {{1.1234f, 1.0532f, .3948f}, {1.1138f, 1.0767f, .4763f}},
                                    {{1.1218f, 1.0481f, .5381f}, {1.1177f, 1.0588f, .5716f}},
                                    {{1.1210f, 1.0428f, .6400f}, {1.1210f, 1.0458f, .6400f}}}};
    static constexpr float gate = .235f; // m, half the width of the pane between them

    // The low glass before the open helm of Gale 38, in one piece from the port end to the starboard one. All its ribs
    // lean alike, and its foot follows a parabola. `open_screen` compares it with the model as well.
    static std::array<BentGlass::Rib, 25> flybridge() {
        std::array<BentGlass::Rib, 25> ribs;
        for (int i = 0; i < 25; ++i) {
            const float x = .08025f * float(i - 12);
            const V foot(x, 3.731f, .537f + .0992f * x * x);
            ribs[std::size_t(i)] = {foot, foot + V(0, .307f, .135f)};
        }
        return ribs;
    }
};

} // namespace demo
