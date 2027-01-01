#pragma once

// The installed map of the great bay for programs without a window. ASSETS is the folder assets_src, PERCHES what the
// build has measured on the models.
#include "BayHabitat.h"
#include "SaltwindYard.h"
#include "SiteGround.h"

#include <glm/ext/matrix_transform.hpp>

#include <fstream>
#include <iterator>
#include <sstream>

namespace demo::map {
inline std::vector<std::uint8_t> load(const char* path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    return {bytes.begin(), bytes.end()};
}

// The survey and the plants with the ground of the built places, as the game loads them.
inline std::shared_ptr<bay::Survey> survey(const char* path = ASSETS "/strand/great-bay.survey") {
    auto s = bay::Survey::parse(load(path));
    std::vector<bay::SitePlan> plans;
    for (const auto& place : bay::SitePlan::places) {
        const auto text = load((ASSETS "/" + bay::SitePlan::path(place.folder)).c_str());
        if (auto plan = bay::SitePlan::parse({reinterpret_cast<const char*>(text.data()), text.size()})) plans.push_back(std::move(*plan));
    }
    if (s && std::ranges::any_of(plans, [](const auto& plan) { return !plan.grounds.empty(); })) {
        const auto site = std::make_shared<bay::SiteGround>(plans);
        site->shape(*s);
        s->built = site;
    }
    return s;
}
inline std::shared_ptr<bay::Flora> flora(const bay::Survey& s, const char* path = ASSETS "/strand/great-bay.plants") {
    auto f = bay::Flora::parse(load(path));
    if (f && s.built) f->clear(*s.built), f->add(*s.built);
    return f;
}

// The parts of the site plan, as SaltwindYard.cpp reads them.
inline std::vector<bay::Fixture> yard() {
    std::ifstream file(ASSETS "/yard/yard.txt");
    std::vector<bay::Fixture> out;
    for (std::string row; std::getline(file, row);) {
        std::istringstream line(row);
        std::string kind, name;
        float x, y, z, angle, w, h, d, pitch = 0;
        if (!(line >> kind >> name >> x >> y >> z >> angle >> w >> h >> d) || kind != "part") continue;
        line >> pitch;
        if (name == "yard-flag" || name == "yard-glow" || name == "yard-waterfront") continue;
        const glm::vec3 at(bay::Yard::quay.x + z, y, bay::Yard::quay.y - x);
        const auto pose = glm::rotate(glm::translate(glm::mat4(1), at), glm::radians(angle + 90.f), glm::vec3(0, 1, 0));
        out.push_back({name, glm::rotate(pose, glm::radians(pitch), glm::vec3(1, 0, 0))});
    }
    return out;
}
} // namespace demo::map
