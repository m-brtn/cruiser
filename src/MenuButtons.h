#pragma once

#include "MenuGlass.h"

#include <array>
#include <span>
#include <string_view>

namespace demo::menu {

constexpr float cardRadius = 12.f;
constexpr int kParts = 6;
enum class Kind { Plain, Primary, Exit, Back };

// Hit areas stay at rest while the picture responds to a press.
bool contains(quench::ui::Rect r, glm::vec2 p, float radius);
float unit(glm::vec2 size, bool tall);
float smooth(double t);
quench::ui::Color faded(const quench::ui::Color& c, float alpha);
quench::ui::Color buttonTint(float lit);
glm::vec2 buttonText(quench::ui::Canvas& c, glm::vec2 at, const quench::ui::TextStyle& style,
                     std::string_view label, float align = 0.f);
void arrowIcon(quench::ui::Canvas& c, glm::vec2 at, float s, const quench::ui::Color& ink, float way = 1.f);

// The two-value Settings selector, also used in the map and at the helm.
quench::ui::Rect toggleTrack(quench::ui::Rect row, float u);
void toggle(quench::ui::Canvas& c, quench::ui::Rect track, quench::ui::FontId font, bool on,
            const MenuGlass* glass = nullptr);
void stepButtons(quench::ui::Canvas& c, quench::ui::Rect track, const MenuGlass& glass, bool vertical, bool decrease,
                 bool increase, glm::vec2 cursor);

// One part per value, or two arrows on a narrow row.
struct Option {
    quench::ui::Rect card;
    std::array<quench::ui::Rect, kParts> parts{};
    std::array<float, kParts> hover{};
    int count = 0;
    bool steps = false;
    float from = 0, to = 0;
    float lit = 0;
};

struct Buttons {
    const MenuGlass& glass;
    quench::ui::FontId font;
    float u;
    bool phone;
    bool shadows = true;
    bool outlineFocus = false;

    quench::ui::TextStyle type(float size, const quench::ui::Color& color) const;
    void back(quench::ui::Canvas& c, quench::ui::Rect button) const;
    void draw(quench::ui::Canvas& c, quench::ui::Rect r, std::string_view label, Kind kind,
              float light, float press, std::string_view detail = {}) const;

    struct Style {
        float text, round;
        bool rows, conditions = false, hdr = false, scrubbing = false;
    };
    void choice(quench::ui::Canvas& c, Option& option, Style style, std::string_view label,
                std::string_view current, std::span<const std::string_view> values, int selected,
                const char* off, float slider, quench::ui::Rect& track) const;
};

} // namespace demo::menu
