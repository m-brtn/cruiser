#include "PortNight.h"

#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>
#include <quench/weather/Weather.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>

namespace demo::bay {
namespace {
struct Header {
    char magic[8];
    std::uint32_t print;
    std::int32_t lowX, lowZ, tilesX, tilesZ, layers, count;
    std::int32_t landX, landZ, landWide, landDeep;
    std::uint32_t body, land;
    std::int32_t lamps;
    float reach;
};
static_assert(sizeof(Header) == 68 && std::endian::native == std::endian::little);
constexpr int kLayers = 14, kCorners = PortNight::side + 1;

class Bits {
public:
    explicit Bits(std::span<const std::uint8_t> bytes) : m_bytes(bytes) {}
    std::uint32_t take(int n) {
        fill();
        const auto out = std::uint32_t(m_word >> (64 - n));
        m_word <<= n, m_left -= n;
        return out;
    }
    std::uint32_t rice(int k) {
        fill();
        const int ones = std::min(std::countl_one(m_word), 15);
        const int used = ones < 15 ? ones + 1 : ones;
        m_word <<= used, m_left -= used;
        if (ones == 15) return take(8);
        return std::uint32_t(ones) << k | (k ? take(k) : 0u);
    }
    bool over() const { return m_past > 8; } // read past the end: eight bytes at most wait in the word

private:
    void fill() {
        for (; m_left <= 56; m_left += 8) {
            if (m_at < m_bytes.size()) m_word |= std::uint64_t(m_bytes[m_at++]) << (56 - m_left);
            else ++m_past;
        }
    }
    std::span<const std::uint8_t> m_bytes;
    std::size_t m_at = 0;
    std::uint64_t m_word = 0;
    int m_left = 0, m_past = 0;
};

// A plane of values, each after the left, the upper and the upper left one.
void unpack(Bits& bits, std::uint8_t* out, int wide, int deep) {
    for (int y = 0; y < deep; ++y) {
        auto* row = out + y * wide;
        const auto* up = row - wide;
        const int k = int(bits.take(3));
        for (int x = 0; x < wide; ++x) {
            const int a = x ? row[x - 1] : y ? up[0] : 0, b = y ? up[x] : a, c = y ? up[x ? x - 1 : 0] : a;
            const int guess = c >= std::max(a, b) ? std::min(a, b) : c <= std::min(a, b) ? std::max(a, b) : a + b - c;
            const auto off = bits.rice(k);
            row[x] = std::uint8_t(guess + (off & 1 ? -int(off + 1) / 2 : int(off / 2)));
        }
    }
}

float lux(float code) { return PortNight::most * code * code * code; }
} // namespace

float PortNight::layer(float y) {
    const float t = (y - .2f) / 1.3f;
    return std::clamp(std::min({t, 3.f + t / 2.f, 6.f + t / 4.f, 9.f + t / 8.f}), 0.f, kLayers - 1.f);
}

quench::Result<PortNight> PortNight::parse(std::span<const std::uint8_t> file) {
    Header h;
    if (file.size() < sizeof h) return quench::Error{"no light field"};
    std::memcpy(&h, file.data(), sizeof h);
    const auto within = [](std::int32_t n, int most) { return n > 0 && n <= most; };
    const bool sane = !std::memcmp(h.magic, "LIGHTS03", 8) && h.layers == kLayers && within(h.tilesX, 256) && within(h.tilesZ, 256) &&
                      within(h.count, 65534) && within(h.landWide, 1280) && within(h.landDeep, 1280) && h.lamps >= 0 && h.lamps < 1000 &&
                      file.size() == sizeof h + sizeof(Lamp) * std::size_t(h.lamps) + 4 * std::size_t(h.count) + h.body + h.land;
    if (!sane) return quench::Error{"not a light field of this version"};
    const auto lights = file.subspan(sizeof h, sizeof(Lamp) * std::size_t(h.lamps));
    const auto numbers = file.subspan(sizeof h + lights.size(), 4 * std::size_t(h.count));
    Bits body(file.last(h.body + h.land).first(h.body)), land(file.last(h.land));
    PortNight out;
    out.low = {h.lowX, h.lowZ};
    out.tiles = {h.tilesX, h.tilesZ};
    out.count = h.count;
    const int cells = kLayers * h.tilesX * h.tilesZ, rows = (cells + width - 1) / width;
    out.height = rows + (h.count + across) / across * kCorners;
    out.texels.resize(std::size_t(width) * std::size_t(out.height));

    // Where each tile lies. A layer without one takes the nearest of its column, of two the lower. The bake has left out only what
    // no face misses.
    std::vector<std::uint16_t> places(std::size_t(cells), 0);
    for (int i = 0; i < h.count; ++i) {
        std::uint32_t cell;
        std::memcpy(&cell, numbers.data() + 4 * std::size_t(i), 4);
        if (cell >= std::uint32_t(cells)) return quench::Error{"a light field with a tile out of place"};
        places[cell] = std::uint16_t(i + 1);
    }
    const int floor = h.tilesX * h.tilesZ;
    const auto nearest = [&](int cell) -> unsigned {
        for (int off = 0; off < cells; off += floor)
            for (const int other : {cell - off, cell + off})
                if (other >= 0 && other < cells && places[std::size_t(other)]) return places[std::size_t(other)];
        return 0;
    };
    for (int i = 0; i < cells; ++i) {
        const unsigned here = nearest(i), above = i + floor < cells ? nearest(i + floor) : here;
        out.texels[std::size_t(i)] = {here & 255, here >> 8, above & 255, above >> 8};
    }

    std::array<std::uint8_t, 8 * kCorners * kCorners> planes;
    for (int i = 1; i <= h.count; ++i) {
        for (int p = 0; p < 8; ++p) unpack(body, planes.data() + p * kCorners * kCorners, kCorners, kCorners);
        auto* corner = out.texels.data() + (rows + i / across * kCorners) * width + i % across * 2 * kCorners;
        for (int y = 0; y < kCorners; ++y)
            for (int x = 0; x < kCorners; ++x) {
                const auto value = [&](int p) { return planes[std::size_t((p * kCorners + y) * kCorners + x)]; };
                const auto share = [&](int p) { return std::uint8_t((value(p) * 255 + 15) / 31); };
                corner[y * width + x] = {value(0), value(2), value(4), share(6)};
                corner[y * width + kCorners + x] = {value(1), value(3), value(5), share(7)};
            }
    }
    out.land = {{h.landX, h.landZ}, {h.landWide, h.landDeep}, std::vector<std::uint8_t>(std::size_t(h.landWide) * std::size_t(h.landDeep))};
    unpack(land, out.land.code.data(), h.landWide, h.landDeep);
    if (body.over() || land.over()) return quench::Error{"a light field that breaks off"};
    out.lamps.resize(std::size_t(h.lamps));
    std::memcpy(out.lamps.data(), lights.data(), lights.size());
    out.reach = h.reach;
    return out;
}

std::shared_ptr<PortNight> PortNight::load(std::string_view folder) {
    const auto path = std::string(folder) + "/" + std::string(folder) + ".light";
    const auto file = quench::fs::readAsset(path);
    if (!file) return {};
    auto field = parse({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
    if (!field) {
        quench::log::error("demo", "{}: {}", path, field.error());
        return {};
    }
    return std::make_shared<PortNight>(std::move(*field));
}

float PortNight::Light::on(glm::vec3 n) const {
    return std::max(0.f, glm::dot(plus - minus, n)) + glm::dot(n * n, glm::min(plus, minus));
}

glm::vec3 PortNight::colour(float warm) { return glm::mix(glm::vec3(.827f, 1.031f, 1.199f), glm::vec3(1.792f, .842f, .233f), warm); }

PortNight::Light PortNight::read(glm::vec3 place) const {
    const auto cell = glm::vec2(place.x, place.z) - low, tile = glm::floor(cell / float(side));
    if (glm::any(glm::lessThan(tile, glm::vec2(0))) || glm::any(glm::greaterThanEqual(tile, glm::vec2(tiles)))) return {};
    const float k = std::min(layer(place.y), kLayers - 1.001f);
    const int cells = kLayers * tiles.x * tiles.y, rows = (cells + width - 1) / width;
    const auto entry = texels[std::size_t((int(k) * tiles.y + int(tile.y)) * tiles.x + int(tile.x))];
    const auto local = cell - float(side) * tile, whole = glm::min(glm::floor(local), glm::vec2(side - 1)), part = local - whole;
    const auto sample = [&](int number, int beside) {
        const int x = number % across * 2 * kCorners + beside * kCorners + int(whole.x), y = rows + number / across * kCorners + int(whole.y);
        const auto texel = [&](int dx, int dy) { return glm::vec4(texels[std::size_t((y + dy) * width + x + dx)]) / 255.f; };
        return glm::mix(glm::mix(texel(0, 0), texel(1, 0), part.x), glm::mix(texel(0, 1), texel(1, 1), part.x), part.y);
    };
    const int lower = entry.x + 256 * entry.y, upper = entry.z + 256 * entry.w;
    const auto a = glm::mix(sample(lower, 0), sample(upper, 0), glm::fract(k)), b = glm::mix(sample(lower, 1), sample(upper, 1), glm::fract(k));
    return {.plus = {lux(a.x), lux(a.y), lux(a.z)}, .minus = {lux(b.x), lux(b.y), lux(b.z)}, .warm = a.w, .small = b.w};
}

float PortNight::around(glm::vec3 foot, glm::vec3 half, float angle) const {
    const float c = std::abs(std::cos(glm::radians(angle))), s = std::abs(std::sin(glm::radians(angle)));
    const glm::vec3 size(c * half.x + s * half.z, half.y, s * half.x + c * half.z), middle = foot + glm::vec3(0, half.y, 0);
    std::uint32_t code = 0;
    float warm = 0, sum = 1e-6f;
    for (const auto n : {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1)}) {
        const glm::vec3 wide = n.x != 0 ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0), high = n.y != 0 ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        float mean = 0;
        for (const float a : {-.6f, 0.f, .6f})
            for (const float b : {-.5f, .5f}) {
                const auto light = at(middle + size * (n + a * wide + b * high), n);
                const float on = light.on(n);
                mean += on / 6.f, sum += on, warm += on * light.warm;
            }
        code = code * 16 + std::uint32_t(std::lround(15.f * std::cbrt(std::min(mean / most, 1.f))));
    }
    return float(code * 16 + std::uint32_t(std::lround(15.f * warm / sum)));
}

float PortNight::eye(float exposure, const quench::weather::Weather& weather, glm::vec3 camera, float adaptation) {
    const auto above = weather.sample({camera.x, camera.z});
    const float metre = glm::mix(.0163f, .036f, std::min(3.f * above.type, 1.f));
    const float depth = std::min((weather.cloudTop(above.type) - weather.settings().cloudBase) * metre * (1.f + 1.6f * above.precipitation), 32.6f);
    const float closed = std::pow(weather.coverAbove(camera, 6000.f), 1.2f) * (1.f - 1.f / (1.f + .27f * depth));
    return std::min(1.f, 1.24f / exposure * std::pow(1.f - closed, adaptation));
}
} // namespace demo::bay
