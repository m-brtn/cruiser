#include "SaltwindYard.h"
#include <glm/gtc/matrix_transform.hpp>
#include <quench/core/FileSystem.h>
#include <quench/render/Renderer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <span>
#include <sstream>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

void Yard::finish(MaterialDesc& m, SurfaceId surface, TextureId aggregate) const {
    if (m.name == "Porch • clear flint") {
        // The glTF cover transmits 99 percent of the light. The standard
        // opaque path drops that extension and hides the tube. Keep a
        // faint reflection on the protective glass in front of it.
        m.blend = BlendMode::AlphaBlend;
        m.baseColor.a = .15f;
        m.shadows = ShadowMode::None;
        return;
    }
    if (m.name == "Front lamp • smoked honey") {
        // Only the tube inside the catalogue fitting lights up.
        m.surface = surface;
        m.params[0] = {3.f, 1.f, 0.f, 0.f};
        m.shadows = ShadowMode::None;
        return;
    }
    if (!std::string_view(m.name).starts_with("Yard / ")) return; // House props keep their original PBR finish.
    m.surface = surface;
    // The pinned cooker carries the image, but omits glTF's normalTexture.scale.
    const auto normal = relief.find(m.name);
    m.params[0].y = normal == relief.end() ? 1.f : normal->second;
    if (m.name == "Yard / Amber lens" || m.name == "Yard / Inner prism") {
        // The moulding has opposite faces separated by the actual lamp.
        // Leave the cartridge and mount in the solid pass.
        m.blend = BlendMode::AlphaBlend;
        m.shadows = ShadowMode::None;
    }
    if (m.name == "Yard / Shop glass" || m.name == "Yard / Counter glass") {
        // One two-sided sheet in each rebate. The frame, blind and
        // transom backing still block the sun.
        m.blend = BlendMode::AlphaBlend;
        m.shadows = ShadowMode::None;
        m.params[0].x = 36.f;
        return;
    }
    if (m.name == "Yard / Glare" || m.name == "Yard / Switch window") {
        m.blend = BlendMode::AlphaBlend;
        m.shadows = ShadowMode::None;
        return;
    }
    // The emitters sit inside the diffusers. An opaque depth pass through
    // the front of the lens would cover the whole beam. Keep the casing,
    // bezel, yoke and stand as ordinary shadow casters.
    if (m.name == "Yard / Work light" || m.name == "Yard / Refractor" || m.name == "Yard / Bulkhead")
        m.shadows = ShadowMode::None;
    constexpr std::array names{"Workshop",
                               "Loft",
                               "Bulkhead",
                               "Beacon",
                               "Sheet",
                               "Roof",
                               "Concrete",
                               "Timber",
                               "Asphalt",
                               "Paint",
                               "Enamel",
                               "Zinc",
                               "Deck paint",
                               "Stripe",
                               "Sign paint",
                               "Work light",
                               "Spiral duct",
                               "Plinth",
                               "Wall panel",
                               "Opal",
                               "Joinery floor",
                               "Assembly floor",
                               "Pump towel",
                               "Shop cotton",
                               "Floor plate",
                               "Weld screen",
                               "Shelf top",
                               "Roll stock",
                               "Refractor",
                               "Footway",
                               "Gutter",
                               "Verge",
                               "Fuel display",
                               "Fuel signs",
                               "Pier boards",
                               "Shop glass",
                               "Harbour concrete",
                               "Amber lens",
                               "Rubbing timber",
                               "Launch slab",
                               "Ramp lantern",
                               "Slip paint",
                               "Inner prism",
                               "Runway concrete",
                               "Loft gravel"};
    for (std::size_t k = 0; k < names.size(); ++k)
        if (std::string_view(m.name).substr(7) == names[k]) m.params[0].x = float(k + 1);
    if (m.name == "Yard / Asphalt") m.textures[2] = aggregate;
    // The aggregate is common to the open apron and the shop floors.
    // Slot 1 carries the static visibility field on each interior slab.
    if (m.name == "Yard / Footway" || m.name == "Yard / Gutter" || m.name == "Yard / Verge" ||
        m.name == "Yard / Concrete" || m.name == "Yard / Deck paint" || m.name == "Yard / Joinery floor" ||
        m.name == "Yard / Assembly floor" || m.name == "Yard / Harbour concrete" || m.name == "Yard / Launch slab" ||
        m.name == "Yard / Slip paint" || m.name == "Yard / Runway concrete" || m.name == "Yard / Loft gravel")
        m.textures[3] = aggregate;
    if (m.name == "Yard / Sign paint") {
        m.params[0].z = signSize.x;
        m.params[0].w = signSize.y;
        m.params[1] = glm::vec4(inks[0], 0);
        m.params[2] = glm::vec4(inks[1], 0);
    } else {
        constexpr std::array<std::string_view, 7> rolled{"Powder",   "Oxide",      "Satin",  "Worn",
                                                         "Gunmetal", "Galvanised", "Casting"};
        if (std::ranges::find(rolled, std::string_view(m.name).substr(7)) != rolled.end()) m.params[0].z = 1.f;
    }
    if (m.name == "Yard / Concrete" || m.name == "Yard / Asphalt" || m.name == "Yard / Footway" ||
        m.name == "Yard / Gutter" || m.name == "Yard / Deck paint")
        m.puddles = 1.f;
}

Result<void> Yard::load(Scene& scene) {
    auto file = fs::readAssetText("yard/yard.txt");
    if (!file) return Error{file.error()};
    m_site.folder = "yard";
    m_site.frame = Frame::at(quay, 90.f);
    m_site.hub = quay;
    auto& zone = m_site.zones.emplace_back(Site::Zone{.name = "waterfront", .at = quay});
    // At sea, one catalog batch stands for the buildings. Start loading
    // behind it 40 m before the switch.
    zone.show = 510.f, zone.prepare = 550.f, zone.hide = 575.f;
    auto& frontage = zone.far;
    auto& parts = m_site.parts;
    auto& blocks = m_site.blocks;
    std::istringstream input(*file);
    std::string row;
    while (std::getline(input, row)) {
        std::istringstream line(row);
        std::string kind, name;
        float x = 0, y = 0, z = 0;
        line >> kind;
        if (kind == "inks") {
            line >> signSize.x >> signSize.y;
            for (auto& ink : inks) line >> ink.x >> ink.y >> ink.z;
            if (!line || signSize.x <= 0 || signSize.y <= 0) return Error{"Invalid Saltwind sign atlas"};
            continue;
        }
        if (kind == "relief") {
            float scale = 0;
            line >> scale >> std::ws;
            std::getline(line, name);
            if (!line || name.empty() || !(scale >= 0.f) || !relief.emplace(name, scale).second)
                return Error{"Invalid Saltwind relief: " + row};
            continue;
        }
        if (kind == "rig") {
            line >> bitts.rope >> bitts.first >> bitts.pitch >> bitts.shoulder >> bitts.height >> bitts.count >>
                bitts.pivot.x >> bitts.pivot.y >> bitts.pivot.z;
            if (!line || bitts.pitch <= 0 || bitts.count < 2 || bitts.pivot.z != 2.f)
                return Error{"Invalid Saltwind bitt spacing or warp pivot"};
            continue;
        }
        if (kind == "eye") {
            line >> bitts.eye >> bitts.throat >> bitts.spacing >> bitts.eyePivot.x >> bitts.eyePivot.y >>
                bitts.eyePivot.z;
            if (!line || bitts.throat <= 0 || bitts.spacing <= 0) return Error{"Invalid Saltwind line eye"};
            continue;
        }
        if (kind == "guide") {
            line >> guide.pile >> guide.pad >> guide.radius >> guide.sag;
            for (auto& edge : guide.rim) line >> edge.x >> edge.y;
            for (auto* part : {&guide.plate, &guide.rubber}) {
                line >> part->back >> part->front >> part->half >> part->top;
                if (!line || part->half <= 0 || part->front <= part->back)
                    return Error{"Invalid Saltwind fender section"};
            }
            if (guide.radius <= 0 || guide.sag < 0) return Error{"Invalid Saltwind line support"};
            continue;
        }
        if (kind == "part" || kind == "boat" || kind == "verge") line >> name;
        line >> x >> y >> z;
        const auto at = m_site.frame.world(glm::vec3(x, y, z));
        if (kind == "verge") {
            auto& plant = verge.emplace_back();
            if (name == "strand-grass")
                plant.type = Planting::Type::Meadow;
            else if (name == "strand-daisies")
                plant.type = Planting::Type::Daisies;
            else if (name != "hill-grass-1")
                return Error{"Unknown Saltwind verge model: " + name};
            float angle = 0;
            line >> angle >> plant.scale >> plant.tint.x >> plant.tint.y >> plant.tint.z;
            if (!line || plant.scale <= 0) return Error{"Invalid Saltwind verge placement"};
            plant.foot = at;
            plant.yaw = m_site.frame.yaw(angle);
            continue;
        }
        if (kind == "part" || kind == "boat") {
            float angle = 0;
            line >> angle;
            const auto yaw = m_site.frame.yaw(angle);
            if (kind == "boat") {
                if (name != "sport-cruiser" && name != "angler") return Error{"Unknown boat in the Saltwind yard"};
                int registration = 0;
                bool indoor = false;
                line >> registration >> indoor;
                if (!line || registration < 880 || registration >= 892 || (indoor && y <= 0) ||
                    std::ranges::any_of(
                        boats, [registration](const auto& b) { return b.registration == registration; }))
                    return Error{"Invalid Saltwind registration or indoor berth"};
                boats.push_back({name == "sport-cruiser", {at.x, at.z}, y, yaw, registration, indoor});
                // The hall already has a solid body. Its overhead loads
                // do not obstruct water, boats or chart soundings.
                if (indoor) continue;
                const bool sport = boats.back().sport;
                const glm::vec3 aft(std::sin(yaw), 0, std::cos(yaw));
                const auto centre = at + aft * (sport ? -.16f : .45f);
                blocks.push_back({centre + glm::vec3(0, sport ? 1.13f : 1.04f, 0),
                                  sport ? glm::vec3(7.11f, 1.96f, 2.09f) : glm::vec3(4.79f, 1.76f, 1.39f), 0,
                                  glm::radians(angle)});
                // Her propellers project astern of the platform below the water.
                if (sport)
                    blocks.push_back(
                        {at + aft * 7.30f - glm::vec3(0, .39f, 0), {.43f, .66f, 1.08f}, 0, glm::radians(angle)});
            } else {
                const bool small = !name.starts_with("yard-") && name != "saltwind-yard";
                const bool utility =
                    name.starts_with("yard-utility-") || name == "yard-overhead" || name.starts_with("yard-lamp");
                const bool entrance = name == "yard-hose-mount" || name == "yard-entry" || name == "yard-guard" ||
                                      name.starts_with("yard-jamb-");
                const bool buildingDetail = name.starts_with("yard-duct-") || name == "yard-extract" ||
                                            name.starts_with("yard-apron-") || name == "yard-delivery" ||
                                            name == "yard-stairs" || name == "yard-mezzanine" ||
                                            name.starts_with("yard-weld-");
                const bool pierSet = name == "yard-shore-service" ||
                                     name.starts_with("yard-pier-set") || name == "yard-fuel-lines" ||
                                     name.starts_with("yard-dispenser") || name == "yard-ring-post" ||
                                     name == "yard-bollard" || name == "yard-fender" ||
                                     name.starts_with("yard-quay-");
                const bool fuelStore = name.starts_with("yard-tank-") || name == "yard-fuel-pad";
                const bool crane = name == "yard-forklift" || name == "yard-jib" ||
                                   name.starts_with("yard-jib-mark-") || name == "yard-lift" || name == "flood";
                const bool handTool = name.starts_with("leaf-") || name.starts_with("yard-waybills-") ||
                                      name.starts_with("yard-combination-") || name == "yard-ball-pein" ||
                                      name == "yard-vise" || name.starts_with("yard-air-") || name == "yard-debris" ||
                                      name.starts_with("yard-parts-") || name.starts_with("yard-box-") ||
                                      name == "yard-spare" || name == "yard-motor";
                const bool bench =
                    name == "yard-tools" || name == "yard-stock" || name == "yard-skid" ||
                    name.starts_with("yard-drum") || name == "yard-cabinet" || name == "yard-cart" ||
                    name == "yard-pump-cart" || name == "yard-dock-cart" || name == "yard-oar-rest" ||
                    name == "yard-drainer" || name == "yard-picks" ||
                    name == "yard-pallet-row" || name == "yard-extraction-table" || name == "yard-bridge-hoist" ||
                    name == "yard-air" || name.starts_with("yard-cylinder-") || name.starts_with("yard-stage") ||
                    name.starts_with("yard-stillage") || name.starts_with("yard-sling-") || name == "yard-inspector";
                const bool stores = name == "yard-pull-cover" || name == "yard-storm-cover" ||
                                    name == "yard-cleanout" || name == "yard-valve-cover" || name == "yard-lathe" ||
                                    name == "yard-drill" || name == "yard-machine-bench" ||
                                    name.starts_with("yard-roll-") || name == "yard-block" || name == "yard-trolley" ||
                                    name == "yard-bench-rail" || name == "yard-block-skid" || name == "yard-timber" ||
                                    name == "yard-freight-skid" || name == "yard-folding-case" ||
                                    name == "yard-braced-case";
                const bool tools = stores || name.starts_with("yard-stands") || name == "yard-skip" ||
                                   name == "yard-scrap-pile" || name == "yard-cribbing" ||
                                   name.starts_with("yard-cases") || name.starts_with("yard-supplies") ||
                                   name == "yard-rack";
                glm::vec3 size{};
                float pitch = 0;
                line >> size.x >> size.y >> size.z >> pitch;
                if (size.x <= 0 || size.y <= 0 || size.z < 0) return Error{"Invalid Saltwind dimensions"};
                if (name == "yard-waterfront") {
                    frontage = {name, at, yaw, size * .5f, 30.f, 19500.f, false};
                    continue;
                }
                // The handles on a toolbox subtend much less than the
                // sheeting on a shop. Keep all four cuts of both.
                const float detail = handTool                         ? .14f
                                     : buildingDetail                 ? .25f
                                     : pierSet                        ? .29f
                                     : crane || fuelStore             ? .45f
                                     : bench                          ? .28f
                                     : entrance                       ? .39f
                                     : small                          ? .37f
                                     : stores                         ? .27f
                                     : tools                          ? .52f
                                     : name == "yard-fence"           ? .48f
                                     : utility || name == "yard-mast" ? .65f
                                                                      : 1.f;
                // Each glint fades individually at the apparent horizon.
                const bool optics = name == "yard-glow";
                const float reach = buildingDetail || name.starts_with("yard-stands") ||
                                            name.starts_with("yard-sling-") || name == "yard-bridge-hoist"
                                        ? 675.f
                                    : pierSet                                       ? 405.f
                                    : optics                                        ? 120000.f
                                    : crane || fuelStore                            ? 5300.f
                                    : handTool                                      ? 64.f
                                    : entrance                                      ? 395.f
                                    : small                                         ? 95.f
                                    : (stores || name.starts_with("yard-stillage")) ? 175.f
                                    : tools || bench                                ? 405.f
                                    : name == "yard-fence"                          ? 650.f
                                    : utility || name == "yard-flag"                ? 900.f
                                                                                    : 5300.f;
                auto& part = parts.emplace_back(Site::Part{name, at, yaw, size * .5f, detail, reach,
                                                           name == "yard-flag", optics, glm::radians(pitch)});
                if (part.flag) {
                    part.phase = part.at.z * .341f;
                    part.at.z += 1.8f; // catalog pivot back to the hoist
                }
                if (name == "yard-picks" || name == "yard-roll-rack") {
                    // One mesh serves several distinct sets of stock on the shelves.
                    const int layouts = name == "yard-picks" ? 5 : 2;
                    int shelf = 0;
                    if (!(line >> shelf) || shelf < 0 || shelf >= layouts)
                        return Error{"Invalid Saltwind shelf layout"};
                    part.note.x = float(shelf);
                }
            }
        } else if (kind == "body" || kind == "pier") {
            float w = 0, h = 0, d = 0, pitch = 0;
            line >> w >> h >> d >> pitch;
            if (w <= 0 || h <= 0 || d <= 0) return Error{"Invalid Saltwind body"};
            m_site.solid({x, y, z}, {w, h, d}, 0, pitch);
            if (pitch != 0) {
                // Only a slab that reaches the water can be the launch ramp.
                // The sloping pedestrian access stays above it.
                if (y - .5f * (h + d * std::abs(std::sin(blocks.back().pitch))) < 0.f) slip = blocks.back();
            } else if (std::abs(y) < h * .5f)
                // Solids through mean water on the chart.
                m_site.wharves.push_back({{at.x, at.z}, {d * .5f, w * .5f}, 0, y + .5f * h});
            if (kind == "pier") piers.push_back({at.z, w * .5f, d});
        } else if (kind == "workshop") {
            if (shops.size() == 3) return Error{"Too many Saltwind workshop volumes"};
            auto& shop = shops.emplace_back();
            shop.door = at;
            line >> shop.width >> shop.depth >> shop.opening >> shop.lintel >> shop.rise >> shop.base;
            if (!line || shop.opening <= 0 || shop.opening > shop.width || shop.lintel < shop.base || shop.rise <= 0 ||
                shop.lintel > shop.door.y || shop.depth <= 0)
                return Error{"Invalid Saltwind workshop"};
        } else if (kind == "lamp" || kind == "work") {
            const bool work = kind == "work";
            if (work && shops.empty()) return Error{"Unplaced Saltwind work light"};
            float power = 0, range = 0, cutoff = 0;
            // Saltwind lamp tones are cool white, warm white and marina blue.
            int tone = 0;
            glm::vec3 beam{};
            line >> power >> range >> tone >> cutoff >> beam.z >> beam.y >> beam.x;
            beam.z = -beam.z;
            const bool spot = glm::dot(beam, beam) > 0.f;
            if (!line || tone < 0 || tone > (work ? 1 : 2) || cutoff <= 0 || range <= 0 || power <= 0)
                return Error{"Invalid Saltwind light"};
            m_site.poolReach = std::max(m_site.poolReach, glm::length(glm::vec3(x, y, z)) + cutoff);
            if (work) m_site.shopReach = std::max(m_site.shopReach, glm::length(glm::vec3(x, y, z)) + cutoff);
            const bool warm = tone == 1;
            const bool portable = work && warm;
            const auto colour = work        ? (warm ? glm::vec3(1.f, .73f, .46f) : glm::vec3(.865f, .946f, 1.f))
                                : tone == 2 ? glm::vec3(.051f, .445f, 1.f)
                                : warm      ? glm::vec3(1.f, .62f, .32f)
                                            : glm::vec3(.69f, .86f, 1.f);
            bool key = false;
            float inner = .56f, outer = 1.28f;
            // A cone comes from the fitted optic. The key bit gives a focused
            // lamp priority over the broad floodlights around it.
            if (!line.eof()) line >> std::ws;
            if ((work || spot || !line.eof()) &&
                (!(line >> key >> inner >> outer) || !spot || inner <= 0.f || outer <= inner || outer >= 1.047f))
                return Error{"Invalid Saltwind light cone"};
            // Fixtures follow their building in the site plan. The sheds
            // open east, except for the lamps outside the rear shutters.
            glm::vec2 face(0);
            if (!work && !parts.empty() && parts.back().name.starts_with("yard-shop-")) {
                const auto& shed = parts.back();
                face.x = at.x < shed.at.x - .9f * shed.half.z ? -1.f : 1.f;
            }
            m_site.lamps.push_back({scene.addLight({.intensity = 0.f}),
                             {.type = spot ? LightType::Spot : LightType::Point,
                              .color = colour,
                              .intensity = power,
                              .position = at,
                              .direction = spot ? glm::normalize(beam) : glm::vec3(0, -1, 0),
                              .range = range,
                              .innerAngle = inner,
                              .outerAngle = outer,
                              .castsShadows = spot,
                              .sourceRadius = portable ? .042f
                                              : work   ? .23f
                                              : key    ? .05f
                                                       : .11f,
                              .highlightRange = portable ? 18.f
                                                : key    ? 34.f
                                                         : 0.f,
                              .highlightRadiance = colour * (portable ? 69.f
                                                             : work   ? 22.f
                                                                      : 8.f)},
                             cutoff,
                             std::sqrt(std::sqrt(power)),
                             face,
                             work ? shops.size() : 0,
                             key});
        } else
            return Error{"Unknown Saltwind plan entry: " + row};
        if (!line) return Error{"Malformed Saltwind plan entry: " + row};
    }
    if (frontage.name.empty()) return Error{"Missing Saltwind waterfront"};
    // Test pivots just once. The shader clips the actual faces, keeping
    // light outside the doors and on the outer skin of the building.
    for (auto& part : parts) {
        if (part.flag || part.optics || part.name == "saltwind-yard") continue;
        for (std::size_t j = 0; j < shops.size(); ++j) {
            const auto& shop = shops[j];
            const auto p = part.at - shop.door;
            // The common floor plan supplies the dimensions in the shader.
            if (p.x <= 0.f && p.x >= -shop.depth && std::abs(p.z) <= .5f * shop.width) part.note.z = .125f * float(j + 1);
        }
        if (part.note.z == 0.f) part.note.x = 0.f;
    }
    if (bitts.rope.empty() || bitts.eye.empty() || piers.empty() || guide.radius <= 0)
        return Error{"Missing Saltwind rigging"};
    // Approximate the parked hulls and deckhouses at mean water, as for the boats alongside.
    // Keep the ferry's narrowing bow clear of the full-width contact box.
    const auto solid = [&](const Ship& ship, float beam, float fore, float aft, float bottom, float top) {
        const auto centre = ship.at + .5f * (fore + aft) * glm::vec2(std::sin(ship.yaw), std::cos(ship.yaw));
        blocks.push_back({{centre.x, .5f * (top + bottom), centre.y},
                          {beam, .5f * (top - bottom), .5f * (aft - fore)}, 0, ship.yaw});
    };
    const auto& [ferry, cat] = roadstead;
    solid(ferry, 8.f, -23, 33, -ferry.draft, 7.4f);
    solid(ferry, 6.4f, -29, -23, -ferry.draft, 7.4f);
    solid(ferry, 4.f, -33, -29, -ferry.draft, 7.4f);
    solid(ferry, 7.8f, -21, 18, 7.4f, 13);
    solid(cat, 3.75f, -11.9f, 11.9f, -cat.draft, 2);
    solid(cat, 3.6f, -6.5f, 7, 2, 4);
    const auto sides = [&](const Ship& ship, float beam, float fore, float aft, float top) {
        const glm::vec2 along(std::sin(ship.yaw), std::cos(ship.yaw)), across(along.y, -along.x);
        for (const float side : {-1.f, 1.f}) {
            const auto at = ship.at + .5f * (fore + aft) * along + side * beam * across;
            m_site.walls.push_back({{at.x, 0, at.y}, side * across, .5f * (aft - fore), 0, top});
        }
    };
    sides(ferry, 7.9f, -23, 33, 13);
    sides(cat, 3.7f, -11.9f, 11.9f, 3);
    for (const auto& shop : shops)
        m_site.walls.push_back({shop.door, {1, 0}, .5f * shop.width, shop.base, shop.door.y + .5f * shop.rise});
    occupied.resize(piers.size() * 2 * bitts.count);
    m_site.permanent = blocks.size();
    return {};
}

float Yard::shelter(glm::vec3 eye, float level) const {
    // The camera can fly across a ridge, through the side of a shed or past the open doors.
    // Use the physical envelope even before the meshes and their lighting finish loading.
    eye.y -= level;
    for (const auto& shop : shops) {
        if (shop.lintel <= shop.base) continue;
        const auto p = eye - shop.door;
        const float side = .5f * shop.width - std::abs(p.z);
        const float roof = shop.rise * 2.f * side / shop.width - p.y;
        const float shell = std::min({side, roof, eye.y - shop.base, shop.depth + p.x});
        if (shell <= 0 || p.x >= 0) continue;
        // The opening subtends a smaller angle as the eye moves deeper inside. This changes metering,
        // never the light itself. Quench handles the time response and discontinuous camera changes.
        return glm::smoothstep(0.f, .65f, shell) * glm::smoothstep(0.f, .64f * shop.opening, -p.x);
    }
    return 0.f;
}

float Yard::Workshop::inSight(glm::vec3 eye, glm::vec3 lamp) const {
    // Inside, keep the full workshop lit. Outside the open gable,
    // project the working plane to the door, allowing for the width
    // of the pool. Fade near the jamb or lintel instead of popping.
    const auto p = eye - door;
    if (p.x <= 0.f) {
        const auto beyond = std::max({std::abs(p.z) - .5f * width, -p.x - depth, p.y - 3.f});
        return 1.f - glm::smoothstep(0.f, 2.f, beyond);
    }
    const auto fraction = p.x / std::max(.01f, eye.x - lamp.x);
    const float sideways = std::abs(glm::mix(eye.z, lamp.z, fraction) - door.z) - .5f * opening;
    const float above = glm::mix(eye.y, 3.1f, fraction) - lintel;
    const float through = 1.f - glm::smoothstep(0.f, 2.f + 7.f * fraction, std::max(sideways, above));
    const auto near = 1.f - glm::smoothstep(0.f, 2.f, std::max(std::abs(p.z) - .5f * width, p.y - 3.f));
    return glm::mix(near, through, glm::smoothstep(0.f, 3.f, p.x));
}

void Yard::update(SceneAssets& assets, glm::vec3 eye, glm::vec3 target, float level, bool night,
                  const weather::Weather& weather, float fresher, float dt, int depthSlots) {
    const Site::View view{eye, target, level, night, weather, fresher, dt, depthSlots};
    m_site.light(assets, view, [this](const Site::Lamp& lamp, glm::vec3 from) {
        return shops[lamp.shop - 1].inSight(from, lamp.desc.position);
    });
    m_site.draw(assets, view);
}

void Yard::tie(Hull hull, const glm::mat4& pose, glm::vec2 berth, float level) {
    const auto& pier =
        *std::ranges::min_element(piers, {}, [&](const Pier& p) { return std::abs(berth.y - p.centre); });
    const auto edge = std::copysign(1.f, berth.y - pier.centre);
    const auto hand = std::copysign(1.f, -edge * pose[0].z);
    const float forward = std::copysign(1.f, -pose[2].x);
    auto& rig = rigs.emplace_back();
    int bowBitt = -1, sternBitt = -1;
    const auto face = 2 * size_t(&pier - piers.data()) + (edge > 0.f);
    auto* used = occupied.data() + face * bitts.count;
    const auto warp = [&](Warp& line, glm::vec3 cleat, float lead) {
        cleat.x *= hand;
        const auto start = glm::vec3(pose * glm::vec4(cleat, 1));
        // Choose a bitt in the settled berth frame. Only the free end
        // follows the live roll, yaw and heave of the hull.
        const glm::vec2 fairlead(berth.x - forward * cleat.z, berth.y - edge * std::abs(cleat.x));
        const float ideal = fairlead.x + lead * forward;
        const float post = pier.centre + edge * bitts.shoulder;
        const float pile = pier.centre + edge * 1.86f;
        int choice = 0;
        float best = 1e6f;
        for (int i = 0; i < bitts.count; ++i) {
            if (used[i] >= 3) continue; // Three eyes fit between the foot and the crown.
            const float x = quay.x + bitts.first + bitts.pitch * i;
            // Keep the warp clear of the line of piles. A taut line tilted
            // along the pier needs more room than one crossing it square.
            const float width = std::abs(fairlead.y - post);
            const float crossing =
                x + (fairlead.x - x) * std::clamp(std::abs(pile - post) / std::max(width, .01f), 0.f, 1.f);
            const float clearance =
                std::abs(std::remainder(crossing - quay.x - bitts.first - guide.pile, bitts.pitch)) * width /
                std::max(.01f, std::hypot(width, fairlead.x - x));
            const float cost = std::abs(x - ideal) + (clearance < .25f ? 13.f : 0.f) +
                               ((x - fairlead.x) * lead * forward < 0.f ? 4.f : 0.f) +
                               ((i == bowBitt || i == sternBitt) ? 4.f : 0.f);
            if (cost < best) {
                choice = i;
                best = cost;
            }
        }
        // The eye stays round and level on the post. Each successive eye
        // sits below the last. Only the free span moves with the vessel.
        const glm::vec3 centre(quay.x + bitts.first + bitts.pitch * choice,
                               level + bitts.height - used[choice]++ * bitts.spacing, post);
        const auto along = glm::normalize(glm::vec3(centre.x - fairlead.x, 0, centre.z - fairlead.y));
        const glm::mat4 collar(glm::vec4(along.z, 0, -along.x, 0), glm::vec4(0, 1, 0, 0), glm::vec4(along, 0),
                               glm::vec4(centre, 1));
        line.eye = glm::translate(collar, bitts.eyePivot);
        const auto end = centre - along * bitts.throat;
        const auto run = end - start;
        const auto side = glm::normalize(glm::vec3(run.z, 0, -run.x));
        // A four metre catalog warp. Keep its radius across the span, shear
        // the centreline to the moving cleat and leave the shore end fixed.
        const glm::mat4 frame(glm::vec4(side, 0), glm::vec4(0, 1, 0, 0), glm::vec4(run * .25f, 0), glm::vec4(start, 1));
        line.span = glm::translate(frame, bitts.pivot);
        // Locate the pad at the crossing, even if the free end runs
        // nearly parallel to the wharf. Mirror both sides into one frame.
        const glm::vec3 travel(-run.x, -run.y, -edge * run.z);
        const float rim = edge * (end.z - pier.centre);
        const float middle = .5f * (guide.plate.back + guide.rubber.front);
        const float at = end.x + travel.x * std::clamp((middle - rim) / std::max(.001f, travel.z), 0.f, 1.f);
        const float first = quay.x + bitts.first + guide.pile - guide.pad;
        const float bay = std::clamp(std::round((at - first) / bitts.pitch), 0.f, float(bitts.count - 1));
        line.bend = guide.bend({end.x - first - bay * bitts.pitch, end.y - level, rim}, travel);
        return choice;
    };
    const auto h = Site::hardware(hull);
    bowBitt = warp(rig.warps[0], h.bow, 3.5f);
    sternBitt = warp(rig.warps[1], h.quarter, -3.5f);
    warp(rig.warps[2], h.spring, -4.7f);
}

void Yard::rig(SceneAssets& assets, glm::vec3 eye) {
    lines = 0;
    size_t i = 0;
    for (const auto& rig : rigs) {
        // Change all three lines of a berth together. At the opposite
        // pier one end could otherwise disappear before the rest.
        float distance = 1e6f;
        for (const auto& warp : rig.warps) {
            distance = std::min(
                {distance, glm::distance(eye, glm::vec3(warp.span[3])), glm::distance(eye, glm::vec3(warp.eye[3]))});
        }
        for (const auto& warp : rig.warps) {
            if (i == ropes.size()) {
                ropes.push_back({bitts.rope, {}, 0, {}, .25f, 120.f, false});
                ropes.push_back({bitts.eye, {}, 0, {}, .25f, 120.f, false});
            }
            const auto place = [&](const glm::mat4& pose, const glm::vec4* bend = nullptr) {
                auto& part = ropes[i++];
                const auto change = m_site.stream(assets, part, pose, distance);
                if (part.lod < 0) return false;
                assets.setTransform(part.model, pose, change);
                // A straight span has the default instance data. Clear the
                // previous bend once as the hull rises off its support.
                if (bend && (part.bent || bend->w < 0.f)) {
                    assets.setInstanceColor(part.model, glm::vec4(1), *bend);
                    part.bent = bend->w < 0.f;
                }
                return true;
            };
            if (place(warp.span, &warp.bend)) ++lines;
            place(warp.eye);
        }
    }
    for (; i < ropes.size(); ++i) m_site.stream(assets, ropes[i], glm::mat4(1), 1e6f);
    rigs.clear();
    std::ranges::fill(occupied, 0u);
}

// Only offer lines when the boat is parallel to an actual rubbing face.
// Leave the sloping brow, the ladder and the ends of other boats clear.
std::optional<glm::vec2> Yard::alongside(glm::vec2 at, float yaw, glm::vec2 half) const {
    const float along = at.x - quay.x;
    if (std::abs(std::cos(yaw)) > .24f) return {};
    for (const auto& pier : piers) {
        if (along < 6.f + half.y || along > pier.length - 2.f - half.y) continue;
        const float side = at.y - pier.centre;
        const float standOff = pier.face + half.x + .26f;
        if (std::abs(std::abs(side) - standOff) > 1.85f) continue;
        const glm::vec2 target(at.x, pier.centre + std::copysign(standOff, side));
        // A berth on the outer face can be occupied by a transverse
        // landing even when there is a gap between the resident boats.
        // Check the whole tied hull against the same boxes as the fenders.
        const auto obstructs = [&](const Site::Block& b) {
            if (b.pitch != 0.f || b.at.y - b.half.y > 2.f) return false;
            return std::abs(target.x - b.at.x) < half.y + b.half.x &&
                   std::abs(target.y - b.at.z) < half.x + b.half.z;
        };
        if (std::ranges::any_of(std::span(m_site.blocks).first(m_site.permanent), obstructs)) continue;
        const auto free = [&](const Boat& b) {
            if (b.rise > 0) return true;
            const auto d = glm::abs(b.at - target);
            return d.x > half.y + (b.sport ? 7.73f : 5.22f) + 2.f || d.y > half.x + (b.sport ? 2.1f : 1.4f) + 1.f;
        };
        if (std::ranges::all_of(boats, free)) return target;
    }
    return {};
}

// A transducer above the slip sees the concrete before the dredged bed.
// Use the top face of the same inclined box as the contact solver.
float Yard::sounding(glm::vec2 p, float bed, float level) const {
    if (!slip || std::abs(p.y - slip->at.z) > slip->half.z) return bed;
    const float x = p.x - slip->at.x;
    const float s = std::sin(slip->pitch), c = std::cos(slip->pitch);
    if (std::abs(x - s * slip->half.y) > c * slip->half.x) return bed;
    return std::max(bed, level + slip->at.y + (slip->half.y - s * x) / c);
}

bool Yard::hits(glm::vec3 point) const {
    const glm::vec2 at(point.x, point.z);
    if (point.y > 28.f || (glm::distance(at, quay) > 158.f && std::ranges::none_of(roadstead, [&](const Ship& ship) {
            return glm::distance(at, ship.at) <= glm::length(ship.half);
        }))) return false;
    return m_site.struck(point);
}
} // namespace demo::bay
