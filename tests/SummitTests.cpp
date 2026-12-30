#include "BaySummits.h"

#include <quench/assets/Model.h>

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace demo::bay;

struct Model {
    const char* name;
    float top; // from the bottom of the foundation
    const char* finish;
    bool beacon = false;
};

bool cooked(const std::filesystem::path& path, Model expected, int lod) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    const auto model = quench::assets::readModel(bytes);
    if (!model || std::abs(model->boundsMin.y) > .001f || std::abs(model->boundsMax.y - expected.top) > .021f)
        return false;
    const auto finish = std::string("Summit / ") + expected.finish + (lod ? " distant" : "");
    bool surface = false;
    int lenses = 0, cards = 0;
    for (const auto& mesh : model->meshes) {
        const auto& mat = model->materials.at(mesh.material);
        using namespace quench::render;
        const SurfaceId yard{0, 1};
        MaterialDesc bound{.metallic = mat.metallic, .name = mat.name};
        Summits::finish(bound, yard);
        const bool glare = mat.name == "Summit / Glare";
        if (bound.waterLight || (bound.shadows == ShadowMode::None) != glare) return false;
        if (mat.name == "Summit / Glass" &&
            (bound.clearCoat != 1.f || bound.metallic > .05f || bound.blend != BlendMode::Opaque)) return false;
        if (expected.beacon && bound.surface == yard) {
            // yardFly recognises only the signed unit corners of the optical card.
            if ((bound.params[0].x == 0.f) != glare) return false;
            for (const auto& v : mesh.vertices)
                if ((std::abs(v.uv.x) == 1.f && std::abs(v.uv.y) == 1.f) != glare) return false;
        }
        if (mat.name == finish) {
            surface = true;
            if (mat.baseColorTexture.empty() != (lod > 0) || mat.normalTexture.empty() != (lod > 0) ||
                mat.metallicRoughnessTexture.empty() != (lod > 0)) return false;
        }
        if (mat.name != "Summit / Red lens" && mat.name != "Summit / Glare") continue;
        const auto centre = .5f * (mesh.boundsMin + mesh.boundsMax);
        if (glm::distance(centre, glm::vec3(0, expected.top - .15f, 0)) > .001f) return false;
        if (mat.name == "Summit / Red lens") {
            if (mat.alphaMode != quench::assets::AlphaMode::Opaque) return false;
            ++lenses;
        } else {
            if (mat.alphaMode != quench::assets::AlphaMode::Blend || mat.baseColor.a != 0 ||
                mesh.vertices.size() != 4 || mesh.lods.front().indexCount != 6) return false;
            ++cards;
        }
    }
    return surface && lenses == int(expected.beacon) && cards == lenses;
}

bool grounds() {
    // The small island and the headland below the ridge keep their natural
    // slopes and planting. Neither should inherit a station's level pad.
    for (const auto p : {glm::vec2(807, -3065), glm::vec2(-34, -4630)})
        if (summits::grade(p, 65.f) != 65.f || Summits::occupied(p, 64.f)) return false;
    // Both 12 m domes must move with the paths on the radar compound.
    for (const auto offset : {glm::vec2(-4, -5), glm::vec2(12, -8)}) {
        const auto p = summits::west - offset;
        const glm::vec3 centre(p.x, summits::westGrade + 11, p.y);
        if (!Summits::hits(centre) || Summits::hits(centre + glm::vec3(0, 0, 6.1f))) return false;
    }
    for (const auto& site : summits::sites) {
        if (!Summits::occupied(site.centre, 0) || summits::grade(site.centre, 500) != site.level - .16f) return false;
        // The middle of the first edge is the closed gate. Probe both faces of every span.
        auto a = site.fence.back();
        for (const auto b : site.fence) {
            const auto out = glm::normalize(glm::vec2(b.y - a.y, a.x - b.x));
            const auto p = site.centre + .5f * (a + b);
            const auto hits = [&](float offset, float y) {
                const auto q = p + out * offset;
                return Summits::hits({q.x, site.level + y, q.y});
            };
            if (!hits(0, 1) || hits(0, 2.2f) || hits(-.2f, 1) || hits(.2f, 1) || !hits(.28f, 0) || hits(.32f, 0))
                return false;
            if (!Summits::occupied(p + out, .75f) || Summits::occupied(p + out, .65f) ||
                summits::grade(p + out * 2.f, 500) != site.level - .16f) return false;
            a = b;
        }
    }
    return summits::grade({0, 0}, 123.f) == 123.f && !Summits::occupied({0, 0}, 64.f);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    for (const Model model : {Model{"weather-radome", 21, "Membrane"}, Model{"summit-tower", 22, "Galvanised", true},
                              Model{"antenna-mast", 40, "Galvanised", true}, Model{"radar-compound", 9, "Chippings"},
                              Model{"mast-compound", 9, "Chippings"}})
        for (int lod = 0; lod < 4; ++lod) {
            const auto path = std::filesystem::path(argv[1]) / std::format("{}-lod{}.qmodel", model.name, lod);
            if (!cooked(path, model, lod)) {
                std::cerr << "Summit placement or material failed in " << path << '\n';
                return 1;
            }
        }
    const glm::vec3 relay(summits::west.x + 14, summits::westGrade, summits::west.y - 9);
    const glm::vec3 mast(summits::east.x, summits::eastGrade, summits::east.y);
    if (!grounds() || !Summits::hits(relay + glm::vec3(0, 12.2f, -1.4f)) || Summits::hits(relay + glm::vec3(0, 12.2f, 1.4f)) ||
        !Summits::hits(mast + glm::vec3(0, 25, 2.1f)) || Summits::hits(mast + glm::vec3(0, 25, -2.1f)) ||
        !Summits::hits(mast + glm::vec3(1.8f, 27, 0)) || Summits::hits(mast + glm::vec3(-1.8f, 27, 0))) {
        std::cerr << "Summit grading, clearing or contact failed\n";
        return 1;
    }
    for (double t : {0., 2., 60.})
        if (!Summits::pulse(t) || !Summits::pulse(t + .199) || Summits::pulse(t + .201) || Summits::pulse(t + 1.999)) {
            std::cerr << "Summit flash timing failed\n";
            return 1;
        }
}
