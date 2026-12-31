#pragma once

#include "CruiserMenu.h"

#include <algorithm>
#include <array>

namespace demo {

// Traced from the Saltwind side elevations. Keep the bow to the right, and
// leave out railings and rigging that merge with the hull at phone size.
inline void fleetIcon(quench::ui::Canvas& canvas, quench::ui::Rect area, int route, quench::ui::Color ink) {
    using V = glm::vec2;
    const float u = std::min(area.size().x / 100, area.size().y / 48);
    const V origin = area.center() - V(50, 24) * u;
    const auto path = [&]<std::size_t N>(const V(&points)[N], bool closed = false) {
        std::array<V, N> line;
        for (std::size_t i = 0; i < N; ++i) line[i] = origin + points[i] * u;
        if (closed) canvas.polygon(line, menu::faded(ink, .14f));
        canvas.polyline(line, ink, std::max(1.25f, 1.65f * u), closed);
    };

    switch (route) {
    case 0: // Sport Cruiser
        path({{5, 28}, {54, 28}, {92, 24}, {84, 36}, {79, 39}, {10, 39}}, true);
        path({{20, 28}, {26, 19}, {56, 19}, {69, 26}});
        path({{23, 14}, {55, 14}, {60, 16}});
        path({{32, 14}, {32, 9}, {37, 9}});
        path({{37, 19}, {37, 28}});
        path({{55, 33}, {75, 31}});
        break;
    case 5: // Bowrider
        path({{20, 27}, {47, 21}, {80, 20}, {94, 24}, {83, 34}, {74, 37}, {24, 37}}, true);
        path({{42, 22}, {60, 13}, {69, 20}});
        path({{17, 30}, {14, 20}, {7, 20}, {5, 23}, {9, 36}, {14, 36}});
        path({{36, 31}, {67, 29}});
        break;
    case 6: // Motor Yacht
        path({{5, 34}, {11, 29}, {51, 29}, {72, 26}, {94, 26}, {93, 39}, {8, 39}}, true);
        path({{14, 29}, {18, 22}, {61, 22}, {76, 26}});
        path({{25, 22}, {29, 15}, {50, 15}, {59, 22}});
        path({{34, 15}, {39, 8}, {40, 15}});
        path({{29, 34}, {62, 34}});
        break;
    case 7: // Cay 172
        path(
            {{6, 9}, {12, 9}, {19, 17}, {52, 20}, {60, 14}, {73, 14}, {79, 20}, {88, 22}, {88, 27}, {56, 28}, {11, 22}},
            true);
        path({{49, 10}, {79, 10}});
        path({{67, 14}, {67, 20}, {52, 20}});
        path({{93, 16}, {93, 32}});
        path({{47, 27}, {54, 36}});
        path({{76, 27}, {71, 36}});
        path({{33, 36}, {87, 36}, {81, 41}, {40, 41}}, true);
        break;
    case CruiserMenu::jet:
        path({{7, 34}, {29, 27}, {71, 24}, {94, 25}, {83, 36}, {73, 39}, {11, 39}}, true);
        path({{32, 27}, {43, 16}, {61, 25}});
        path({{43, 16}, {35, 9}, {48, 9}, {65, 24}});
        path({{27, 34}, {68, 31}});
        break;
    case CruiserMenu::sloop:
        path({{29, 37}, {72, 35}, {65, 43}, {35, 43}}, true);
        path({{50, 4}, {50, 31}, {34, 31}}, true);
        path({{55, 10}, {67, 30}, {55, 30}}, true);
        break;
    case CruiserMenu::tiki:
        path({{26, 36}, {75, 36}, {68, 41}, {31, 41}}, true);
        path({{51, 9}, {51, 31}, {31, 31}, {40, 6}}, true);
        path({{56, 13}, {70, 31}, {56, 28}}, true);
        path({{35, 45}, {63, 45}});
        break;
    case CruiserMenu::spark:
        path({{11, 28}, {35, 28}, {66, 22}, {90, 29}, {73, 39}, {12, 39}}, true);
        path({{16, 28}, {27, 22}, {22, 16}, {40, 20}, {53, 19}, {63, 13}, {75, 24}});
        path({{63, 13}, {59, 9}, {54, 9}});
        path({{26, 33}, {65, 30}});
        break;
    case CruiserMenu::pilot:
        path({{13, 30}, {57, 30}, {86, 26}, {77, 41}, {15, 41}}, true);
        path({{30, 30}, {33, 18}, {63, 18}, {68, 28}});
        path({{44, 18}, {44, 30}});
        path({{56, 18}, {56, 30}});
        path({{35, 18}, {38, 11}, {51, 11}, {56, 18}});
        path({{40, 11}, {40, 5}, {45, 5}});
        path({{64, 34}, {74, 33}});
        break;
    case CruiserMenu::angler:
        path({{19, 32}, {55, 32}, {91, 24}, {82, 39}, {74, 42}, {22, 42}}, true);
        path({{16, 34}, {13, 26}, {6, 26}, {9, 41}, {14, 41}});
        path({{40, 32}, {44, 16}, {56, 16}, {61, 30}});
        path({{35, 16}, {65, 16}});
        path({{47, 16}, {42, 6}});
        path({{43, 24}, {58, 24}});
        break;
    case CruiserMenu::thunder:
        path({{4, 25}, {60, 22}, {96, 23}, {75, 32}, {67, 34}, {9, 34}}, true);
        path({{14, 24}, {32, 16}, {43, 16}, {56, 22}});
        path({{27, 29}, {62, 28}});
        break;
    case CruiserMenu::squall:
        path({{18, 28}, {62, 28}, {94, 23}, {84, 34}, {74, 39}, {22, 39}}, true);
        path({{14, 31}, {12, 21}, {5, 21}, {8, 37}, {13, 37}});
        path({{36, 28}, {38, 14}, {58, 14}, {68, 27}});
        path({{32, 14}, {38, 14}});
        path({{47, 14}, {47, 28}});
        path({{41, 14}, {41, 8}, {47, 8}});
        path({{29, 33}, {64, 33}, {83, 30}});
        break;
    }
}
} // namespace demo
