// The light field of the port: one lamp worked out by hand, written as tools/assets/port_night.py writes it and read back as the
// shader reads it, then the installed field against the plan.
#include "PortNight.h"

#include <quench/weather/Weather.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <utility>

using demo::bay::PortNight;

namespace {
int failures = 0;

void check(bool good, const char* what, double value = 0) {
    if (good) return;
    ++failures;
    std::fprintf(stderr, "FAIL %s (%.3f)\n", what, value);
}

class Writer {
public:
    template <class T> void raw(const T& value) {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        out.insert(out.end(), bytes, bytes + sizeof value);
    }
    std::vector<std::uint8_t> out;
};

// Rice's code of the format, with every k that there is.
std::vector<std::uint8_t> pack(const std::vector<std::uint8_t>& values, int wide, int deep) {
    std::vector<bool> bits;
    const auto put = [&](unsigned value, int n) {
        while (n--) bits.push_back(value >> n & 1);
    };
    for (std::size_t plane = 0; plane < values.size(); plane += std::size_t(wide * deep))
        for (int y = 0; y < deep; ++y) {
            const auto at = [&](int i, int j) { return int(values[plane + std::size_t(j * wide + i)]); };
            const int k = (y + int(plane)) % 8;
            put(unsigned(k), 3);
            for (int x = 0; x < wide; ++x) {
                const int a = x ? at(x - 1, y) : y ? at(0, y - 1) : 0, b = y ? at(x, y - 1) : a, c = y ? at(std::max(x - 1, 0), y - 1) : a;
                const int guess = std::clamp(a + b - c, std::min(a, b), std::max(a, b));
                const int off = int(std::int8_t(at(x, y) - guess));
                const unsigned code = unsigned(off < 0 ? -2 * off - 1 : 2 * off), ones = std::min(code >> k, 15u);
                put((1u << ones) - 1, int(ones));
                if (ones < 15) put(0, 1), put(code & ((1u << k) - 1), k);
                else put(code, 8);
            }
        }
    std::vector<std::uint8_t> out((bits.size() + 7) / 8);
    for (std::size_t i = 0; i < bits.size(); ++i) out[i / 8] |= std::uint8_t(bits[i] << (7 - i % 8));
    return out;
}

// The height of a layer: layer() the other way round.
float heightOf(int k) { return .2f + 1.3f * float(std::max({k, 2 * (k - 3), 4 * (k - 6), 8 * (k - 9)})); }

constexpr int kLayers = 14, kSide = PortNight::side + 1;
constexpr glm::vec3 kLamp{20.5f, 15.f, 13.f};
constexpr float kCandela = 6000.f;
const glm::ivec2 low{-16, 32}, tiles{4, 2};

glm::vec3 flux(glm::vec3 place) {
    const auto way = kLamp + glm::vec3(low.x, 0, low.y) - place;
    return kCandela / std::pow(glm::length(way), 3.f) * way;
}

// All tiles but one column of them, and two in the middle of another.
bool exists(int layer, int z, int x) { return !(x == 3 && z == 1) && !((layer == 2 || layer == 3) && x == 1 && z == 0); }

std::vector<std::uint8_t> fieldOfOneLamp(const std::vector<PortNight::Lamp>& lamps, const std::vector<std::uint8_t>& land) {
    std::vector<std::uint32_t> numbers;
    std::vector<std::uint8_t> values;
    for (int layer = 0; layer < kLayers; ++layer)
        for (int z = 0; z < tiles.y; ++z)
            for (int x = 0; x < tiles.x; ++x) {
                if (!exists(layer, z, x)) continue;
                numbers.push_back(std::uint32_t((layer * tiles.y + z) * tiles.x + x));
                for (int plane = 0; plane < 8; ++plane)
                    for (int j = 0; j < kSide; ++j)
                        for (int i = 0; i < kSide; ++i) {
                            const auto f = flux({low.x + 16 * x + i, heightOf(layer), low.y + 16 * z + j});
                            const float lux = std::max(0.f, plane % 2 ? -f[plane / 2] : f[plane / 2]);
                            values.push_back(plane == 6 ? 25 : plane == 7 ? 6 : std::uint8_t(std::lround(255 * std::cbrt(std::min(lux / PortNight::most, 1.f)))));
                        }
            }
    const auto body = pack(values, kSide, kSide), earth = pack(land, 5, 3);
    Writer w;
    w.out.insert(w.out.end(), {'L', 'I', 'G', 'H', 'T', 'S', '0', '3'});
    for (const int v : {7, low.x, low.y, tiles.x, tiles.y, kLayers, int(numbers.size()), 40, 50, 5, 3, int(body.size()), int(earth.size()), int(lamps.size())}) w.raw(v);
    w.raw(44.f);
    for (const auto& lamp : lamps) w.raw(lamp);
    for (const auto n : numbers) w.raw(n);
    w.out.insert(w.out.end(), body.begin(), body.end());
    w.out.insert(w.out.end(), earth.begin(), earth.end());
    return w.out;
}

void byHand() {
    for (int k = 0; k < kLayers; ++k) check(std::abs(PortNight::layer(heightOf(k)) - float(k)) < 1e-4f, "a layer has its height", k);
    const std::vector<std::uint8_t> land{0, 3, 250, 7, 7, 1, 255, 0, 9, 8, 128, 127, 126, 4, 0};
    const std::vector<PortNight::Lamp> lamps{{{1, 2, 3}, {0, -1, 0}, 900, .5f, 1.1f, 26, 44, .1f, 0, 0, .7f}, {{4, 30, 5}, {}, 1, 0, 0, 1, 2600, .8f, 40000, 3000, 1}};
    const auto file = fieldOfOneLamp(lamps, land);
    auto read = PortNight::parse(file);
    check(bool(read), "the field is read");
    if (!read) return;
    const auto& field = *read;
    check(field.land.code == land && field.land.low == glm::ivec2(40, 50) && field.land.size == glm::ivec2(5, 3), "the land comes back");
    check(field.lamps.size() == 2 && field.lamps[1].shine == 40000 && field.lamps[0].at == glm::vec3(1, 2, 3) && field.reach == 44, "the lamps come back");

    std::mt19937 lot(5);
    std::uniform_real_distribution<float> any(0, 1);
    const auto normal = [&] {
        for (;;)
            if (const glm::vec3 n(2 * any(lot) - 1, 2 * any(lot) - 1, 2 * any(lot) - 1); glm::length(n) > .2f && glm::length(n) < 1) return glm::normalize(n);
    };
    float worst = 0, back = 0;
    for (int i = 0; i < 4000; ++i) {
        // On layers, where the heights between them play no part, and off the gaps.
        const int layer = i % 10;
        const glm::vec3 place(float(low.x) + 47.9f * any(lot), heightOf(layer), float(low.y) + 15.9f * any(lot) + (i % 2 ? 16.f : 0.f));
        if ((layer == 2 || layer == 3) && place.x > 0 && place.x < 16 && place.z < 48) continue;
        const auto f = flux(place), n = normal();
        if (glm::length(f) > 110 || glm::length(f) < 2) continue; // closer than 7 m a metre is coarse
        const float want = std::max(0.f, glm::dot(f, n)), got = field.at(place - PortNight::offset * n, n).on(n);
        worst = std::max(worst, std::abs(got - want) / glm::length(f));
        if (glm::dot(f, n) < 0) back = std::max(back, got / glm::length(f));
    }
    check(worst < .05f, "a face has the light of the lamp worked out by hand, to a twentieth", worst);
    check(back < .03f, "a face that looks away from the lamp is dark", back);

    // Between two layers at the ground, 1.3 m apart.
    const glm::vec3 between(low.x + 40, .5f * (heightOf(4) + heightOf(5)), low.y + 8);
    check(std::abs(field.read(between).plus.y / flux(between).y - 1) < .06f, "the light between two layers", field.read(between).plus.y);
    const auto light = field.read(between);
    check(std::abs(light.warm - 25 / 31.f) < .01f && std::abs(light.small - 6 / 31.f) < .01f, "warmth and the part of the small lamps", light.warm);
    check(std::abs(glm::dot(PortNight::colour(.4f), glm::vec3(.2126f, .7152f, .0722f)) - 1) < .01f, "a colour has the luminance of one");
    // The departures Dawn and Sunset have a sun over the horizon and the lamps on.
    check(PortNight::dusk(false, 4.4f) < .001f && PortNight::dusk(true, 12.5f) == 1.f, "lamps light nothing beside the sun and everything at night");
    check(std::abs(30 * PortNight::dusk(false, -4) / 7 - 1) < .3f, "at four degrees under the horizon a yard is no brighter than the sky makes it", PortNight::dusk(false, -4));
    // A clear night, and one of rain with the exposures that the game gives them.
    const quench::weather::Weather clear({.coverage = 0}), rain({.coverage = 1, .type = quench::weather::CloudType::Stratus, .typeVariation = .1f, .precipitation = 1});
    const float open = PortNight::eye(1.24f, clear, {0, 2, 0}, .35f), closed = PortNight::eye(2.7f, rain, {0, 2, 0}, .35f);
    check(std::abs(open - 1) < .02f, "a clear night takes nothing from the lamps", open);
    check(closed > .2f && closed < .27f, "the longer exposure of a night of rain does not reach the lamps", closed);

    // From one tile into the next nothing jumps.
    for (const float z : {36.3f, 47.7f})
        for (const float edge : {0.f, 16.f}) {
            const auto a = field.read({edge - .002f, heightOf(1), z}), b = field.read({edge + .002f, heightOf(1), z});
            check(glm::length(a.plus - b.plus) + glm::length(a.minus - b.minus) < .03f * glm::length(a.plus + a.minus) + .05f, "the border of two tiles", edge);
        }
    // Where a tile is missing the nearest of its column serves. A column without any is dark, and so is all that lies outside.
    const glm::vec3 gap(low.x + 24, heightOf(2), low.y + 8);
    for (const auto& [missing, near] : {std::pair(2, 1), std::pair(3, 4)})
        check(field.read({gap.x, heightOf(missing), gap.z}).plus == field.read({gap.x, heightOf(near), gap.z}).plus, "a missing tile has the light of the nearest", missing);
    for (const auto p : {glm::vec3(low.x + 60, 2, low.y + 24), glm::vec3(low.x - .1f, 2, low.y + 8), glm::vec3(low.x + 8, 2, low.y + 32.1f), glm::vec3(900, 2, 0)})
        check(field.read(p).plus == glm::vec3(0) && field.read(p).minus == glm::vec3(0), "no light without a tile", p.x);
    // Above and below all layers the last one goes on.
    check(field.read({gap.x, 200, gap.z}).minus.y > 0 && field.read({low.x + 40, -4, gap.z}).plus.y > 0, "heights beyond the layers");

    // What rays get of a box: each side that they meet has the light of its own middle, more or less.
    const glm::vec3 foot(low.x + 40, 0, low.y + 8), half(2, 1, 1);
    const auto code = std::uint32_t(field.around(foot, half, 90));
    check(float(code) == field.around(foot, half, 90) && code < 1u << 24, "the code of a part is exact in a float", double(code));
    const glm::vec3 sides[]{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int k = 0; k < 5; ++k) {
        const auto n = sides[k], middle = foot + glm::vec3(0, 1, 0) + glm::vec3(1, 1, 2) * n; // it stands turned by 90 degrees
        const float got = float(code >> (20 - 4 * k) & 15u) / 15.f, want = std::cbrt(std::max(0.f, glm::dot(flux(middle), n)) / PortNight::most);
        check(std::abs(got - want) < .06f, "a side of a part in the eyes of a ray", got - want);
    }
    check((code & 15u) == 12, "and its warmth", code & 15u);

    // A damaged file is an error and not a crash.
    for (const std::size_t length : {std::size_t(0), std::size_t(20), std::size_t(70), file.size() / 2, file.size() - 1})
        check(!PortNight::parse(std::span(file).first(length)), "a file that breaks off", double(length));
    for (std::size_t at = 0; at < 68; ++at) {
        auto bad = file;
        bad[at] ^= 0x55;
        (void)PortNight::parse(bad);
    }
    auto other = file;
    other[7] = '9';
    check(!PortNight::parse(other), "another version");
}

void installed(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return;
    const std::vector<char> bytes{std::istreambuf_iterator<char>(stream), {}};
    const std::vector<std::uint8_t> file{bytes.begin(), bytes.end()};
    const auto read = PortNight::parse(file);
    check(bool(read), "the installed field is read");
    if (!read) return;
    const auto& field = *read;
    const double memory = 4. * PortNight::width * field.height / 1e6;
    check(file.size() < 6e6, "the field takes less than 6 MB in the repository", double(file.size()) / 1e6); // in LFS, a kilobyte for each tile
    check(memory < 15, "and less than 15 MB on the graphics card", memory);

    // The quays as the plan lights them (Saltwind's Library/port_lights.py).
    const auto mean = [&](glm::vec2 from, glm::vec2 to) {
        double sum = 0;
        int count = 0;
        for (float x = from.x; x <= to.x; x += 2)
            for (float z = from.y; z <= to.y; z += 2) sum += field.at({x, 2.5f, z}, {0, 1, 0}).on({0, 1, 0}), ++count;
        return sum / count;
    };
    const double quay = mean({150, -40}, {330, -5}), crane = mean({374, -16}, {386, -8});
    std::printf("quay %.1f lx, under the gantry %.1f lx, %d tiles, %.1f MB, %zu lamps\n", quay, crane, field.count, memory, field.lamps.size());
    check(quay > 12 && quay < 45, "a quay between its masts has some 20 lx", quay);
    check(crane > 90 && crane < 350, "under the crane it has some 200 lx", crane);

    // The renderer's lights: what may burn at once near the eye, and the images in the water.
    int images = 0, most = 0;
    for (const auto& lamp : field.lamps) {
        images += lamp.seen > 0;
        most = std::max(most, int(std::ranges::count_if(field.lamps, [&](const auto& other) { return other.seen == 0 && lamp.seen == 0 && glm::distance(other.at, lamp.at) < field.reach; })));
        check(lamp.beam == glm::vec3(0) || std::abs(glm::length(lamp.beam) - 1) < .01f, "a beam has a length of one", glm::length(lamp.beam));
    }
    check(images <= 26 && most <= 16, "lights that the renderer has room for", images + most);
}
} // namespace

int main() {
    byHand();
    installed(PORT "/port.light");
    if (!failures) std::puts("port_night: passed");
    return failures != 0;
}
