#pragma once

// All steady lamps of the port as one field of light: the illuminance on a face anywhere near the models, for each way that it
// can look. tools/assets/port_night.py works it out and writes <place>.light beside the plan, shaders/PortNight.hlsli lights the
// finishes of the port with it at night. So every lamp reaches everything at any distance, and the lights of the renderer stay free
// for what moves and for what one sees from close by.
//
// Six irradiances for the faces that look along the axes of the plan, from which the one on any face follows, exactly so for a single
// lamp. Two more values say how warm the light is, from cool LED to sodium, and which part of it comes from the small lamps that burn
// as lights of their own near the eye. Corners stand a metre apart. Layers lie 1.3 m apart at the ground and 10 m at the top of the
// cranes, in such a way that the deck of the cargo quay and every tier of containers read from a single one. Only tiles of
// 16 by 16 m that faces would miss exist. A layer without one takes the nearest of the same column.
//
// The file, little endian:
//   char magic[8] "LIGHTS03", u32 fingerprint of what it was made from
//   i32 low x, low z (m in the plan), tiles in x, tiles in z, layers, number of tiles
//   i32 low x, low z, texels in x, texels in z of the land round the port, on the survey's map of the plants
//   u32 bytes of the tiles, bytes of the land, i32 number of lamps, f32 metres from the eye in which the small ones burn
//   the lamps (Lamp)
//   u32 per tile: (layer * tiles in z + z) * tiles in x + x, rising
//   the tiles: +X -X +Y -Y +Z -Z warm small, each 17 rows of 17 values, and the land
// Each value is less the guess of its neighbours and written in Rice's code: 3 bits of k for a row, then ones up to 15, a zero unless
// there are 15 of them, and k bits, or 8 after 15 ones. An illuminance is stored as the cube root of its share of 400 lx, warm and
// small in steps of 1/31.
#include <quench/core/Result.h>
#include <quench/render/Scene.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_precision.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace quench::weather {
class Weather;
}

namespace demo::bay {
// A rectangle of the survey's map of the plants, 8 m to a texel.
struct Lamplight {
    glm::ivec2 low{0}, size{0};
    std::vector<std::uint8_t> code;
};

class PortNight {
public:
    static constexpr float most = 400.f;  // lx at 255
    static constexpr float gain = .08f;      // the one factor between lux and the light of the scene, set by eye beside photographs
    static constexpr float brightest = 15.f; // light of the scene from white ground at 255 in the map of the plants (shaders/BayLamps.hlsli)
    static constexpr float offset = .3f;  // m from a face to the place where it asks for its light
    static constexpr int side = 16;       // cells of a tile
    static constexpr int across = 60;     // tiles in a row of the atlas
    static constexpr int width = across * 2 * (side + 1);

    static quench::Result<PortNight> parse(std::span<const std::uint8_t> file);
    // Of a place, or nothing where it has none.
    static std::shared_ptr<PortNight> load(std::string_view folder);

    // The lamps that the game lights itself: small ones near the eye, and masts for the sea and what floats on it. Their cones
    // leave the deck out. In the frame of the plan.
    struct Lamp {
        glm::vec3 at, beam; // without a beam it shines all round
        float candela;
        float inner, outer, range;
        float cutoff;       // metres from the eye from where on it is out, half lit from half of that
        float radius;       // of the lamp itself
        float shine, seen;  // candela that an eye on the water sees of it, and how far
        float warm;
    };
    static_assert(sizeof(Lamp) == 60);
    std::vector<Lamp> lamps;
    float reach = 0; // the cutoff of the small lamps

    // Number of a height over the water among the layers, as the shader has it.
    static float layer(float y);

    struct Light {
        glm::vec3 plus{0}, minus{0}; // lx on faces that look along the axes of the plan and against them
        float warm = 0, small = 0;
        float on(glm::vec3 normal) const;
    };
    // Near a face, in the frame of the plan. The shader reads the same texels in the same way.
    Light read(glm::vec3 place) const;
    Light at(glm::vec3 point, glm::vec3 normal) const { return read(point + offset * normal); }
    // The light on a part that stands on its foot, for rays, which cannot read the field (shaders/port_hit.hlsl): its sides that look
    // along the axes of the plan, +X -X +Y +Z -Z, and its warmth, four bits each. Half its size, its turn in degrees.
    float around(glm::vec3 foot, glm::vec3 half, float angle) const;

    // Of a warmth, with a luminance of one.
    static glm::vec3 colour(float warm);
    // How much the lamps count beside the light of the day. That falls by a factor of 2.2 with each degree of the sun, from some
    // 400 lx at sunset to 3.4 lx at six degrees under the horizon (shaders/BayLamps.hlsli has the same).
    static float dusk(bool night, float elevation) { return night ? 1.f : std::min(1.f, std::exp(-.8f * (elevation + 6.f))); }

    // The gain holds for the exposure of a clear night. Under clouds and in the rain the picture is exposed up to four times as long,
    // and what stands under lamps must not burn out for that: they count less by as much. The shaders read the exposure of the frame
    // instead. What the clouds add to the scene's own repeats Clouds::prepare of Quench.
    static float eye(float exposure, const quench::weather::Weather& weather, glm::vec3 camera, float adaptation);

    // What falls on the land round the port, for the map of the plants (GreatBay::lamplight). Coded like the field.
    Lamplight land;

    // The atlas: first a texel for each tile of each layer with the places of that layer and the next, then the tiles, for
    // each the three ways along the axes with the warmth, and beside them the three against the axes with the share of the
    // small lamps. Place 0 is dark.
    quench::render::TextureData texture() const {
        return {.width = width, .height = std::uint32_t(height), .pixels = std::as_bytes(std::span(texels)), .srgb = false, .mipmaps = false, .name = "port.light"};
    }
    glm::vec4 corner() const { return {low, tiles}; } // for the material
    void forget() { texels = {}; }                    // once the texture is on the graphics card

    glm::vec2 low{0};
    glm::ivec2 tiles{0};
    int count = 0;
    int height = 0;
    std::vector<glm::u8vec4> texels;
};
} // namespace demo::bay
