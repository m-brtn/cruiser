#include "SaltwindYard.h"
#include <quench/physics/PhysicsWorld.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <glm/gtc/constants.hpp>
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
        const glm::vec3 at{quay.x + z, y, quay.y - x};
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
            plant.yaw = glm::radians(angle + 90.f);
            continue;
        }
        if (kind == "part" || kind == "boat") {
            float angle = 0;
            line >> angle;
            const auto yaw = glm::radians(angle + 90.f);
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
                parts.push_back(
                    {name, at, yaw, size * .5f, detail, reach, name == "yard-flag", optics, glm::radians(pitch)});
                if (name == "yard-picks" || name == "yard-roll-rack") {
                    const int layouts = name == "yard-picks" ? 5 : 2;
                    auto& shelf = parts.back().shelf;
                    if (!(line >> shelf) || shelf < 0 || shelf >= layouts)
                        return Error{"Invalid Saltwind shelf layout"};
                }
            }
        } else if (kind == "body" || kind == "pier") {
            float w = 0, h = 0, d = 0, pitch = 0;
            line >> w >> h >> d >> pitch;
            if (w <= 0 || h <= 0 || d <= 0) return Error{"Invalid Saltwind body"};
            blocks.push_back({at, .5f * glm::vec3(d, h, w), glm::radians(pitch)});
            if (pitch != 0) {
                // Only a slab that reaches the water can be the launch ramp.
                // The sloping pedestrian access stays above it.
                if (y - .5f * (h + d * std::abs(std::sin(blocks.back().pitch))) < 0.f) slip = blocks.back();
            } else if (std::abs(y) < h * .5f)
                wharves.push_back({{at.x, at.z}, {d * .5f, w * .5f}}); // solids through mean water on the chart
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
            poolReach = std::max(poolReach, glm::length(glm::vec3(x, y, z)) + cutoff);
            if (work) shopReach = std::max(shopReach, glm::length(glm::vec3(x, y, z)) + cutoff);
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
            float face = 0;
            if (!work && !parts.empty() && parts.back().name.starts_with("yard-shop-")) {
                const auto& shed = parts.back();
                face = at.x < shed.at.x - .9f * shed.half.z ? -1.f : 1.f;
            }
            lamps.push_back({scene.addLight({.intensity = 0.f}),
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
            if (p.x <= 0.f && p.x >= -shop.depth && std::abs(p.z) <= .5f * shop.width) part.shop = j + 1;
        }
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
            mirrors.push_back({{at.x, 0, at.y}, side * across, .5f * (aft - fore), 0, top});
        }
    };
    sides(ferry, 7.9f, -23, 33, 13);
    sides(cat, 3.7f, -11.9f, 11.9f, 3);
    for (const auto& shop : shops)
        mirrors.push_back({shop.door, {1, 0}, .5f * shop.width, shop.base, shop.door.y + .5f * shop.rise});
    occupied.resize(piers.size() * 2 * bitts.count);
    permanent = blocks.size();
    weights.reserve(lamps.size());
    return {};
}

bool Yard::stream(SceneAssets& assets, Part& part, const glm::mat4& pose, float distance, int* startsLeft) {
    // Hold the old cut until the next is usable, then release its reference.
    constexpr std::array ranges{27.f, 95.f, 310.f};
    int want = std::max(0, part.lod);
    const float range = distance / part.detail;
    while (want < 3 && range > ranges[want]) ++want;
    while (want > 0 && range < .85f * ranges[want - 1]) --want;
    if (distance > part.reach * (part.lod < 0 ? .90f : 1.f)) want = -1;
    if (part.loading >= 0 && part.loading != want) {
        assets.removeModel(part.next);
        part.loading = -1;
    }
    if (want < 0) {
        if (part.lod >= 0) assets.removeModel(part.model);
        part.lod = -1;
        return false;
    }
    bool change = false;
    if (want != part.lod) {
        if (part.loading < 0) {
            if (startsLeft) {
                if (*startsLeft == 0) {
                    ++waiting;
                    return false;
                }
                --*startsLeft;
            }
            auto source = assets.loadModel(std::format("yard/{}-lod{}.qmodel", part.name, want));
            part.next = assets.addModel(source, pose, false);
            // The small cuts still have a silhouette. Let the renderer test
            // each mesh against the light and its apparent size. Only the
            // camera-facing glints have no physical surface at any distance.
            if (part.optics) assets.setCastsShadows(part.next, false);
            part.loading = want;
        }
        if (assets.model(part.next).ready()) {
            if (part.lod >= 0) assets.removeModel(part.model);
            part.model = part.next;
            part.lod = want;
            part.loading = -1;
            assets.setVisible(part.model, true);
            change = true;
        } else
            ++waiting;
    }
    return change;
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
    visible = staged = waiting = 0;
    glints = false;
    const auto toQuay = glm::distance(eye, glm::vec3(quay.x, level, quay.y));
    // Pool radius and the distance over which it is worth shading that
    // pool are separate from visibility of the source on the horizon.
    const bool wasShading = pools > 0;
    pools = workLights = 0;
    shadowPools = 0;
    floodlights = 0.f;
    if (wasShading || toQuay < (night ? poolReach : shopReach)) {
        // Keep 29 of Quench's 64 local slots free for the boats, channel
        // and beacon. A wide night view can also take in the transom
        // lights of both resident Anglers and one visitor. A small lamp
        // above a sign can matter more than a powerful one on the apron
        // behind the camera. Use the catalog viewing distance and keep
        // any pool reaching across the eye.
        // A continuous threshold avoids a jump when two lamps exchange rank.
        // Neither the lens nor its distant glare uses a slot.
        constexpr int budget = 35, wideBudget = budget - 3 * 2;
        const auto forward = glm::normalize(target - eye);
        const auto waterEye = eye - glm::vec3(0, level, 0);
        weights.clear();
        for (auto& lamp : lamps) {
            const auto delta = lamp.desc.position - waterEye;
            const auto distance = glm::length(delta);
            lamp.target = night || lamp.shop ? 1.f - glm::smoothstep(.50f * lamp.cutoff, lamp.cutoff, distance) : 0.f;
            if (lamp.shop && lamp.target > 0.f)
                lamp.target *= shops[lamp.shop - 1].inSight(waterEye, lamp.desc.position);
            if (lamp.target == 0.f) continue;
            const auto ahead = glm::dot(delta, forward) + lamp.desc.range;
            const auto inView = glm::smoothstep(0.f, std::max(1.f, .50f * distance), ahead);
            const auto size = lamp.cutoff / std::max(1.f, distance);
            // Prefer a broad pool over a small one of similar apparent
            // size. Compress the power ratio so this cannot drown a sign.
            // Give the opposite face of a shed less weight as we pass it.
            const auto face =
                lamp.face == 0 ? 1.f : glm::smoothstep(-1.35f, .25f, -delta.x * lamp.face / lamp.desc.range);
            lamp.weight =
                lamp.target * glm::mix(.02f, 1.f, inView) * glm::mix(.02f, 1.f, face) * lamp.fill * size * size;
            weights.push_back(lamp.weight);
        }
        const auto cutoff = [&](std::size_t count) {
            if (weights.size() <= count) return 0.f;
            std::nth_element(weights.begin(), weights.begin() + count, weights.end(), std::greater{});
            return weights[count];
        };
        // Across a 68 degree view the 106 m between the piers fits at
        // about 80 m. Ease the work lights back in on the near half
        // of the approach. These distances are visual estimates.
        const float wide = night ? glm::smoothstep(40.f, 80.f, toQuay) : 0.f;
        float threshold = cutoff(budget);
        if (wide > 0) threshold = glm::mix(threshold, cutoff(wideBudget), wide);
        // Rank the lights on the *receivers*. A lamp just behind the eye can be
        // lighting the truck in front of it. Sorting by distance to the bulb
        // alone tends to spend the last map on a wall or a nearby sign.
        std::array<Lamp*, kMaxRayLocalShadows> selected{};
        const int slots = std::clamp(depthSlots, 0, int(selected.size()));
        for (auto& lamp : lamps) {
            if (threshold > 0) lamp.target *= glm::smoothstep(threshold, 1.4f * threshold, lamp.weight);
            if (lamp.shop)
                workLights += lamp.target > 0;
            else
                floodlights = std::max(lamp.target, floodlights);
            if (!lamp.desc.castsShadows || lamp.target <= 0.f || !slots) continue;
            const auto v = lamp.desc.position - waterEye;
            const float distance = glm::length(v);
            const float range = lamp.desc.range;
            // The dispenser's short cone can still show in the water astern.
            // Keep it eligible for a depth map while its highlight is in range.
            const float reach = lamp.key ? (lamp.shop ? 57.f : std::max(range * 4.f, lamp.desc.highlightRange))
                                         : std::min(28.f, range + 8.f);
            if (distance > reach * (lamp.shadow ? 1.12f : 1.f)) continue;
            const auto centre = v + lamp.desc.direction * (.44f * range);
            const float front = glm::smoothstep(-.44f * range, .14f * range, glm::dot(centre, forward));
            const float nearby = 1.f + glm::dot(centre, centre) / (.21f * range * range);
            lamp.rank = lamp.target * lamp.fill * (.08f + .92f * front) / nearby;
            if (lamp.key) lamp.rank *= 2.4f;
            if (lamp.shadow) lamp.rank *= 1.22f; // Hold a layer through small changes of view.
            auto* next = &lamp;
            for (int i = 0; i < slots && next; ++i)
                if (!selected[i] || next->rank > selected[i]->rank) std::swap(selected[i], next);
        }
        for (auto& lamp : lamps) {
            const float gain = lamp.target;
            const bool shadow = std::find(selected.begin(), selected.end(), &lamp) != selected.end();
            shadowPools += shadow;
            if (gain > 0) ++pools;
            if (gain == lamp.gain && shadow == lamp.shadow) continue;
            lamp.gain = gain;
            lamp.shadow = shadow;
            auto desc = lamp.desc;
            desc.castsShadows = shadow;
            desc.position.y += level;
            desc.intensity *= gain;
            assets.scene().setLight(lamp.id, desc);
        }
    }

    // At sea, one catalog batch stands for the buildings. Start loading
    // behind it 40 m before the switch. Keep the same thresholds for a
    // visible change, even if the boat turns back halfway through.
    constexpr float showStreet = 510.f, prepareStreet = 550.f, showFrontage = 575.f;
    const bool remote = toQuay > (grouped() ? showStreet : showFrontage);
    bool loaded = false;
    if (remote) {
        const auto at = frontage.at + glm::vec3(0, level, 0);
        const auto pose = glm::rotate(glm::translate(glm::mat4(1), at), frontage.yaw, glm::vec3(0, 1, 0));
        loaded = stream(assets, frontage, pose, toQuay);
        if (grouped())
            localModels = toQuay <= (localModels ? showFrontage : prepareStreet);
        else if (toQuay > frontage.reach)
            localModels = false;
    } else {
        if (frontage.loading >= 0) {
            assets.removeModel(frontage.next);
            frontage.loading = -1;
        }
        localModels = true;
    }
    if (grouped() && (loaded || lit != night))
        assets.setInstanceColor(frontage.model, glm::vec4(1), {night ? 1.f : 0.f, 0, 0, 0});
    // Pace new requests only while the scene still wants the distant
    // view. A fast flyby can need the rest before the queue has drained.
    const bool preparing = grouped() && remote;
    int startsLeft = 2;
    for (auto& part : parts) {
        const bool fixed = !part.flag && !part.optics;
        if (fixed && !localModels) {
            if (part.lod >= 0 || part.loading >= 0) stream(assets, part, glm::mat4(1), 1e6f);
            continue;
        }
        auto at = part.at + glm::vec3(0, level, 0);
        float angle = part.yaw;
        glm::vec4 custom(night ? 1.f : 0.f, 0, 0, 0);
        if (part.optics) {
            custom = {1, level, 0, 2};
        } else if (part.flag) {
            at.z += 1.8f; // catalog pivot back to the hoist
            const auto air = fresher * weather.windAt(at);
            breeze = {air.x, air.z};
            const float speed = glm::length(breeze);
            // In a calm the collars keep their last bearing. When the wind
            // shifts, let the centre of the bunting swing at the local wind
            // speed. The effective radius of the folds is an estimate.
            if (speed > .015f) {
                const float aim = std::atan2(-breeze.y, breeze.x);
                const float turn = std::remainder(aim - angle, glm::two_pi<float>());
                const float arm = glm::mix(.3f, 1.68f, glm::smoothstep(.55f, 4.65f, speed));
                const float sweep = speed * dt / arm;
                angle = part.lod < 0 || std::abs(turn) <= sweep ? aim : angle + std::copysign(sweep, turn);
                part.yaw = angle;
            }
            fly = {std::cos(angle), -std::sin(angle)};
            at += glm::vec3(fly.x, 0, fly.y) * (1.8f + .106f); // outer edge of the two collars
            custom = {custom.x, speed, part.at.z * .341f, 1};
        } else if (part.shop) {
            // The common floor plan supplies the dimensions in the shader.
            // One mesh serves several distinct sets of stock on the shelves.
            custom = {custom.x, float(part.shelf), 0.f, .125f * float(part.shop)};
        }
        auto pose = glm::rotate(glm::translate(glm::mat4(1), at), angle, glm::vec3(0, 1, 0));
        if (part.pitch != 0.f) pose = glm::rotate(pose, part.pitch, glm::vec3(1, 0, 0));
        // Measure clearance to the nearest point of the oriented bounds.
        // A sphere around an 84 m pier put the entire fairway in the finest cut.
        const auto local = glm::transpose(glm::mat3(pose)) * (eye - at) - glm::vec3(0, part.half.y, 0);
        const float distance = glm::length(glm::max(glm::abs(local) - part.half, glm::vec3(0)));
        const bool change = stream(assets, part, pose, part.optics && !night ? 1e6f : distance,
                                   preparing && fixed && part.lod < 0 ? &startsLeft : nullptr);
        if (part.lod < 0) continue;
        if (fixed && grouped()) {
            if (change) assets.setVisible(part.model, false);
            ++staged;
        } else
            ++visible;
        if (part.optics) glints = true;
        if (part.flag) assets.setTransform(part.model, pose, change);
        if (change || part.flag || lit != night) assets.setInstanceColor(part.model, glm::vec4(1), custom);
    }
    if (grouped() && !remote && !waiting) {
        stream(assets, frontage, glm::mat4(1), 1e6f);
        for (const auto& p : parts)
            if (p.lod >= 0 && !p.flag && !p.optics) assets.setVisible(p.model, true);
        visible += staged;
        staged = 0;
    }
    if (grouped()) ++visible;
    lit = night;
}

namespace {
// Starboard horn centres in the same frame as the four fleet exports. Port
// mirrors the starboard castings. The rubber edges include the bathing step.
struct Hardware {
    glm::vec2 half;
    glm::vec3 bow, quarter, spring;
};
constexpr Hardware hardware(Yard::Hull hull) {
    switch (hull) {
    case Yard::Hull::Sport:
        return {{2.09f, 7.73f}, {.772f, 1.68f, -5.70f}, {1.908f, 1.24f, 3.74f}, {1.986f, 1.31f, .55f}};
    case Yard::Hull::Angler:
        return {{1.391f, 5.22f}, {.634f, 1.49f, -3.312f}, {1.202f, 1.02f, 3.139f}, {1.231f, 1.11f, -.053f}};
    case Yard::Hull::Jet:
        return {{1.20f, 2.90f}, {.727f, .862f, -2.388f}, {1.041f, .645f, 1.73f}, {1.056f, .901f, -1.147f}};
    case Yard::Hull::Bowrider:
        return {{1.30f, 4.08f}, {.693f, .953f, -2.516f}, {1.049f, .768f, 2.079f}, {1.111f, 1.024f, .932f}};
    }
}
} // namespace

glm::vec2 Yard::envelope(Hull hull) { return hardware(hull).half; }

std::vector<perch::Fixture> Yard::fixtures() const {
    std::vector<perch::Fixture> out;
    for (const auto& part : parts) {
        if (part.flag || part.optics) continue;
        auto pose = glm::rotate(glm::translate(glm::mat4(1), part.at), part.yaw, glm::vec3(0, 1, 0));
        if (part.pitch != 0.f) pose = glm::rotate(pose, part.pitch, glm::vec3(1, 0, 0));
        out.push_back({part.name, pose});
    }
    return out;
}

std::vector<perch::Bulk> Yard::bulks() const {
    std::vector<perch::Bulk> out;
    for (const auto& b : std::span(blocks).first(permanent))
        if (b.pitch == 0) out.push_back({b.at, b.half, b.yaw});
    return out;
}

// Visiting boats already have a Jolt body while another boat is at the
// helm. Include that same box in the rail contacts and aircraft checks.
void Yard::visitor(glm::vec2 at, float yaw, glm::vec2 half) {
    blocks.push_back({{at.x, 0, at.y}, {half.x, .68f, half.y}, 0, yaw});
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
    const auto h = hardware(hull);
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
                const auto change = stream(assets, part, pose, distance);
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
    for (; i < ropes.size(); ++i) stream(assets, ropes[i], glm::mat4(1), 1e6f);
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
        const auto obstructs = [&](const Block& b) {
            if (b.pitch != 0.f || b.at.y - b.half.y > 2.f) return false;
            return std::abs(target.x - b.at.x) < half.y + b.half.x &&
                   std::abs(target.y - b.at.z) < half.x + b.half.z;
        };
        if (std::ranges::any_of(std::span(blocks).first(permanent), obstructs)) continue;
        const auto free = [&](const Boat& b) {
            if (b.rise > 0) return true;
            const auto d = glm::abs(b.at - target);
            return d.x > half.y + (b.sport ? 7.73f : 5.22f) + 2.f || d.y > half.x + (b.sport ? 2.1f : 1.4f) + 1.f;
        };
        if (std::ranges::all_of(boats, free)) return target;
    }
    return {};
}

// The hydrostatic box ends before the stem and swim step. Resist contact
// at the projecting sheer as well, without changing buoyancy or inertia.
// Stations (half breadth, distance aft) measured on Saltwind's full cuts.
// Last points include the drives, measured down and straight ahead. Their
// contact envelopes are estimates when the helm or trim is off centre.
// This is an approximation of the compression of the pile fenders.
void Yard::fenders(PhysicsWorld& world, const JPH::BodyID& id, Hull hull, float mass) {
    constexpr std::array<std::array<glm::vec2, 9>, 4> rails{{
        {{{0, -7.27f},
          {.79f, -5.98f},
          {1.37f, -4.68f},
          {1.78f, -3.39f},
          {2.08f, -.81f},
          {2.09f, .49f},
          {1.93f, 5.65f},
          {1.79f, 6.95f},
          {.87f, 7.73f}}},
        {{{0, -4.32f},
          {.81f, -3.5f},
          {1.11f, -2.69f},
          {1.35f, -1.07f},
          {1.39f, .56f},
          {1.33f, 3.81f},
          {1.21f, 4.62f},
          {.85f, 5.21f},
          {0, 5.22f}}},
        {{{0, -2.9f},
          {.92f, -2.37f},
          {1.08f, -1.85f},
          {1.18f, -.79f},
          {1.2f, .26f},
          {1.14f, 1.85f},
          {1.1f, 2.37f},
          {1.04f, 2.9f},
          {0, 2.90f}}},
        {{{0, -3.26f},
          {.92f, -2.66f},
          {1.15f, -2.07f},
          {1.28f, -.87f},
          {1.30f, .32f},
          {1.27f, 1.51f},
          {1.2f, 2.7f},
          {1.16f, 3.3f},
          {0, 4.08f}}},
    }};
    auto& bodies = world.bodies();
    const auto at = bodies.GetCenterOfMassPosition(id);
    const auto rotation = bodies.GetRotation(id);
    const auto half = envelope(hull);
    for (const auto& b : blocks) {
        // Check the sheer against the occupied lift, the quay and moored
        // vessels too. Leave the pitched slab to the solid hull contact.
        if (b.pitch != 0 || b.at.y - b.half.y > 2.f) continue;
        const float reach = half.y + 1.f;
        const float s = std::sin(b.yaw), c = std::cos(b.yaw);
        const glm::vec2 along{c, -s}, across{s, c}, extent{b.half.x, b.half.z};
        auto localPoint = [&](JPH::RVec3Arg p) {
            const glm::vec2 d{float(p.GetX()) - b.at.x, float(p.GetZ()) - b.at.z};
            return glm::vec2(glm::dot(d, along), glm::dot(d, across));
        };
        if (glm::any(glm::greaterThan(glm::abs(localPoint(at)), extent + reach))) continue;
        float compression = 0;
        JPH::Vec3 normal = JPH::Vec3::sZero();
        JPH::RVec3 contact = at;
        for (auto p : rails[int(hull)]) {
            for (float side : {-1.f, 1.f}) {
                const auto point = at + rotation * JPH::Vec3(p.x * side, 0, p.y);
                const auto q = localPoint(point);
                const auto out = glm::abs(q) - extent;
                const float gap = out.x > 0 && out.y > 0 ? glm::length(out) : std::max(out.x, out.y);
                closest = std::min(closest, gap);
                const float depth = .035f - gap;
                if (depth <= compression) continue;
                compression = depth;
                const auto n = out.x > out.y ? along * std::copysign(1.f, q.x) : across * std::copysign(1.f, q.y);
                normal = JPH::Vec3(n.x, 0, n.y);
                contact = point;
            }
        }
        if (compression <= 0.f) continue;
        const float rate = bodies.GetPointVelocity(id, contact).Dot(normal);
        const float lever = (contact - at).Cross(normal).GetY();
        const float effective = mass / (1.f + 3.f * lever * lever / glm::dot(half, half));
        const float reaction = std::max(0.f, 1750.f * std::min(.4f, compression) - 57.f * rate);
        bodies.AddForce(id, normal * (effective * reaction), contact);
    }
}

void Yard::build(PhysicsWorld& world, float level) const {
    // All solids persist in the world's broad phase while their meshes stream.
    for (const auto& b : std::span(blocks).first(permanent)) {
        const auto h = b.half;
        const JPH::BodyCreationSettings body(
            new JPH::BoxShape(JPH::Vec3(h.x, h.y, h.z)), JPH::RVec3(b.at.x, b.at.y + level, b.at.z),
            JPH::Quat::sRotation(JPH::Vec3::sAxisY(), b.yaw) * JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), -b.pitch),
            JPH::EMotionType::Static, PhysicsLayers::kStatic);
        world.bodies().CreateAndAddBody(body, JPH::EActivation::DontActivate);
    }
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
    for (const auto& b : blocks) {
        auto d = point - b.at;
        if (b.yaw != 0) {
            const float s = std::sin(b.yaw), c = std::cos(b.yaw);
            d = {c * d.x - s * d.z, d.y, s * d.x + c * d.z};
        }
        if (std::abs(d.z) > b.half.z) continue;
        const float s = std::sin(b.pitch), c = std::cos(b.pitch);
        if (std::abs(c * d.x - s * d.y) < b.half.x && std::abs(s * d.x + c * d.y) < b.half.y) return true;
    }
    return false;
}
} // namespace demo::bay
