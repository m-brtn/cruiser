// The gulls stand on stones that the survey and the plants file place. The perches come from a table that the build measures,
// so this compares the feet of every home with the models themselves on the installed map.
#include "BayMap.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace demo;

namespace {
struct Stone {
    std::string name;
    glm::mat4 pose;
};

// The highest surface over a point, of the level that a visitor sees close by.
float top(const quench::assets::ModelData& rocks, const std::vector<Stone>& stones, glm::vec2 p) {
    float best = -100;
    for (const auto& stone : stones)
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
                if (u >= 0 && v >= 0 && u + v <= 1) best = std::max(best, u * a.y + v * b.y + (1 - u - v) * c.y);
            }
        }
    return best;
}
} // namespace

int main() {
    const auto survey = bay::Survey::parse(map::load(ASSETS "/strand/great-bay.survey"));
    const auto flora = bay::Flora::parse(map::load(ASSETS "/strand/great-bay.plants"));
    const auto perches = perch::read(map::load(PERCHES));
    const auto rocks = quench::assets::readModel(map::load(STONES));
    if (!survey || !flora || !perches || !rocks) return std::fputs("FAIL cannot read the map or the stones\n", stderr), 1;

    int failures = 0, compared = 0, elsewhere = 0;
    float worst = 0;
    for (const auto& home : bay::findColonies(*survey, flora.get(), *perches, map::yard(), {})) {
        std::vector<Stone> stones;
        for (const auto n : home.stones) {
            const auto& record = flora->records[n];
            const auto& model = flora->models[record.model];
            stones.push_back({model.name, bay::standing(*survey, model, flora->plant(record)).pose(flora->plant(record))});
        }
        for (const auto& site : home.home.sites) {
            if (site.kind != gulls::Place::Boulder) continue;
            const glm::vec2 foot = home.at + glm::vec2(site.at.x, site.at.z);
            const float height = top(*rocks, stones, foot);
            if (height < -50) { // a stone of another file, such as a sea stack
                ++elsewhere;
                continue;
            }
            ++compared;
            const float gap = site.at.y - height;
            worst = std::max(worst, std::abs(gap));
            if (std::abs(gap) < .06f) continue;
            std::fprintf(stderr, "FAIL a gull at %.2f, %.2f stands %.2f m over its stone\n", foot.x, foot.y, gap);
            ++failures;
        }
    }
    if (compared < 9) std::fputs("FAIL hardly a gull on the stones\n", stderr), ++failures;
    std::printf("%d perches on stones, the worst %.3f m off, %d on models of other files\n", compared, worst, elsewhere);
    return failures != 0;
}
