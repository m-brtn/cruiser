#pragma once

// Where a bird could stand on a model, and how high the model reaches. The build measures both on the finest level of every
// model that stands on the map (tools/MeasurePerches.h), so a new or changed model needs no list of places.
#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace demo::perch {

struct Spot {
    glm::vec3 at;   // on the surface, in the frame of the model
    float rise = 0; // how far it stands above what lies around it, 0..2.5 m
};

// The top of the model over a square, a side of which is `cell` metres long.
struct Skyline {
    static constexpr std::int16_t none = INT16_MIN; // nothing of the model there
    glm::vec2 low{0};
    float cell = 1;
    glm::ivec2 size{0};
    std::vector<std::int16_t> tops; // in centimetres
    std::optional<float> top(glm::vec2 p) const {
        const glm::ivec2 at(glm::floor((p - low) / cell));
        if (at.x < 0 || at.y < 0 || at.x >= size.x || at.y >= size.y) return {};
        const auto h = tops[std::size_t(at.y) * std::size_t(size.x) + std::size_t(at.x)];
        return h == none ? std::nullopt : std::optional(.01f * float(h));
    }
};

struct Model {
    std::vector<Spot> spots; // the best first
    Skyline skyline;
};
using Models = std::map<std::string, Model, std::less<>>;

inline constexpr const char* path = "strand/perches.bin";
inline constexpr char magic[8] = {'P', 'E', 'R', 'C', 'H', '0', '0', '1'};

inline std::vector<std::uint8_t> write(const Models& models) {
    std::vector<std::uint8_t> out(magic, magic + 8);
    const auto add = [&](const auto& value) {
        const auto* from = reinterpret_cast<const std::uint8_t*>(&value);
        out.insert(out.end(), from, from + sizeof value);
    };
    add(std::uint32_t(models.size()));
    for (const auto& [name, m] : models) {
        add(std::uint32_t(name.size()));
        out.insert(out.end(), name.begin(), name.end());
        add(std::uint32_t(m.spots.size()));
        for (const auto& s : m.spots) add(s);
        add(m.skyline.low), add(m.skyline.cell), add(m.skyline.size);
        for (auto h : m.skyline.tops) add(h);
    }
    return out;
}

inline std::optional<Models> read(std::span<const std::uint8_t> file) {
    std::size_t at = 8;
    bool whole = file.size() > 8 && !std::memcmp(file.data(), magic, 8);
    const auto take = [&](auto& value) {
        whole = whole && file.size() - at >= sizeof value;
        if (whole) std::memcpy(&value, file.data() + at, sizeof value), at += sizeof value;
    };
    std::uint32_t count = 0;
    take(count);
    Models models;
    for (std::uint32_t k = 0; whole && k < count; ++k) {
        std::uint32_t length = 0, spots = 0;
        take(length);
        if (!whole || length > 64 || file.size() - at < length) return {};
        std::string name(reinterpret_cast<const char*>(file.data()) + at, length);
        at += length;
        auto& m = models[name];
        take(spots);
        if (!whole || spots > 4096) return {};
        m.spots.resize(spots);
        for (auto& s : m.spots) take(s);
        take(m.skyline.low), take(m.skyline.cell), take(m.skyline.size);
        const auto size = m.skyline.size;
        if (!whole || size.x < 0 || size.y < 0 || size.x > 4096 || size.y > 4096) return {};
        m.skyline.tops.resize(std::size_t(size.x) * std::size_t(size.y));
        for (auto& h : m.skyline.tops) take(h);
    }
    return whole && at == file.size() ? std::optional(std::move(models)) : std::nullopt;
}

// Something built that stands still: a model by the name under which the build has measured it.
struct Fixture {
    std::string model;
    glm::mat4 pose; // of the model on the map, heights over the water at rest
};
// Something in the way whose model a bird does not use: a boat on its stand, a ship at anchor.
struct Bulk {
    glm::vec3 at, half;
    float yaw = 0;
};

} // namespace demo::perch
