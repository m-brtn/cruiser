// The gulls on the skerry by the yard stand on stones that the survey places. A new survey moves the stones and leaves the
// birds in the air, so this compares each spot with the models on the installed map.
// Usage: gull_stones_tests assets_src highland.qmodel
#include "BayWoods.h"
#include "GullFlock.h"
#include "SaltwindYard.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace demo;

namespace {
std::vector<std::uint8_t> load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    return {bytes.begin(), bytes.end()};
}

struct Stone {
    std::string name;
    glm::vec2 at; // from the quay
    glm::mat4 pose;
    bool carries = false; // a gull
};
struct Top {
    float height = -100;
    Stone* stone = nullptr;
};

// The highest surface over a point, of the level that a visitor sees close by.
Top top(const quench::assets::ModelData& rocks, std::vector<Stone>& stones, glm::vec2 p) {
    Top best;
    for (auto& stone : stones)
        for (const auto& mesh : rocks.meshes) {
            if (!rocks.materials[mesh.material].name.starts_with(stone.name + "/lod1")) continue;
            const auto& lod = mesh.lods.front();
            const auto corner = [&](std::size_t k) { return glm::vec3(stone.pose * glm::vec4(mesh.vertices[mesh.indices[k]].position, 1)); };
            for (std::size_t k = lod.firstIndex; k + 2 < lod.firstIndex + lod.indexCount; k += 3) {
                const auto a = corner(k), b = corner(k + 1), c = corner(k + 2);
                const float area = (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
                if (std::abs(area) < 1e-9f) continue;
                const float u = ((b.x - p.x) * (c.z - p.y) - (b.z - p.y) * (c.x - p.x)) / area;
                const float v = ((c.x - p.x) * (a.z - p.y) - (c.z - p.y) * (a.x - p.x)) / area;
                if (u < 0 || v < 0 || u + v > 1) continue;
                const float height = u * a.y + v * b.y + (1 - u - v) * c.y;
                if (height > best.height) best = {height, &stone};
            }
        }
    return best;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return std::fputs("Usage: gull_stones_tests assets_src highland.qmodel\n", stderr), 2;
    const std::string assets = argv[1];
    const auto survey = bay::Survey::parse(load(assets + "/strand/great-bay.survey"));
    const auto flora = bay::Flora::parse(load(assets + "/strand/great-bay.plants"));
    const auto rocks = quench::assets::readModel(load(argv[2]));
    if (!survey || !flora || !rocks) return std::fputs("FAIL cannot read the map or the stones\n", stderr), 1;

    int failures = 0, birds = 0;
    std::vector<Stone> near;
    for (const auto& record : flora->records) {
        const auto& model = flora->models[record.model];
        const auto plant = flora->plant(record);
        const auto at = plant.at - bay::Yard::quay;
        if (!model.rock() || glm::distance(at, glm::vec2(24, 199)) > 24.f) continue;
        near.push_back({model.name, at, bay::standing(*survey, model, plant).pose(plant)});
    }
    const gulls::Flock flock;
    for (int i = 0; i < flock.places(); ++i) {
        const auto& site = flock.site(i);
        if (site.kind != gulls::Place::Boulder) continue;
        ++birds;
        const auto foot = bay::Yard::quay + glm::vec2(site.at.x, site.at.z);
        for (const glm::vec2 step : {glm::vec2(0), {.05f, 0}, {-.05f, 0}, {0, .05f}, {0, -.05f}}) {
            const auto [height, stone] = top(*rocks, near, foot + step);
            const float gap = site.at.y - height;
            if (stone) stone->carries = true;
            if (std::abs(gap) < .04f) continue;
            std::fprintf(stderr, "FAIL a gull at %.2f, %.2f stands %.2f m over its stone\n", site.at.x, site.at.z, gap);
            ++failures;
            break;
        }
    }
    if (!birds) std::fputs("FAIL no gull on the stones\n", stderr), ++failures;
    // Those stones, and no others, keep their shape far away.
    for (const auto& stone : near) {
        if (!stone.name.starts_with("rock-boulder") || gulls::supportsPerch(stone.at) == stone.carries) continue;
        std::fprintf(stderr, "FAIL the stone at %.2f, %.2f %s\n", stone.at.x, stone.at.y, stone.carries ? "loses its shape under a gull" : "is kept without a gull");
        ++failures;
    }
    std::printf("%d gulls on stones, %d faults\n", birds, failures);
    return failures != 0;
}
