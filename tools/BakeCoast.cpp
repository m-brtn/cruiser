// Bake spatially independent detail files and one permanently available fallback per page.
#include "sections/CoastGeometry.h"
#include <quench/assets/Model.h>
#include <quench/render/MeshStream.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <meshoptimizer.h>
#include <sstream>

namespace {
using namespace quench;
using namespace quench::render;
using namespace demo;
using namespace demo::coast;
using Path = std::filesystem::path;

void save(const Path& file, std::span<const std::uint8_t> data) {
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), data.size());
    out.close();
    if (!out) throw std::runtime_error(file.string());
}

assets::ModelMesh modelMesh(const MeshData& data) {
    assets::ModelMesh m;
    m.indices = data.indices;
    m.lods.push_back({0, std::uint32_t(m.indices.size()), 0});
    m.boundsMin = m.boundsMax = data.vertices.front().position;
    for (const auto& v : data.vertices) {
        m.vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
        m.boundsMin = glm::min(m.boundsMin, v.position);
        m.boundsMax = glm::max(m.boundsMax, v.position);
    }
    return m;
}

// Flat shading splits almost every edge on the bluffs. Allow interior normal seams
// to collapse on the fallback only, keeping actual page borders and detail intact.
void reduceSeams(MeshStream::Page& p) {
    auto& src = p.fallback;
    if (!p.detail.empty() || src.indices.size() <= 512 * 3 || !(p.radius > 0)) return;
    std::vector<unsigned> idx(src.indices.size());
    const float weights[]{.045f, .045f, .045f, .001f, .001f};
    float error = 0;
    const auto count = meshopt_simplifyWithAttributes(
        idx.data(), src.indices.data(), idx.size(), &src.vertices[0].position.x, src.vertices.size(), sizeof(Vertex),
        &src.vertices[0].normal.x, sizeof(Vertex), weights, 5, nullptr, idx.size() / 3, .15f,
        meshopt_SimplifyLockBorder | meshopt_SimplifyPermissive | meshopt_SimplifyErrorAbsolute, &error);
    if (!count || count * 8 >= idx.size() * 7 || !std::isfinite(error)) return;
    assets::ModelData exact;
    exact.materials.emplace_back();
    auto& mesh = exact.meshes.emplace_back(modelMesh(src));
    exact.boundsMin = mesh.boundsMin;
    exact.boundsMax = mesh.boundsMax;
    auto bytes = assets::writeModel(exact);
    if (!bytes) throw std::runtime_error(bytes.error());
    p.detail = std::move(*bytes);
    p.error = std::max(error, .0002f * p.radius);
    idx.resize(count);
    src.indices = std::move(idx);
    src.vertices.resize(meshopt_optimizeVertexFetch(src.vertices.data(), src.indices.data(), count, src.vertices.data(),
                                                    src.vertices.size(), sizeof(Vertex)));
}

struct Pack {
    Path dir;
    std::string name;
    assets::ModelData base;
    std::ostringstream records;
    unsigned streamed = 0, full = 0, coarse = 0;
#if CRUISER_BRANCHES
    unsigned branches = 0;
    std::size_t oldBytes = 0, newBytes = 0;
#endif

    void add(const MeshData& source, unsigned group, unsigned material = 0, unsigned size = 4096) {
        auto pages = MeshStream::bakePages(source, size);
        if (!pages) throw std::runtime_error(pages.error());
        unsigned covered = 0;
        for (auto& page : *pages) {
            reduceSeams(page);
            unsigned tris = page.fallback.indices.size() / 3;
            coarse += tris;
#if CRUISER_BRANCHES
            std::vector<MeshStream::Page> children;
#endif
            if (!page.detail.empty()) {
                auto check = assets::readModel(page.detail);
                if (!check || !(page.error > 0)) throw std::runtime_error("invalid detail");
                tris = check->meshes.front().indices.size() / 3;
                const auto path = name + "-" + std::to_string(base.meshes.size());
#if CRUISER_BRANCHES
                auto branch = MeshStream::bakeBranch(page);
                if (!branch) throw std::runtime_error(branch.error());
                oldBytes += page.detail.size();
                newBytes += branch->payload.size();
                children = std::move(branch->children);
                page.detail = std::move(branch->payload);
                if (!children.empty()) {
                    ++branches;
                    unsigned total = 0;
                    for (unsigned j = 0; j < children.size(); ++j) {
                        auto& child = children[j];
                        auto leaf = assets::readModel(child.detail);
                        if (!leaf) throw std::runtime_error(leaf.error());
                        total += leaf->meshes.front().indices.size() / 3;
                        newBytes += child.detail.size();
                        save(dir / (path + "-" + std::to_string(j) + ".qmodel"), child.detail);
                    }
                    if (total != tris) throw std::runtime_error("incomplete branch coverage");
                }
#endif
                save(dir / (path + ".qmodel"), page.detail);
                ++streamed;
            }
            covered += tris;
            records << std::setprecision(9) << group << ' ' << tris << ' ' << page.center.x << ' ' << page.center.y
                    << ' ' << page.center.z << ' ' << page.radius << ' ' << page.error << '\n';
#if CRUISER_BRANCHES
            records << children.size() << '\n';
            for (auto& child : children)
                records << child.center.x << ' ' << child.center.y << ' ' << child.center.z << ' ' << child.radius
                        << ' ' << child.error << '\n';
#endif
            auto& m = base.meshes.emplace_back(modelMesh(page.fallback));
            m.name = name + std::to_string(base.meshes.size());
            m.material = material;
            base.boundsMin = glm::min(base.boundsMin, m.boundsMin);
            base.boundsMax = glm::max(base.boundsMax, m.boundsMax);
        }
        if (covered * 3 != source.indices.size()) throw std::runtime_error("incomplete page coverage");
        full += covered;
    }

    void finish(int rocks = 0) {
        if (base.materials.empty()) base.materials.emplace_back();
        auto data = assets::writeModel(base);
        if (!data) throw std::runtime_error(data.error());
        save(dir / (name + ".qmodel"), *data);
        std::ofstream index(dir / (name + ".idx"));
#if CRUISER_BRANCHES
        std::cout << name << " branches " << branches << " previous bytes " << oldBytes << " packed bytes " << newBytes
                  << '\n';
        index << "CRP2 ";
#else
        index << "CRP1 ";
#endif
        index << base.meshes.size() << ' ' << rocks << '\n' << records.str();
        index.close();
        if (!index) throw std::runtime_error("cannot write index");
        std::cout << name << " triangles " << full << " fallback " << coarse << " parts " << base.meshes.size()
                  << " detail files " << streamed << '\n';
    }
};

void house(const Path& file, const Path& dir) {
    std::ifstream input(file, std::ios::binary);
    std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(input), {});
    auto model = assets::readModel(bytes);
    if (!model) throw std::runtime_error(model.error());
    Pack pack{dir, "house"};
    pack.base.materials = model->materials;
    pack.base.boundsMin = model->boundsMin;
    pack.base.boundsMax = model->boundsMax;
    for (const auto& m : model->meshes) {
        if (m.skin >= 0 || !m.morphTargets.empty()) throw std::runtime_error("expected rigid house");
        MeshData mesh;
        const auto& lod = m.lods.front();
        auto start = m.indices.begin() + lod.firstIndex;
        mesh.indices.assign(start, start + lod.indexCount);
        for (const auto& v : m.vertices) mesh.vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
        pack.add(mesh, 0, m.material);
    }
    pack.finish();
}

void shore(const Path& dir) {
    Pack pack{dir, "shore"};
    for (unsigned i = 0; i < 6; ++i) pack.add(rockMesh(rockSeed(i), 44), i, 0, 2048);
    for (int i = 0; i < 2; ++i) {
        island::Bluff bluff(i ? 86 : -187);
        bluff.build(i == 0, strandHeight);
        save(dir / ("roof" + std::to_string(i) + ".bin"),
             {reinterpret_cast<const std::uint8_t*>(bluff.roof.data()), bluff.roof.size() * sizeof(float)});
        pack.add(bluff.rock, 6);
    }
    island::Waterfront town;
    town.district();
    std::array<MeshData, 6> chips, banks;
    for (unsigned k = 0; k < chips.size(); ++k) chips[k] = rockMesh(.61f + float(k) * 2.1f, 5);
    Random rng{bankSeed};
    const int count = makeBanks(town, rng, chips, &banks, [](auto...) {});
    for (auto& mesh : banks)
        if (!mesh.indices.empty()) pack.add(mesh, 7);
    pack.finish(count);
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    const Path dir(argv[2]);
    std::filesystem::create_directories(dir);
    house(argv[1], dir);
    shore(dir);
    Pack dense{dir, "dense"};
    dense.add(rockMesh(2.3f, 176), 0);
    dense.finish();
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Page bake failed: " << e.what() << '\n';
    return 1;
}
