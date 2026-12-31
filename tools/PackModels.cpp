// Bundle the cooked Saltwind models. All four authored levels and every
// independently animated member keep their own geometry. Identical encoded
// images share one asset path so the asset manager can also share the upload.
#include "../src/sections/SailPrint.h"
#include "MeasurePerches.h"
#include <quench/assets/Model.h>

#include <glm/common.hpp>

#include <algorithm>
#include <atomic>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

Bytes read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0) throw std::runtime_error("Missing or empty file " + path.string());
    Bytes bytes(std::size_t(in.tellg()));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())))
        throw std::runtime_error("Could not read " + path.string());
    return bytes;
}

void write(const fs::path& path, const Bytes& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    out.close();
    if (!out) throw std::runtime_error("Could not write " + path.string());
}

// The compact GLBs remain portable. Saltwind's high resolution profile
// references shared images cooked once, in the same format as the models.
struct Finishes {
    using Key = std::pair<std::string, std::string>;
    struct Maps {
        std::string pigment, relief;
    };
    std::map<Key, Maps> slots;
    std::set<std::string> files;
    std::set<Key> used;

    Finishes(const fs::path& manifest, const fs::path& dir) {
        std::ifstream input(manifest);
        std::string model, slot;
        Maps maps;
        while (input >> model) {
            if (!(input >> std::quoted(slot) >> maps.pigment >> maps.relief) ||
                !slots.emplace(Key{model, slot}, maps).second)
                throw std::runtime_error("Invalid material profile for " + model);
            for (const auto& file : {maps.pigment, maps.relief}) {
                if (file == "-") continue;
                if (!file.starts_with("materials/marine/") || !fs::is_regular_file(dir / file))
                    throw std::runtime_error("Missing marine finish " + file);
                files.insert(file);
            }
        }
        if (!input.eof() || slots.empty()) throw std::runtime_error("Could not read " + manifest.string());
    }

    bool apply(const std::string& model, quench::assets::ModelMaterial& m) {
        const auto it = slots.find({model, m.name});
        if (it == slots.end()) return false;
        used.insert(it->first);
        m.baseColorTexture = it->second.pigment;
        if (it->second.relief != "-") m.normalTexture = it->second.relief;
        return true;
    }
};

// For the download on the website: keep every authored level and vertex, but drop the digits no screen shows. The low
// bytes become zero and pack well. Equal positions stay equal, so seams between parts and levels do not open.
// Plants and ground go to a grid of a millimetre. Craft are seen from arm's length and shine: they keep 1/8 mm.
void trim(quench::assets::ModelData& model, bool craft) {
    const auto snap = [](auto v, float steps) { return glm::round(v * steps) / steps; };
    for (auto& mesh : model.meshes)
        for (auto& v : mesh.vertices) {
            v.position = snap(v.position, craft ? 8192.f : 1024.f);
            v.normal = snap(v.normal, craft ? 512.f : 128.f);
            v.uv = snap(v.uv, craft ? 16384.f : 4096.f);
            v.color = snap(v.color, craft ? 2048.f : 256.f);
            v.tangent = snap(v.tangent, craft ? 256.f : 64.f);
        }
}

struct Pack {
    fs::path source, dest;
    Finishes& finishes;
    bool compact = false;
    std::map<std::string, std::string> paths;
    std::multimap<std::size_t, std::string> candidates;
    std::uintmax_t saved = 0;

    // SceneAssets exposes material handles in mesh order and the list
    // of nonempty textures. Reject reordered or additional maps before
    // a sail shader can accidentally bind the hardware or a different cut.
    static void checkFabric(const std::string& name, const quench::assets::ModelData& model) {
        if (name == "vessels/sloop-22-lod0.qmodel") {
            std::vector<std::string> maps;
            for (const auto& m : model.materials)
                for (auto* tex : {&m.baseColorTexture, &m.metallicRoughnessTexture, &m.normalTexture, &m.emissiveTexture})
                    if (!tex->empty()) maps.push_back(*tex);
            using Paint = demo::BulkheadPrint;
            const auto& paint = model.materials.at(model.meshes.at(Paint::part).material);
            if (paint.name != "Sloop / Mistral paint" || !paint.doubleSided || paint.roughness != Paint::roughness ||
                paint.metallic != Paint::metallic || paint.baseColorTexture != "materials/marine/mistral.ktx2" ||
                maps.size() != Paint::textures || maps[Paint::map] != paint.baseColorTexture)
                throw std::runtime_error("Unexpected Mistral instrument layout in " + name);
        }
        for (const auto& m : model.materials) {
            const auto& map = m.baseColorTexture;
            const bool cat = map.starts_with("materials/marine/tiki_");
            if (!cat && !map.starts_with("materials/marine/sloop_")) continue;
            const demo::SailPrint print(cat, map.ends_with("_jib.ktx2"), model.meshes.size());
            size_t count = 0;
            for (const auto& mat : model.materials) {
                count += !mat.baseColorTexture.empty() + !mat.normalTexture.empty() + !mat.emissiveTexture.empty() +
                         !mat.metallicRoughnessTexture.empty();
            }
            if (count != 2 || !m.doubleSided || m.roughness != print.roughness || m.metallic != 0.f ||
                m.normalTexture != map.substr(0, map.size() - 5) + "_n.ktx2" || model.meshes.size() <= print.part ||
                &model.materials.at(model.meshes[print.part].material) != &m)
                throw std::runtime_error("Unexpected sail loft layout in " + name);
        }
    }

    bool share(std::string& path) {
        if (path.empty() || finishes.files.contains(path)) return false;
        auto [it, fresh] = paths.try_emplace(path, path);
        if (fresh) {
            const auto bytes = read(source / path);
            // Compare whole KTX2 files including the transfer function,
            // compression format and mip chain. Size alone is not identity.
            const auto [first, end] = candidates.equal_range(bytes.size());
            for (auto c = first; c != end; ++c) {
                if (read(dest / c->second) != bytes) continue;
                it->second = c->second;
                saved += bytes.size();
                break;
            }
            if (path == it->second) {
                write(dest / path, bytes);
                candidates.emplace(bytes.size(), path);
            }
        }
        if (path == it->second) return false;
        path = it->second;
        return true;
    }

    void add(const std::string& name) {
        const auto bytes = read(source / name);
        auto model = quench::assets::readModel(bytes);
        if (!model) throw std::runtime_error(name + ": " + model.error());
        bool changed = compact;
        if (compact) trim(*model, name.starts_with("vessels/") || name.starts_with("aircraft/"));
        for (auto& m : model->materials) {
            changed |= finishes.apply(name, m);
            changed |= share(m.baseColorTexture);
            changed |= share(m.metallicRoughnessTexture);
            changed |= share(m.normalTexture);
            changed |= share(m.emissiveTexture);
        }
        checkFabric(name, *model);
        if (!changed) return write(dest / name, bytes);
        auto encoded = quench::assets::writeModel(*model);
        if (!encoded) throw std::runtime_error(name + ": " + encoded.error());
        write(dest / name, *encoded);
    }
};

// Check the actual platform cook. Restoring just the image paths must
// reproduce the input byte for byte, including geometry and material factors.
struct Verification {
    fs::path source, dest;
    Finishes& finishes;
    std::set<std::pair<std::string, std::string>> compared;
    void restore(const std::string& original, std::string& packed) {
        if (finishes.files.contains(original)) {
            if (packed != original) throw std::runtime_error("Expected marine finish " + original);
            return;
        }
        if (original.empty() != packed.empty())
            throw std::runtime_error("Texture slot changed: " + original + " -> " + packed);
        if (!packed.empty() && compared.emplace(original, packed).second &&
            read(source / original) != read(dest / packed))
            throw std::runtime_error("Image mismatch: " + original + " -> " + packed);
        packed = original;
    }

    void check(const std::string& name) {
        auto bytes = read(source / name);
        auto before = quench::assets::readModel(bytes);
        auto after = quench::assets::readModel(read(dest / name));
        if (!before || !after || before->materials.size() != after->materials.size())
            throw std::runtime_error("Invalid model " + name);
        if (name != "saltmarsh/Saltmarsh.qmodel")
            for (const auto& mesh : after->meshes)
                if (mesh.lods.size() != 1) throw std::runtime_error("Unexpected internal LOD in " + name);
        for (std::size_t i = 0; i < before->materials.size(); ++i) {
            auto a = before->materials[i];
            auto& b = after->materials[i];
            finishes.apply(name, a);
            restore(a.baseColorTexture, b.baseColorTexture);
            restore(a.metallicRoughnessTexture, b.metallicRoughnessTexture);
            restore(a.normalTexture, b.normalTexture);
            restore(a.emissiveTexture, b.emissiveTexture);
            b.baseColorTexture = before->materials[i].baseColorTexture;
            b.normalTexture = before->materials[i].normalTexture;
        }
        auto restored = quench::assets::writeModel(*after);
        if (!restored || *restored != bytes) throw std::runtime_error("Model changed: " + name);
    }
};
} // namespace

// Everything that stands still on the map: the yard, the summits, the rocks among the plants. Not the boats, which move,
// and not the plants themselves.
void perchesOf(const fs::path& source, const std::vector<std::string>& names, const fs::path& dest) {
    struct Job {
        std::string name, file, only; // of the rocks one file holds many
    };
    std::vector<Job> jobs;
    const auto load = [&](const std::string& name) {
        auto model = quench::assets::readModel(read(source / name));
        if (!model) throw std::runtime_error(name + ": " + model.error());
        return std::move(*model);
    };
    for (const auto& name : names) {
        const bool building = name.starts_with("yard/") || name.starts_with("strand/");
        const auto lod = name.find("-lod0.qmodel");
        if (building && lod != name.npos) {
            jobs.push_back({name.substr(name.find('/') + 1, lod - name.find('/') - 1), name, {}});
        } else if (name.starts_with("vegetation/highland")) {
            std::set<std::string> rocks;
            for (const auto& m : load(name).materials)
                if (const auto end = m.name.find("/lod1"); m.name.starts_with("rock-") && end != m.name.npos)
                    rocks.insert(m.name.substr(0, end));
            for (const auto& rock : rocks) jobs.push_back({rock, name, rock + "/lod1"});
        }
    }
    std::vector<demo::perch::Model> found(jobs.size());
    std::atomic<std::size_t> next = 0;
    std::exception_ptr trouble;
    std::mutex guard;
    std::vector<std::thread> crew;
    for (unsigned n = 0; n < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); ++n)
        crew.emplace_back([&] {
            try {
                for (std::size_t k; (k = next++) < jobs.size();) found[k] = perches::measure(load(jobs[k].file), jobs[k].only);
            } catch (...) {
                const std::lock_guard lock(guard);
                trouble = std::current_exception();
            }
        });
    for (auto& t : crew) t.join();
    if (trouble) std::rethrow_exception(trouble);
    demo::perch::Models all;
    std::size_t spots = 0;
    for (std::size_t k = 0; k < jobs.size(); ++k) all[jobs[k].name] = std::move(found[k]);
    for (const auto& [name, m] : all) spots += m.spots.size();
    write(dest / demo::perch::path, demo::perch::write(all));
    std::cout << "Perches: " << spots << " on " << all.size() << " models\n";
}

int main(int argc, char** argv) try {
    if (argc == 5 && std::string_view(argv[1]) == "--perches") {
        std::ifstream names(argv[4]);
        std::vector<std::string> list;
        for (std::string name; std::getline(names, name);)
            if (!name.empty()) list.push_back(name);
        perchesOf(argv[2], list, argv[3]);
        return 0;
    }
    const bool verify = argc == 7 && std::string_view(argv[6]) == "--verify";
    const bool compact = argc == 7 && std::string_view(argv[6]) == "--compact";
    if (argc != 6 && !verify && !compact)
        throw std::runtime_error(
            "Usage: cruiser_pack_models source destination model-list profile finishes [--verify | --compact]\n"
            "       cruiser_pack_models --perches source destination model-list");
    Finishes finishes(argv[4], argv[5]);
    Pack pack{argv[1], argv[2], finishes, compact};
    Verification verification{argv[1], argv[2], finishes};
    std::ifstream names(argv[3]);
    std::string name;
    int models = 0;
    while (std::getline(names, name)) {
        if (name.empty()) continue;
        if (verify)
            verification.check(name);
        else
            pack.add(name);
        ++models;
    }
    if (!names.eof() || !models) throw std::runtime_error("Could not read model list");
    if (finishes.used.size() != finishes.slots.size())
        throw std::runtime_error("Stale marine material slot. Reimport the Saltwind finishes.");
    std::cout << finishes.used.size() << " material assignments from " << finishes.files.size() << " shared maps\n";
    if (verify) {
        std::cout << "Matched " << models << " models and " << verification.compared.size() << " images\n";
        return 0;
    }
    std::cout << "Model textures: " << pack.paths.size() << " paths, " << pack.candidates.size()
              << " unique KTX2 files, " << pack.saved << " duplicate bytes avoided\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Cruiser: " << e.what() << '\n';
    return 1;
}
