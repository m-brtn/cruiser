// Water: a sea around a small island (docs/water.md). The island's beach runs into a lagoon two to three metres deep
// over sand, seagrass and rock, closed by a reef, beyond which the bottom drops away: the water's colour is its depth
// and what lies under it. A pier with a moored boat and three buoys ride the waves the picture shows: they ask
// water::Surface, the same wave field evaluated on the CPU, where the surface is. The sea state (wind, swell,
// choppiness), the water's look and the quality level are the section's controls; views from the beach, from the
// air and out on the open sea. The weather's presets put rain, snow or a thunderstorm over it; at night the moon
// takes the sun's place, and the mounted lamps on the piers and the boat light the water.
//
//
// The island and its rocks are the water's bed (InstanceDesc::waterBed): the waves fade over their shallows, the long
// ones first, foam washes up the beach, and what floats takes the same water (water::Waves::shoals). Under way the
// boat is a body
// in a physics world of its own: quench_physics' Buoyancy holds it on the waves, an engine and a rudder move it, it
// leaves a wake (Scene::addWake) and throws spray at the bow (BowSpray); moored it rides the waves where it
// lies, as the buoys do.

#include "../Slices.h"
#include "../BoatShow.h"
#include "../MenuChart.h"
#include "BerthLights.h"
#include "BiminiSound.h"
#include "BoatWater.h"
#include "PilotSurfaces.h"
#include "BoatYard.h"
#include "BowFan.h"
#include "BowWater.h"
#include "Bowrider.h"
#include "BridgeDisplay.h"
#include "CayAirframeSound.h"
#include "CayGlass.h"
#include "CayInstruments.h"
#include "CayRig.h"
#include "CayVapour.h"
#include "CoastGeometry.h"
#include "CockpitWater.h"
#include "GlassSurge.h"
#include "HelmStation.h"
#include "TurboBlur.h"
#include "SandCloud.h"
#include "SlamBurst.h"
#include "WashStreams.h"
#include "WetGlass.h"
#include "WindlassSound.h"
#include "WiperSound.h"
#include "WorkHelm.h"
#if CRUISER_PAGES
#include "CoastPages.h"
#endif
#include "AnchorWater.h"
#include "AtAnchor.h"
#include "BayGrass.h"
#include "BayGulls.h"
#include "BayShelter.h"
#include "BaySurf.h"
#include "BayShowers.h"
#include "BayStands.h"
#include "BayWater.h"
#include "BaySummits.h"
#include "BayWoods.h"
#include "CoralGarden.h"
#include "Cruiser.h"
#include "CruiserEnamel.h"
#include "CruiserMenu.h"
#include "DeckCamera.h"
#include "Demo.h"
#include "DriveWash.h"
#include "DryTransom.h"
#include "EngineMenu.h"
#include "EngineRevs.h"
#include "EngineStartDelay.h"
#include "FastbackModel.h"
#include "Flamingo.h"
#include "FleetBoat.h"
#include "FlightCloud.h"
#include "FleetLights.h"
#include "Gloss.h"
#include "GreatBay.h"
#include "Harbour.h"
#include "HarbourBoat.h"
#include "HarbourMenu.h"
#include "Hardwood.h"
#include "HelmConsole.h"
#include "HelmDisplay.h"
#include "HelmMeters.h"
#include "HullWind.h"
#include "IdleWater.h"
#include "InboardSound.h"
#include "KeeperHouse.h"
#include "KeyWoods.h"
#include "Lanyard.h"
#include "LastLightChart.h"
#include "LastLightDisplay.h"
#include "LastLightPatrol.h"
#include "LastLightRadio.h"
#include "LastLightSignal.h"
#include "LightStation.h"
#include "MarineHorn.h"
#include "OutKeys.h"
#include "OutboardMotorSound.h"
#include "OutboardSound.h"
#include "Pier.h"
#include "PilotHead.h"
#include "QuayCafe.h"
#include "RoadAggregate.h"
#include "RoofHatchSound.h"
#include "RoofPanel.h"
#include "Port.h"
#include "SaltwindYard.h"
#include "ScreenGate.h"
#include "ScreenGateSound.h"
#include "SeaLight.h"
#include "Ships.h"
#include "ShoreShadows.h"
#include "SpitChart.h"
#include "SpitWeather.h"
#include "StrandKey.h"
#include "StrategyControls.h"
#include "StrategyFoam.h"
#include "StrategyGroves.h"
#include "StrategyHorizon.h"
#include "StrategyShelf.h"
#include "SurfSound.h"
#include "TwinDrive.h"
#include "VehicleAudio.h"
#include "YachtRide.h"
#include "YardSeabed.h"

#if __has_include(<quench/SimulationLod.h>)
#define CRUISER_SIM_LOD 1
#include <quench/SimulationLod.h>
#else
#define CRUISER_SIM_LOD 0
#endif
#include <quench/assets/AssetManager.h>
#include <quench/assets/Model.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>
#include <quench/physics/Buoyancy.h>
#include <quench/physics/HullSlam.h>
#include <quench/physics/PhysicsWorld.h>
#include <quench/render/BowSpray.h>
#include <quench/render/Daylight.h>
#include <quench/render/SceneAssets.h>
#if __has_include(<quench/render/MeshStream.h>)
#include <quench/render/MeshStream.h>
#define CRUISER_TREE_STREAM 1
#else
#define CRUISER_TREE_STREAM 0
#endif
#include <quench/water/Water.h>
#include <quench/weather/TreeWind.h>
#include <quench/weather/Weather.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <memory>
#include <vector>

#ifdef CRUISER_STUDIO
#include "Director.h"
#endif

namespace demo {
namespace {

using namespace quench;
using namespace quench::render;
using namespace coast;
namespace wx = quench::weather;

using strategy::Vessel;
constexpr std::array<const char*, 11> kModels{"Bowrider", "Sport cruiser", "Motor yacht", "Jet 190",
                                             "Sloop 22", "Tiki 26",       "Spark 90", "Gale 38", "Angler", "Thunder", "Squall 33"};

enum class View : int {
    Lagoon,
    Beach,
    Air,
    Pier,
    OpenSea,
    Low,
    Under,
    Island,
    Lighthouse,
    Spit,
    Cay,
    Keys,
    Reef,
    Sound,
    Street,
    Yacht,
    Palms,
    Eelgrass,
    Quay,
    Garden,
    Tubes,
    Count
};
constexpr std::array<const char*, std::size_t(View::Count)> kViewNames{
    "Over the lagoon", "On the beach",    "From the air", "At the pier",   "Open sea",
    "Into the sun",    "Under the water", "Island town",  "Lighthouse",    "Sand spit",
    "Coral beach",     "Over the keys",   "Patch reefs",  "Eastern sound", "Coral Key lane",
    "Anchored yacht",  "Outer palms",     "Eelgrass",     "Quay road", "East reef", "Tube sponges"};
// The yacht and the aircraft from their chase cameras, with room to orbit (m).
constexpr float kNearReach = 80.f;

constexpr std::array<std::string_view, std::size_t(View::Count)> kViewIds{
    "lagoon", "beach", "air",  "pier",  "sea",    "low",   "under", "island",   "lighthouse", "spit",
    "cay",    "keys",  "reef", "sound", "street", "yacht", "palms", "eelgrass", "quay",
    "garden", "tubes"};

using departure::kSeas;
using departure::kSkies;
using departure::SeaPreset;
using departure::skyIndex;
using departure::SkyPreset;
using departure::stormy;

using departure::SeaControls;
using departure::LookPreset;
using departure::blowingFrom;
using departure::kLooks;
using departure::kStormCruiseSea;
using departure::waterfrontSea;

// The lamps' light: the lanterns over the water, and the lamps under it, whose light the water turns to its own
// colour within a few metres.
constexpr glm::vec3 kWarmLight{1.0f, 0.66f, 0.36f};
constexpr glm::vec3 kPaleLight{0.8f, 1.0f, 0.88f};

float seaFloor(glm::vec2 p) { return island::seabed(p, groundAt(p).height); }

// The same irregular beds drive the close leaves and the distant silt.
constexpr std::array kBeds{glm::vec2(20, -162), glm::vec2(13, -146), glm::vec2(122, -109), glm::vec2(52, -188),
                           glm::vec2(84, -352), glm::vec2(94, -189), glm::vec2(106, -195), glm::vec2(97, -201),
                           glm::vec2(-230, -248), glm::vec2(-241, -255), glm::vec2(-220, -168)};
float bedCover(glm::vec2 p) {
    float distance2 = 81.f;
    for (const auto& centre : kBeds) {
        const auto d = p - centre;
        distance2 = std::min(distance2, glm::dot(d, d));
    }
    if (distance2 >= 81.f) return 0.f;
    const float channel = fbm(p / glm::vec2(4.7f, 2.6f), 3);
    const float edge = distance2 + 37.f * (valueNoise(p / 2.1f) - .5f);
    return (1.f - glm::smoothstep(22.f, 78.f, edge)) * glm::smoothstep(.21f, .49f, channel);
}

// The ground's colour (linear) and, in alpha, how much grass grows there: sand and, under the water, sand, seagrass
// and rock. The sand surface (shaders/sand.hlsl) draws the grass with a ragged edge from the alpha and adds what is
// finer than a texel; without it (`baked`) the grass is blended in here.
glm::vec4 groundColor(glm::vec2 p, const Ground& g, bool baked) {
    const float mottle = valueNoise(p / 6.0f);
    const float fine = valueNoise(p / 1.7f);
    const float coral = glm::smoothstep(97.f, 118.f, p.x) * (1.f - glm::smoothstep(-97.f, -50.f, p.y));
    const auto sand = glm::mix(glm::vec3(0.5f, 0.405f, 0.26f), glm::vec3(0.84f, 0.785f, 0.663f), coral) *
                      (0.9f + 0.14f * mottle + 0.06f * fine);
    if (g.height > 0.0f) {
        const float line = 2.05f + 2.15f * (fbm(p / 10.0f, 3) - 0.5f);
        const float grown = std::max(glm::smoothstep(line - 0.7f, line + 0.7f, g.height),
                                     glm::smoothstep(1.2f, 1.61f, g.height) * 0.82f);
        if (!baked) return {sand, grown};
        const glm::vec3 grass = glm::mix(glm::vec3(0.07f, 0.13f, 0.035f), glm::vec3(0.17f, 0.22f, 0.07f),
                                         fbm(p / 9.0f + glm::vec2(5.0f, 2.0f), 2));
        return {glm::mix(sand, grass, glm::smoothstep(0.3f, 0.7f, grown)), 0.0f};
    }
    const float littoral = glm::smoothstep(91.f, 125.f, std::abs(p.x)) * (1.f - glm::smoothstep(1.8f, 3.8f, -g.height));
    const auto bed = glm::mix(glm::vec3(0.58f, 0.52f, 0.38f), glm::vec3(0.48f, 0.415f, 0.298f), littoral) *
                     (0.9f + 0.16f * mottle + littoral * 0.19f * (fine - 0.5f));
    // Rubble and pavement around the corals, ochre on the crests, olive where less light arrives.
    const float shallow = 1.f - glm::smoothstep(1.9f, 4.2f, -g.height);
    const float reef = reefCover(p, g);
    const glm::vec3 crust = glm::mix(glm::vec3(0.062f, 0.066f, 0.03f), glm::vec3(0.17f, 0.118f, 0.05f),
                                     glm::clamp(0.25f + 0.55f * shallow + 0.5f * (fine - 0.5f), 0.f, 1.f));
    const glm::vec3 pavement = glm::mix(glm::vec3(0.31f, 0.27f, 0.185f), glm::vec3(0.45f, 0.375f, 0.265f), fine);
    // Seagrass in meadows where the lagoon is deep enough, not on rock.
    const float inlet = glm::smoothstep(98.f, 110.f, p.x) * (1.f - glm::smoothstep(137.f, 151.f, p.x)) *
                        glm::smoothstep(-125.f, -118.f, p.y) * (1.f - glm::smoothstep(-100.f, -90.f, p.y));
    const float eelgrass =
        inlet * glm::smoothstep(0.45f, 0.78f, -g.height) * glm::smoothstep(0.49f, 0.66f, fbm(p / glm::vec2(11, 5), 3));
    const float shoal = littoral * glm::smoothstep(0.44f, 1.52f, -g.height) *
                        glm::smoothstep(0.47f, 0.68f, fbm(p / 17.f + glm::vec2(32, -9), 3) + 0.12f * (fine - 0.5f));
    const float meadow =
        std::max(std::max(eelgrass, shoal), glm::smoothstep(0.52f, 0.6f, fbm(p / 52.0f + glm::vec2(41.0f, 13.0f), 3)) *
                                                glm::smoothstep(1.2f, 2.0f, -g.height) * (0.75f + 0.25f * fine));
    const glm::vec3 grass = glm::mix(glm::vec3(0.02f, 0.05f, 0.02f), glm::vec3(0.05f, 0.1f, 0.04f), mottle);
    const auto bare = glm::mix(bed, glm::vec3(0.745f, 0.755f, 0.65f) * (0.86f + 0.19f * mottle), coral);
    const float cover =
        bedCover(p) * glm::smoothstep(0.55f, 1.1f, -g.height) * (1.f - glm::smoothstep(5.5f, 7.5f, -g.height));
    const float growth =
        std::max(cover, meadow * (1.f - 0.81f * coral) * (1.f - g.halo)) * (1.f - g.rock) * (1.f - reef);
    const auto base = glm::mix(glm::mix(bare, pavement, 0.7f * g.rock), crust, reef);
    if (!baked) return {base, growth};
    return {glm::mix(base, grass, growth * 0.92f * (1.f - g.coral)), 0.f};
}

// The ground's grid: cells of kFineCell out to kFine of them from the middle, then kCoarse growing ones out to
// kGroundRadius, where the bottom is far too deep to show.
constexpr int kFine = 160;
static_assert(float(kFine) * kFineCell == kNorthStart);
constexpr int kCoarse = 40;
constexpr float kGroundRadius = 2600.0f;
constexpr int kGroundSide = 2 * (kFine + kCoarse) + 1;

float gridPosition(int i) {
    const int a = std::abs(i);
    float x = kFineCell * float(std::min(a, kFine));
    if (a > kFine) {
        const float k = float(a - kFine);
        const float grow = (kGroundRadius - kFineCell * float(kFine + kCoarse)) / float(kCoarse * kCoarse);
        x += kFineCell * k + grow * k * k;
    }
    return i < 0 ? -x : x;
}

// The side of the square the ground's colour texture covers (m).
constexpr float kTextureSpan = 1280.0f;
constexpr int kTextureSize = 1024;

MeshData groundMesh(const std::array<island::Bluff, 2>& bluffs) {
    MeshData mesh;
    const int half = kFine + kCoarse, side = kGroundSide;
    // Continue north at six metres per row along the inhabited key.
    // The open sea beyond it can use the coarse grid again.
    constexpr int extra = 142, rows = kGroundSide + extra;
    const auto north = [](int j) {
        if (j <= kFine) return gridPosition(j);
        if (j <= kFine + extra) return kNorthStart + float(j - kFine) * kNorthRow;
        const auto d = gridPosition(j - extra);
        return d + extra * kNorthRow * (kGroundRadius - d) / (kGroundRadius - kNorthStart);
    };
    std::vector<Ground> heights(std::size_t(side) * std::size_t(rows));
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < side; ++i)
            heights[std::size_t(j * side + i)] = groundAt({gridPosition(i - half), north(j - half)});
    const auto at = [&](int i, int j) {
        return heights[std::size_t(std::clamp(j, 0, rows - 1) * side + std::clamp(i, 0, side - 1))].height;
    };
    // Include both refined strips in the initial allocation. Appending
    // the first strip would otherwise reallocate the entire island.
    constexpr int nx = 34 * kDivisions, nz = 66 * kDivisions;
    constexpr auto stripVertices = std::size_t(nx + 1) * (nz + 1);
    constexpr auto extraCells = std::size_t(nx) * nz - (nx / kDivisions) * (nz / kDivisions);
    mesh.vertices.reserve(heights.size() + bluffs.size() * stripVertices);
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < side; ++i) {
            const float x = gridPosition(i - half), z = north(j - half);
            const float dx = gridPosition(std::min(i + 1, side - 1) - half) - gridPosition(std::max(i - 1, 0) - half);
            const float dz = north(std::min(j + 1, rows - 1) - half) - north(std::max(j - 1, 0) - half);
            const glm::vec3 normal = glm::normalize(
                glm::vec3(-(at(i + 1, j) - at(i - 1, j)) / dx, 1.0f, -(at(i, j + 1) - at(i, j - 1)) / dz));
            mesh.vertices.push_back({{x, at(i, j), z},
                                     normal,
                                     {x / kTextureSpan + 0.5f, z / kTextureSpan + 0.5f},
                                     glm::vec4(1, 1, 1, 1.f - heights[std::size_t(j * side + i)].coral),
                                     glm::vec4(1.0f, 0.0f, 0.0f, 1.0f)});
        }
    mesh.indices.reserve((std::size_t(side - 1) * (rows - 1) + bluffs.size() * extraCells) * 6);
    for (int j = 0; j + 1 < rows; ++j)
        for (int i = 0; i + 1 < side; ++i) {
            const auto a = std::uint32_t(j * side + i), b = a + 1, c = a + std::uint32_t(side), d = c + 1;
            const auto corner = mesh.vertices[a].position;
            if (nearStrand({corner.x + kFineCell * 0.5f, corner.z + kFineCell * 0.5f})) continue;
            mesh.indices.insert(mesh.indices.end(), {a, c, b, b, c, d});
        }
    // Refine only the beaches. The outer row follows the existing coarse
    // triangles exactly where the two resolutions meet.
    for (const auto& bluff : bluffs) {
        const float x0 = bluff.origin.x < 0 ? -180.f : 95.f;
        constexpr float cell = kFineCell / kDivisions;
        const auto base = std::uint32_t(mesh.vertices.size());
        for (int j = 0; j <= nz; ++j)
            for (int i = 0; i <= nx; ++i) {
                const glm::vec2 p{x0 + i * cell, -150.f + j * cell};
                const Ground sample = groundAt(p);
                float h = sample.height;
                if (i == 0 || i == nx || j == 0 || j == nz) {
                    const glm::vec2 a = glm::floor(p / kFineCell) * kFineCell;
                    const auto delta = (p - a) / kFineCell;
                    h = glm::mix(groundAt(a).height, groundAt(a + glm::vec2(kFineCell, 0)).height, delta.x) +
                        (groundAt(a + glm::vec2(0, kFineCell)).height - groundAt(a).height) * delta.y;
                }
                const glm::vec3 pos{p.x, h, p.y};
                mesh.vertices.push_back({pos, island::up, p / kTextureSpan + 0.5f,
                                         glm::vec4(glm::vec3(bluff.light(pos)), 1.f - sample.coral),
                                         glm::vec4(1, 0, 0, 1)});
            }
        const auto stride = std::uint32_t(nx + 1);
        for (int j = 0; j <= nz; ++j)
            for (int i = 0; i <= nx; ++i) {
                const auto k = base + std::uint32_t(j) * stride + i;
                const auto dx =
                    mesh.vertices[i == nx ? k : k + 1].position - mesh.vertices[i == 0 ? k : k - 1].position;
                const auto dz =
                    mesh.vertices[j == nz ? k : k + stride].position - mesh.vertices[j == 0 ? k : k - stride].position;
                mesh.vertices[k].normal = glm::normalize(glm::cross(dz, dx));
                if (i < nx && j < nz)
                    mesh.indices.insert(mesh.indices.end(), {k, k + stride, k + 1, k + 1, k + stride, k + stride + 1});
            }
    }
    return mesh;
}

std::byte srgbByte(float linear) {
    const float c = std::clamp(linear, 0.0f, 1.0f);
    const float s = c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
    return std::byte(std::uint8_t(std::lround(s * 255.0f)));
}

void groundTexture(std::span<std::byte> pixels, bool baked, int first, int end) {
    for (int y = first; y < end; ++y)
        for (int x = 0; x < kTextureSize; ++x) {
            const glm::vec2 p((float(x) + 0.5f) / float(kTextureSize) * kTextureSpan - 0.5f * kTextureSpan,
                              (float(y) + 0.5f) / float(kTextureSize) * kTextureSpan - 0.5f * kTextureSpan);
            const glm::vec4 color = groundColor(p, groundAt(p), baked);
            std::byte* out = &pixels[(std::size_t(y) * std::size_t(kTextureSize) + std::size_t(x)) * 4];
            out[0] = srgbByte(color.r);
            out[1] = srgbByte(color.g);
            out[2] = srgbByte(color.b);
            out[3] = std::byte(std::uint8_t(std::lround(std::clamp(color.a, 0.0f, 1.0f) * 255.0f)));
        }
}

// Coarse colour and elevation seen in the cruiser glazing. Each texel covers two metres.
// Alpha holds height above sea level in eighths of a metre.
Result<TextureId> coastReflection(Scene& scene, const island::Waterfront& town,
                                  std::span<const island::KeyWoods> woods) {
    using glm::vec2;
    using glm::vec3;
    constexpr int width = 320, height = 683;
    constexpr vec2 origin(-192, -152);
    std::vector<std::byte> pixels(width * height * 4);
    const auto write = [&](int x, int z, float top, const vec3& tint) {
        auto* pixel = pixels.data() + (z * width + x) * 4;
        const auto level = std::byte(int(std::clamp(top * 8.f, 0.f, 255.f)));
        if (level <= pixel[3]) return;
        for (int k = 0; k < 3; ++k) pixel[k] = std::byte(int(255 * glm::clamp(tint[k], 0.f, 1.f)));
        pixel[3] = level;
    };
    for (int z = 0; z < height; ++z)
        for (int x = 0; x < width; ++x) {
            const float h = groundAt(origin + vec2(2 * x + 1, 2 * z + 1)).height;
            if (h > 0) write(x, z, h, h < 1.3f ? vec3(0.66f, 0.56f, 0.39f) : vec3(0.15f, 0.19f, 0.065f));
        }
    const auto stamp = [&](vec2 at, vec2 half, float top, vec3 tint, bool crown) {
        const vec2 lo = (at - half - origin) * 0.5f, hi = (at + half - origin) * 0.5f;
        for (int z = std::max(0, int(lo.y)); z < height && z < hi.y; ++z)
            for (int x = std::max(0, int(lo.x)); x < width && x < hi.x; ++x) {
                const auto d = (origin + vec2(2 * x + 1, 2 * z + 1) - at) / half;
                const float f = crown ? 1.f - glm::dot(d, d) : 1.f;
                if (f > 0) write(x, z, top * (0.72f + 0.28f * f), tint * (0.62f + 0.38f * f));
            }
    };
    for (const auto& b : town.footprints) stamp(b.at, b.half, b.top, b.tint, false);
    for (const auto& g : town.gardens)
        stamp(g.at, vec2(g.scale * (g.palm ? 3.2f : 4.3f)), g.h + g.scale * (g.palm ? 12.f : 8.f),
              g.palm ? vec3(0.14f, 0.19f, 0.06f) : vec3(0.057f, 0.118f, 0.046f), true);
    for (const auto& wood : woods)
        for (const auto& plant : wood.plants)
            if (plant.kind == island::KeyWoods::Kind::Tree)
                stamp({plant.at.x, plant.at.z}, vec2(.85f * plant.crown), plant.at.y + plant.top,
                      vec3(0.057f, 0.118f, 0.046f), true);
    return scene.addTexture(
        {.width = width, .height = height, .pixels = pixels, .srgb = false, .name = "coastal skyline"});
}

// ---- things made of parts

// A closed post: a cylinder with a lid.
void appendPost(MeshData& to, glm::vec3 foot, float radius, float height, const glm::vec3& color) {
    append(to, cylinderMesh(radius, height * 0.5f, 12), placed(foot + glm::vec3(0.0f, height * 0.5f, 0.0f)), color);
    append(to, diskMesh(radius, 12), placed(foot + glm::vec3(0.0f, height, 0.0f)), color);
}

constexpr float kBoatLength = 6.4f;
constexpr float kBoatBeam = 1.16f; // half the width

// Welded channel marker. The float, tower and lantern share one moving
// mesh. Its paint coordinates stay in the local frame as the marker rolls.
MeshData buoyMesh(glm::vec3 red = {0.39f, 0.038f, 0.019f}, glm::vec3 band = {0.67f, 0.59f, 0.44f}) {
    using glm::vec3;
    MeshData mesh;
    const vec3 white(0.67f, 0.59f, 0.44f), iron(0.073f, 0.059f, 0.047f);
    const vec3 rubber(0.023f, 0.025f, 0.024f);
    const auto ring = [&](float h, float r, float tube, vec3 color) {
        append(mesh, torusMesh(r, tube, 48, 8), placed({0, h, 0}), color);
    };
    const auto shell = [&](float y, float h, float r, float top, vec3 tint) {
        MeshData course = cylinderMesh(1, h * 0.5f, 48);
        for (auto& v : course.vertices) {
            const float scale = v.position.y > 0 ? top : r;
            v.position.x *= scale;
            v.position.z *= scale;
            v.normal = glm::normalize(v.normal + vec3(0, (r - top) / h, 0));
        }
        append(mesh, course, placed({0, y + h * 0.5f, 0}), tint);
    };
    appendPost(mesh, {0, -1.47f, 0}, 0.165f, 1.21f, iron);
    shell(-0.49f, 0.44f, 0.29f, 0.61f, iron);
    shell(-0.05f, 0.28f, 0.61f, 0.63f, red);
    ring(0.175f, 0.619f, 0.048f, rubber);
    ring(0.233f, 0.624f, 0.014f, red);
    shell(0.23f, 0.12f, 0.63f, 0.54f, red);
    shell(0.35f, 0.05f, 0.54f, 0.27f, red * 0.74f);
    ring(0.35f, 0.54f, 0.012f, red);
    appendPost(mesh, {0, 0.36f, 0}, 0.304f, 0.068f, iron);
    shell(0.426f, 0.47f, 0.235f, 0.183f, red);
    shell(0.896f, 0.245f, 0.183f, 0.156f, band);
    shell(1.141f, 0.277f, 0.156f, 0.126f, red);
    for (float h : {0.49f, 0.85f, 1.19f}) ring(h, 0.281f - h * 0.11f, 0.009f, red * 0.63f);
    for (int i = 0; i < 12; ++i) {
        const float a = 6.283185f * i / 12;
        const vec3 axis = island::radial(a);
        appendPost(mesh, axis * 0.27f + vec3(0, 0.425f, 0), 0.018f, 0.021f, white * 0.36f);
        if (i % 3 == 0) {
            append(mesh, boxMesh({0.152f, 0.032f, 0.021f}), placed(axis * 0.422f + vec3(0, 0.38f, 0), vec3(1), -a),
                   red * 0.69f);
            const auto eye =
                glm::rotate(placed(axis * 0.447f + vec3(0, 0.426f, 0), vec3(1), -a), 1.570796f, vec3(1, 0, 0));
            append(mesh, torusMesh(0.062f, 0.017f, 18, 6), eye, iron);
            appendPost(mesh, axis * 0.162f + vec3(0, 1.42f, 0), 0.009f, 0.334f, iron);
        }
    }
    appendPost(mesh, {0, 1.402f, 0}, 0.194f, 0.052f, iron);
    appendPost(mesh, {0, 1.455f, 0}, 0.112f, 0.092f, rubber);
    appendPost(mesh, {0, 1.544f, 0}, 0.088f, 0.118f, {0.63f, 0.225f, 0.047f});
    for (int j = 0; j < 5; ++j) ring(1.55f + 0.023f * j, 0.088f, 0.006f, {0.91f, 0.51f, 0.14f});
    appendPost(mesh, {0, 1.662f, 0}, 0.099f, 0.036f, iron);
    ring(1.754f, 0.162f, 0.012f, iron);
    for (auto& v : mesh.vertices) {
        const auto p = v.position;
        v.uv = {p.x + 0.76f * p.z, p.y};
        v.color.a = 0.5f + 0.61f * p.z;
    }
    return mesh;
}

// A row can run across several kilometres and the tide scatters grit in
// random order. Cluster adjacent opaque triangles before upload, leaving the
// source order (used for reef seating) and the authored vertex stream alone.
Result<MeshId> coastalSurface(Scene& scene, const MeshData& mesh, std::string_view label) {
    auto desc = mesh.desc();
    desc.name = label;
#if CRUISER_VISIBILITY
    if (desc.vertices.empty() || desc.indices.empty()) return scene.addMesh(desc);
    std::vector<std::uint32_t> sorted(desc.indices.size());
    island::sortCoastalTriangles(mesh, sorted.data());
    desc.indices = sorted;
    desc.clusterTriangles = 384;
#endif
    return scene.addMesh(desc);
}

// Retain the original ordering for ordinary scenery. Rocks and horizon islands opt into adaptive detail.
Result<MeshId> staticScenery(Scene& scene, const MeshData& mesh, [[maybe_unused]] bool adaptive = false) {
    auto desc = mesh.desc();
#if CRUISER_VISIBILITY
    desc.clusterTriangles = 384;
#endif
#if CRUISER_CLUSTER_LOD
    if (adaptive) {
        desc.clusterTriangles = 0;
        desc.clusterLod = true;
    }
#endif
    return scene.addMesh(desc);
}

// Upload each spatial cell independently so the camera and every shadow cascade can
// reject it. A triangle belongs to one cell. Its complete vertices define the bounds,
// even where a long roof, road or wire crosses the nominal cell boundary.
// Consume each source after street and occlusion extraction so successive block uploads
// can reuse its CPU storage during scene construction.
Result<void> addCells(Scene& scene, MeshData source, float extent, std::string_view name, InstanceDesc part,
                      std::vector<InstanceId>* instances = nullptr) {
    std::map<std::pair<int, int>, std::vector<std::uint32_t>> cells;
    for (std::size_t k = 0; k < source.indices.size(); k += 3) {
        const auto a = source.indices[k], b = source.indices[k + 1], c = source.indices[k + 2];
        const auto centre =
            (source.vertices[a].position + source.vertices[b].position + source.vertices[c].position) / (3.f * extent);
        auto& cell = cells[{int(std::floor(centre.x)), int(std::floor(centre.z))}];
        cell.insert(cell.end(), {a, b, c});
    }
    const auto unused = std::uint32_t(-1);
    std::vector<std::uint32_t> remap(source.vertices.size(), unused);
    MeshData block;
    for (const auto& [cell, indices] : cells) {
        block.vertices.clear();
        block.indices.clear();
        block.indices.reserve(indices.size());
        for (auto k : indices) {
            if (remap[k] == unused) {
                remap[k] = std::uint32_t(block.vertices.size());
                block.vertices.push_back(source.vertices[k]);
            }
            block.indices.push_back(remap[k]);
        }
        for (auto k : indices) remap[k] = unused;
        auto desc = block.desc(name);
#if CRUISER_VISIBILITY
        // Only rigid city blocks use Quench's per-cluster culling.
        if (instances) desc.clusterTriangles = 384;
#endif
        const auto mesh = scene.addMesh(desc);
        if (!mesh) return Error{mesh.error()};
        part.mesh = *mesh;
        const auto id = scene.addInstance(part);
        if (instances) instances->push_back(id);
    }
    return {};
}

Result<void> addBlocks(Scene& scene, MeshData source, MaterialDesc material, float extent,
                       std::vector<InstanceId>& instances) {
    return addCells(scene, std::move(source), extent, material.name, {.material = scene.addMaterial(material)}, &instances);
}

// Single-boat mode uses just the helm state. Strategy retains a separate
// body, response to waves, controls and wake history for each vessel.
struct VesselMotion {
    // Something that floats where it is moored: it takes its height and its tilt from the water under its ends.
    struct Floater {
        InstanceId instance{};
        std::array<InstanceId, 6> fittings{};
        glm::vec2 position{0.0f};
        float yaw = 0.0f;
        float halfLength = 1.0f;
        float halfWidth = 1.0f;
        float ride = 0.0f;   // its origin's height over the water under it (m)
        float height = 0.0f; // where it is now (m over the water's level), and its tilt (degrees)
        float tilt = 0.0f;
        glm::mat4 transform{1.0f};
#if CRUISER_SIM_LOD
        SimulationClock sample{};
#endif
    };
    struct Pose {
        JPH::RVec3 position = JPH::RVec3::sZero();
        JPH::Quat rotation = JPH::Quat::sIdentity();
    };
    Floater m_boat{};
    Vessel m_model = Vessel::Bowrider;
    bool m_cruiser = false;
    Buoyancy m_buoyancy;
    float m_flood = 0.f; // fraction flooded, latched per hull until relaunched
    bool capsized() const { return m_flood > 0.f; }
    JPH::BodyID m_hull;
    Pose m_from; // the body a tick ago
    bool m_sail = false;
    PlaningTrim m_trimLoads;
    bool m_keyOff = false; // ignition switch, independent of automatic cooling cut-outs
    float m_throttle = 0.0f; // -0.4 (astern) .. 1
    float m_rudder = 0.0f;   // -1 (to port) .. 1 (to starboard)
    float m_propPhase = 0;
    std::array<float, 2> m_otherPhases{}; // the other stern drive, or Angler's centre and starboard
    std::array<float, 3> m_gearDrag{};    // rad/s, how the oil of the gearcase turns each propeller out of the water
    HullSlam m_slam; // each vessel keeps its own port and starboard impacts
    StarterClock m_starters;
    EngineRevs m_revs; // crank speeds for the gauges and the sound
    float m_boatSpeed = 0.0f;  // m/s through the water, along its heading
    glm::vec2 m_wakeLoads{0.f}; // port and starboard inputs to the surface foam field
    yacht::Ride m_yachtRide;
    std::optional<glm::vec3> m_waterplane; // the sea under a planing hull a moment ago: height, pitch, roll
    double m_trailTime = -1.0; // the section's clock when the wake last moved, and where the boat was then
    glm::vec2 m_trailFrom{0.0f};
    // Sample each shaft once for the wake map, surface froth and submerged parcels.
    struct ScrewFlow {
        glm::mat4 pose{1.f};
        glm::vec3 outlet{0}, axis{0};
        float depth = 0.f, drive = 0.f;
    };
    std::array<ScrewFlow, 2> m_screws{};
    Buoyancy::Water m_support{};
    glm::vec3 m_waveRate{};
};

class WaterSection final : public Section, private VesselMotion, private helm::Keys {
#ifdef CRUISER_STUDIO
    friend class studio::Director;
    studio::Director m_director;
#endif
    std::array<VesselMotion, strategy::vessels.size()> m_berths;
    // Strategy simulates all three hulls concurrently, including unselected boats.
    std::array<BowFan, strategy::vessels.size()> m_bowSprays{};
    BowFan& bowSpray() { return m_bowSprays[m_strategy ? int(m_model) : 0]; }
    const BowFan& bowSpray() const { return m_bowSprays[m_strategy ? int(m_model) : 0]; }

    const VesselMotion& vessel(Vessel model) const {
        if (m_harbour && (m_craft || flying() || model != m_model)) return m_berths[int(model)];
        return !m_strategy || model == m_model ? static_cast<const VesselMotion&>(*this) : m_berths[int(model)];
    }

    void useVessel(Vessel model) {
        if (model == m_model) return;
        auto& current = static_cast<VesselMotion&>(*this);
        m_berths[int(m_model)] = std::move(current);
        current = std::move(m_berths[int(model)]);
    }

    template<class F>
    void eachVessel(F fn) {
        if (!m_strategy) {
            fn();
            return;
        }
        const auto selected = m_model;
        for (auto id : strategy::vessels) {
            useVessel(id);
            fn();
        }
        useVessel(selected);
    }


public:
    friend bool demo::clearDeparture(glm::vec2, int);
    friend void demo::sampleHarbour(MenuSurvey&, bool);
    enum class Level { Cruise, Strategy, Spit, Isles };
    explicit WaterSection(Level level = Level::Cruise) : m_spit(level == Level::Spit), m_isles(level == Level::Isles) {
        m_sportTrim.place(-TwinDrive::trimIn);
        m_moorings.assign(homes().begin(), homes().end());
        settings.water = Water::Medium;
        filterWaterImage(settings, true);
        mirrorBehindNear(settings, kNearReach);
        settings.clouds = Clouds::Volumetric;
        settings.cloudResolution = 0.5f;
        settings.cloudTemporal = true;
        settings.distanceDetail.blur = settings.distanceDetail.stopMotion = true;
#if CRUISER_VISIBILITY
        // Keep the entire first 32 metres in full detail, including any cascade overlapping them.
        settings.shadowLodMinDepth = 32.f;
        settings.shadowLod = settings.clusterCulling = settings.occlusionCulling = true;
        // At 1080p these are under ten pixels wide.
        settings.shadowCasterMinSize = .004f;
#endif
        if (m_spit) {
            settings.water = Water::High;
            settings.distanceDetail.blur = false;
            settings.shadowDistance = 460.f;
            spitView(0);
        } else {
            setView(View::Lagoon);
            if (level == Level::Strategy) m_strategy.emplace(camera, cameraCut, m_plane, m_cockpit);
        }
    }

    // The archipelago's sea floor, keys and planting serve the chart and the free cruise among the keys.
    bool openSea() const { return m_strategy || m_isles; }
    strategy::Archipelago& archipelago() { return m_strategy ? m_strategy->sea : m_islesSea; }
    const strategy::Archipelago& archipelago() const { return m_strategy ? m_strategy->sea : m_islesSea; }

    std::string_view id() const override { return m_spit ? "spit" : m_strategy ? "strategy" : m_isles ? "isles" : "water"; }
    std::string_view title() const override {
        if (m_isles) return m_menu && m_menu->archipelagoStart ? "Archipelago" : "Great Bay";
        return m_spit ? "Tern Spit" : m_strategy ? "Strategy" : "Water";
    }
    std::string_view about() const override {
        if (m_spit) return "Four exposed crests of one shallow bank. Drag to orbit, scroll to zoom, M for chart, C for next view, R for overview, F for weather, T for time.";
        if (m_strategy) return "Select a boat or plane, then right-click to sail or orbit. L lands the plane.";
        if (m_isles) return "B opens the fleet, V changes the view, C returns to chase.";
        return "A sea whose waves follow the wind: the colour of the water is its depth and what lies under it, the "
               "sky and the sun reflect in it, foam marks where crests break. The boat and the buoys ride the same "
               "waves, asked on the CPU; the waves fade over the shallows and wash up the beach. Under way the boat "
               "is a floating body with an engine and a rudder, and leaves a wake. At night the lamps under the water "
               "glow in it.";
    }

    static MaterialId lantern(Scene& s) {
        return s.addMaterial(
            {.baseColor = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f), .emissive = kWarmLight * 9.0f, .name = "lantern"});
    }

    auto makeLamp(Scene& s, MeshId bulb) {
        return [this, &s, bulb](LightDesc desc, MaterialId glow, float radius, bool onBoat, bool cruiserOnly = false,
                                boatlamps::Circuit circuit = boatlamps::White) {
            desc.castsShadows = false;
            LightDesc off = desc;
            off.intensity = 0.0f;
            InstanceId visibleBulb{};
            if (radius > 0.f)
                visibleBulb = s.addInstance({.mesh = bulb,
                                             .material = glow,
                                             .transform = placed(desc.position, glm::vec3(radius)),
                                             .visible = false,
                                             .castsShadows = false});
            m_lamps.push_back({.light = s.addLight(off),
                               .bulb = visibleBulb,
                               .desc = desc,
                               .radius = radius,
                               .onBoat = onBoat,
                               .cruiserOnly = cruiserOnly,
                               .circuit = circuit});
        };
    }

    void applyLivery(MaterialDesc& finish, ShowModel model) const {
        if (model == ShowModel::Count || !m_liveries[int(model)]) return;
        const auto texture = m_liveries[int(model)]->texture();
        if (model == ShowModel::Sport || model == ShowModel::Cay) {
            finish.textures[0] = texture;
            return;
        }
        // Above the cabin, keep slots 1 and 2 for the physical finish.
        // The hull itself has registration art in 1 and caustics in 3.
        const bool upper = model == ShowModel::Pilot && livery::pilotUpper(finish.name);
        finish.textures[upper ? 3 : model == ShowModel::Pilot ? 2 : 1] = texture;
        finish.params[0].x = livery::code(model);
        if (model == ShowModel::Pilot || model == ShowModel::Squall) {
            finish.params[0].y = float(m_menu->paint[model]);
            finish.params[0].z = finish.name == livery::squallPrint || upper ? 1.f : 0.f;
        }
    }

    auto marineFinish(SurfaceId surface, SurfaceId wet, SurfaceId yard = {}, SurfaceId yardRig = {}, SurfaceId port = {},
                      TextureId aggregate = {}, SurfaceId plumage = {}) const {
        return [this, surface, wet, yard, yardRig, port, aggregate, plumage](std::string_view path, MaterialDesc& material) {
            if (material.name == "Gull / Plumage" && path.starts_with("wildlife/lesser-black-backed-gull-")) {
                material.surface = plumage;
                return;
            }
            if (yard && material.name.starts_with("Summit / ")) return bay::Summits::finish(material, yard);
            if (path.starts_with("yard/")) {
                const bool moving = path.starts_with("yard/yard-flag-lod") || path.starts_with("yard/yard-line-lod");
                return m_yard.finish(material, moving ? yardRig : yard, aggregate);
            }
            if (m_docks.finish(path, material, port, yardRig)) return;
            if (m_ships.finish(path, material, yardRig)) return;
            if (surface && path.starts_with("vessels/jet-190-hull-") &&
                (material.name == "Cruiser / Bluefin" || material.name == "Cruiser / Gelcoat")) {
                material.surface = surface;
                material.params[1].x = -11.f;
                boatwater::reach(material, boatwater::hull(path));
            }
            const std::string_view name = material.name;
            if (surface && (name == "Cruiser / Lens" || name == "Tiki / Lenses") && path.starts_with("vessels/")) {
                // How far her side lamps stand from the keel.
                const float inset = path.find("tiki") != path.npos      ? 2.04f
                                    : path.find("thunder") != path.npos ? 1.22f
                                    : path.find("squall") != path.npos  ? .91f
                                                                        : .065f;
                // The lamps of neutral on her throttle are no navigation lights.
                if (path.find("squall-33-lever") != path.npos) return gloss::finish(material);
                material.surface = surface;
                material.params[1] = {boatlamps::lensCode, boatlamps::lensGlow, inset, 0};
                return;
            }
            const bool squall = path.starts_with("vessels/squall-33-");
            if (m_panelSurface && path.starts_with("vessels/squall-33-hull-") &&
                (name == "Cruiser / Squall display" || name == "Cruiser / Squall dials")) {
                // The live instruments and the fixed readouts use the same sheet and battery switch.
                material.surface = m_panelSurface;
                material.params[1].w = name == "Cruiser / Squall display" ? BridgeDisplay::squallPage
                                                                       : BridgeDisplay::squallDials;
                material.wetness = material.snow = 0.f;
                return;
            }
            if ((name == "29 | Instrument print" || name == "31 | Switch panel") && path.starts_with("aircraft/") &&
                m_panelSurface) {
                // Dials, radios and the engraved switch board. The readings come with the instance (updateFlight).
                material.surface = m_panelSurface;
                material.params[1].w = BridgeDisplay::cayPage;
                material.wetness = material.snow = 0.f;
                return;
            }
            const bool screen = squall && name == "Cruiser / Screen";
            if (!path.starts_with("saltmarsh/"))
                gloss::finish(material);
            else if (name.ends_with("float glass") || name.ends_with("shadowed window"))
                material = gloss::glass(std::move(material));
            // Acrylic mirrors 4 % seen straight on. More than that laid the white cowling over the corners of her windscreen.
            if (path.starts_with("aircraft/") && name == "07 | Sea glass") {
                material.clearCoatReflectance = .04f;
                material.clearCoatRoughness = .06f;
            }
            // What stands in the wheelhouse and the cabin of Squall 33 does without the net of light from the waves: the probes
            // of the screen are too coarse for her thin walls and left it on the ceiling.
            if ((squall || path.starts_with("vessels/pilot-boat-")) && gloss::indoors(name)) material.waterLight = false;
            if (screen) {
                // The lid of the hatch is smoked, the door less so. The windscreen has a dotted print (hull.hlsl).
                if (path.find("-hatch") != path.npos) material.baseColor.a = .90f;
                if (path.find("-door") != path.npos) material.baseColor.a = .60f;
                if (path.find("-screen-") != path.npos) material.params[1].y = 1.f;
            }
            if (path.starts_with("aircraft/")) boatwater::airframe(material, m_airframeSurface);
            if (path.starts_with("vessels/"))
                boatwater::finish(material, wet, boatwater::hull(path), name, boatwater::cabin(path));
            if (solo()) applyLivery(material, livery::finish(path, name));
        };
    }

    struct StartIntervals {
        EngineStartDelay pilot, squall, angler, cruiser, yacht;
    } m_intervals;
    std::minstd_rand m_starterRandom{38220};

    Result<void> init(Context& c) override {
        auto boats = fs::readAssetText("boats.json");
        if (!boats) return Error{boats.error()};
        auto config = json::parse(*boats);
        if (!config) return Error{config.error()};
        for (auto [boat, interval] : {std::pair{"pilot", &m_intervals.pilot}, {"squall", &m_intervals.squall},
                                      {"angler", &m_intervals.angler}, {"cruiser", &m_intervals.cruiser},
                                      {"yacht", &m_intervals.yacht}}) {
            auto parsed = EngineStartDelay::parse((*config)[boat]["engineStartIntervalMs"]);
            if (!parsed) return Error{std::format("boats.json {}: {}", boat, parsed.error())};
            *interval = *parsed;
        }
        if (!c.app.deterministic() && !c.app.scripted()) m_starterRandom.seed(std::random_device{}());
        if (c.app.mobile()) {
            settings.water = Water::Low;
            m_clouds = false;
        }
        // More than the engine's 64: the town of the port wants 125 colours and 85 maps of relief and gloss, the home lagoon 76
        // maps. Memory goes only to what a scene uses.
        rayTextures(settings, (m_isles ? 256 : 128) / (c.app.mobile() ? 2 : 1));
        if (!c.cruiserMenu) {
            c.cruiserMenu = std::make_shared<CruiserMenu>();
            c.cruiserMenu->isles = m_isles;
            c.cruiserMenu->init(c.app);
        }
        m_menu = c.cruiserMenu;
        if (m_menu->menuFleet) m_harbourMenu.showMenuFleet();
        m_jobs = &c.app.jobs();
        m_displaySurface = c.sand;
        m_airframeSurface = c.airframe;
        m_sailSurface = c.sailcloth;
        m_bulkheadSurface = c.bulkhead;
        m_panelSurface = c.bridge;
#if CRUISER_COMPACT_VERTICES
        m_scene.emplace(c.app.device(), true);
#else
        m_scene.emplace(c.app.device());
#endif
        Scene& s = *m_scene;
        auto& input = c.app.input();
        using app::Binding;
        m_ahead = action(input, "boat_ahead", {*Binding::key("W")});
        m_astern = action(input, "boat_astern", {*Binding::key("S")});
        m_port = action(input, "boat_port", {*Binding::key("A")});
        m_starboard = action(input, "boat_starboard", {*Binding::key("D")});
        m_relaunch = action(input, "boat_reset", {*Binding::key("R")});
        m_chase = action(input, "boat_chase", {*Binding::key("C")});
        m_nextCruise = action(input, "boat_cruise", {*Binding::key("F")});
        if (m_spit) return initSpit(c, s);
        if (auto result = initPropeller(c, s); !result) return result;
        if (openSea()) return initOpenSea(c, s);

        auto loading = c.app.assets().settings();
        const auto frameBudget = loading.uploadBytesPerFrame;
        // Start decoding while the CPU builds the town. The house references 70 maps.
        loading.maxLoadsInFlight = std::max(loading.maxLoadsInFlight, 24);
        loading.uploadBytesPerFrame = 64ull << 20;
        m_manager = std::make_unique<assets::AssetManager>(c.app.jobs(), loading);
        SceneAssetsSettings scanSettings;
        // Keep Saltwind's resolved textures and PBR values, including on a
        // hot reload. The local environment supplies the missing sea below
        // the horizon before the water pass has run.
        scanSettings.configureMaterial = marineFinish(c.sand, c.hull);
        textures::configure(scanSettings, m_menu->textures(), c.app.mobile());
#if CRUISER_CLUSTER_LOD
        useClusterLod(c, scanSettings);
        if (m_clusterPilot) {
            if (c.clusterStream)
                m_rockStream.emplace(s, *m_jobs, [](auto cfg) {
                    if constexpr (requires { cfg.residentBytes; }) cfg.residentBytes = 32u << 20;
                    return cfg;
                }(MeshStream::Settings{.preload = 30, .keep = 55, .maxPending = 3, .uploadBytes = 1u << 20}));
            else
                m_houseLod = 0; // Hold the source mesh constant in the resident comparison.
        }
#endif
        m_scans.emplace(s, *m_manager, scanSettings);
        loadMarineFinishes();
#if CRUISER_PAGES
        if (c.clusterPages) {
            m_pages.emplace(s, *m_jobs);
            if (auto r = m_pages->load(CoastPages::House, "house", *m_scans); !r) return r;
            if (auto r = m_pages->load(CoastPages::Shore, "shore", *m_scans); !r) return r;
        }
        auto houseModel = m_pages ? m_pages->house() : m_scans->loadModel(housePath, 1.f);
#else
        auto houseModel = m_scans->loadModel(housePath, 1.f);
#endif
        m_manager->update();
        // Independent, deterministic inputs for the bay. Each job owns its
        // output even if an earlier upload fails. No job refers to the scene.
        auto pixels = std::make_shared<std::vector<std::byte>>(kTextureSize * kTextureSize * 4);
        auto district = std::make_shared<island::Waterfront>();
        auto road = std::make_shared<std::vector<std::byte>>();
        const auto townJob = m_jobs->run("waterfront", [district] { district->district(); });
        const auto sandJob = m_jobs->parallelFor(
            "lagoon colour", kTextureSize, 64,
            [pixels, baked = !c.sand](unsigned first, unsigned end) { groundTexture(*pixels, baked, first, end); });
        const auto roadJob = m_jobs->run("road aggregate", [road] { *road = roadAggregate(); });
        std::array<island::Bluff, 2> bluffs{island::Bluff(-187), island::Bluff(86)};
        for (unsigned i = 0; i < bluffs.size(); ++i) {
#if CRUISER_PAGES
            if (m_pages) {
                if (auto r = m_pages->roof(i, bluffs[i].roof); !r) return r;
                continue;
            }
#endif
            bluffs[i].build(i == 0, strandHeight);
        }
        auto bed = groundMesh(bluffs);
        const auto ground = coastalSurface(s, bed, "lagoon floor");
        if (!ground) return Error{ground.error()};
        if (auto result = plantReef(s, c.sand, c.plants, bed); !result) return result;
        bed = {};
        Pier wharfModel;
        wharfModel.mainPier();
        m_quaySamples.clear();
        samplePier(wharfModel, placed(kPierFoot));
        const Result<MeshId> pier = addMesh(s, wharfModel.mesh);
        wharfModel.mesh = {};
        const Result<MeshId> buoy = addMesh(s, buoyMesh());
        const Result<MeshId> bulb = addMesh(s, sphereMesh(1.0f, 10, 16));
        for (const Result<MeshId>* m : {&pier, &buoy, &bulb})
            if (!*m) return Error{m->error()};
        std::array<MeshId, 6> rocks, rubble;
#if CRUISER_CLUSTER_LOD
        std::array<MeshStream::Id, 6> recipes{};
#endif
        for (std::size_t i = 0; i < rocks.size(); ++i) {
            const float seed = rockSeed(i);
            const auto small = addMesh(s, rockMesh(seed, 9));
            if (!small) return Error{small.error()};
            rubble[i] = *small;
#if CRUISER_PAGES
            if (m_pages) continue;
#endif
#if CRUISER_CLUSTER_LOD
            if (m_rockStream) {
                recipes[i] = m_rockStream->add([seed] {
                    std::vector<MeshStream::Part> parts(1);
                    parts.front().data = rockMesh(seed, 44);
                    parts.front().clusterLod = true;
                    return parts;
                });
                rocks[i] = *small;
                continue;
            }
#endif
            const auto rock = rockMesh(seed, 44);
            const auto big = m_clusterPilot ? staticScenery(s, rock, true) : addMesh(s, rock);
            if (!big) return Error{big.error()};
            rocks[i] = *big;
        }

        m_jobs->wait(sandJob);
        const Result<TextureId> colors = s.addTexture({.width = std::uint32_t(kTextureSize),
                                                       .height = std::uint32_t(kTextureSize),
                                                       .pixels = *pixels,
                                                       .name = "island"});
        pixels.reset();
        if (!colors) return Error{colors.error()};
        // The island's sand surface (shaders/sand.hlsl): grain, ripple marks, the damp band and the grass's edge.
        MaterialDesc groundMaterial{.surface = c.shore, .roughness = 0.92f, .name = "island"};
        m_manager->update(); // finishing the model starts its texture requests
        m_jobs->wait(townJob);
        auto& town = *district;
        m_quayBuildings = town.obstacles;
        m_manager->update();
        m_saltbayBase = town.saltbayBase;
        m_saltbay = m_scans->addModel(std::move(houseModel), glm::translate(glm::mat4(1), town.saltbayBase), false);
#if CRUISER_PAGES
        if (m_pages) {
            m_pageHouse = m_pages->place(CoastPages::House, 0, placed(town.saltbayBase));
            m_pages->show(m_pageHouse, false);
        }
#endif
        m_houseReady = false;
        m_housePass = HousePass::Full;
        for (auto site : town.shops) island::QuayCafe{town}.build(site);
        const MaterialId pierFinish = s.addMaterial({.surface = c.sand,
                                                     .roughness = 0.85f,
                                                     .params = {glm::vec4(0), glm::vec4(0, 0, 0, 1)},
                                                     .name = "weathered pier"});
        // A separate bound for each landing allows culling along the sound.
        const auto installPier = [&](const Pier& model, glm::mat4 transform) -> Result<void> {
            samplePier(model, transform);
            const auto id = addMesh(s, model.mesh);
            if (!id) return Error{id.error()};
            s.addInstance({.mesh = *id, .material = pierFinish, .transform = transform});
            return {};
        };
        std::vector<glm::vec3> jettyLamps;
        for (const auto& site : town.jetties) {
            Pier jetty;
            jetty.landing(site.reach, site.offset, site.span, 0.8f, true, std::uint32_t(1000.f + site.origin.x * 9.f));
            for (auto socket : jetty.lanterns) jettyLamps.push_back(site.origin + socket);
            if (auto r = installPier(jetty, placed(site.origin)); !r) return r;
        }
        m_jettyLights = jettyLamps.size();
        {
            Pier deck;
            deck.terrace();
            if (auto r = installPier(deck, placed(town.sundeck)); !r) return r;
        }
        // Find the foot of each boardwalk along the actual contour.
        Random wharf{9814u};
        for (float side : {-1.f, 1.f})
            for (float z = 142; z < 1020; z += wharf.uniform(41.f, 136.f)) {
                const float x = island::axisAt(z);
                float offset = 106;
                while (offset < 179 && groundAt({x + side * offset, z}).height > 0.71f) offset += 0.5f;
                const glm::vec3 landing(x + side * (offset - 2), 0.83f, z);
                const float length = wharf.uniform(11, 31);
                const glm::vec2 start(landing.x, z);
                const auto closer = [start](glm::vec2 a, glm::vec2 b) {
                    return glm::distance(start, a) < glm::distance(start, b);
                };
                const auto gate = *std::min_element(town.beachGates.begin(), town.beachGates.end(), closer);
                // Approach the gate square on, even where the lane behind the dunes bends.
                const float reach = glm::distance(start, gate);
                for (float r = 0; r < reach; r += 0.7f) {
                    const float t = r / reach;
                    auto point = glm::mix(start, gate, t);
                    point.y =
                        glm::mix(z, gate.y, glm::smoothstep(0.f, 1.f, t)) + 2.21f * std::sin(6.283f * t) * std::sin(z);
                    town.beachPaths.push_back(point);
                }
                if (length > 19.f && z < 720.f) {
                    const float bank = std::sin(z) > 0 ? 1.f : -1.f;
                    const float reach = length - 6.9f;
                    if (groundAt({landing.x + side * reach, z + bank * 2.83f}).height < -0.48f)
                        town.berths.emplace_back(landing.x + side * reach, z + bank * 2.83f);
                }
                const float end = wharf.uniform(3.2f, 6.6f);
                const float bend = std::clamp(end * (3.f * valueNoise({z, 3.f}) - 1.5f), 1.14f - end, end - 1.14f);
                Pier walk;
                walk.landing(length, bend * side, end, 1.27f, false, std::uint32_t(z * 113.f + side * 7.f));
                if (auto r = installPier(walk, glm::rotate(placed(landing + glm::vec3(0, 0.17f, 0)),
                                                           -side * 1.57079633f, glm::vec3(0, 1, 0)));
                    !r)
                    return r;
                if (end > 4.91f && length > 15.f) {
                    for (float u : {-1.f, 1.f})
                        for (float v : {-1.92f, 1.92f})
                            town.box(landing + glm::vec3(side * (length + u), 1.46f, bend + v), {0.073f, 1.3f, 0.081f},
                                     town.wood, island::Waterfront::Finish::Timber);
                    const auto peak = landing + glm::vec3(length * side, 3.54f, bend);
                    const auto roof = glm::vec3(0.136f, 0.184f, 0.185f);
                    for (float v : {-1.f, 1.f}) {
                        const glm::vec3 a(1.71f * v, -0.83f, 2.54f * v), b(-a.x, a.y, a.z);
                        town.face(peak, peak + a, peak + b, roof);
                        town.face(peak, peak + b, peak + glm::vec3(b.x, b.y, -b.z), roof);
                    }
                }
            }
        // The trees come before the ground, whose shade they cast.
        TreeBounds shapes;
        if (auto r = loadGroves(s, c.canopy, c.garden, &shapes); !r) return r;
        if (auto r = loadUndergrowth(c, s); !r) return r;
        const auto boulders = shoreBoulders();
        const auto woods = homeWoods(town, bluffs, boulders);
        m_manager->update();
        const auto shelter = town.shelter(s, woods);
        if (!shelter) return Error{shelter.error()};
        groundMaterial.textures[3] = *shelter;
        groundMaterial.textures[0] = *colors;
        const auto sod = island::sward(s);
        if (!sod) return Error{sod.error()};
        groundMaterial.textures[1] = *sod;
        m_jobs->wait(roadJob);
        const auto aggregate = roadMix(s, std::move(*road));
        if (!aggregate) return Error{aggregate.error()};
        groundMaterial.textures[2] = *aggregate;
        groundMaterial.params[2] = glm::vec4(kHouse + KeeperHouse::foot, 0, 0);
        groundMaterial.params[0] = glm::vec4(0.0f, 0.0f, kIslandStretch, 0.0f);
        // The island and its rocks are the water's bed: the waves fade over their shallows, foam washes up them.
        m_island = s.addInstance({.mesh = *ground, .material = s.addMaterial(groundMaterial), .waterBed = true});
        m_bed.push_back(m_island);

        const MaterialId stone =
            s.addMaterial({.surface = c.sand,
                           .roughness = 0.9f,
                           .textures = {m_rockMaps[0]->texture(), m_rockMaps[1]->texture(), m_rockMaps[2]->texture()},
                           .params = {glm::vec4(0), glm::vec4(1, 0, 0, 0)},
                           .name = "rock"});
#if CRUISER_CLUSTER_LOD
        m_stressStone = stone;
#if CRUISER_PAGES
        if (m_pages) {
            m_pages->place(CoastPages::Shore, 6, glm::mat4(1), stone, true);
            m_pages->place(CoastPages::Shore, 7, glm::mat4(1), stone);
        }
#endif
#endif
        if (auto r = buildBowrider(c, s); !r) return r;

        // The pier from the beach out into the lagoon, its deck 0.9 m over the water.
        s.addInstance({.mesh = *pier, .material = pierFinish, .transform = placed(kPierFoot)});
        const auto hill = kHill;
        m_manager->update();
        if (auto added = plantIsland(s, c, rubble, stone, town, *shelter, *sod, *aggregate, bluffs, shapes, boulders);
            !added)
            return added;
        if (auto r = loadStrandPlants(c, s, nullptr); !r) return r;
        for (const auto& wood : woods) addPlants(wood.plants);
        plantDunes(town, bluffs[1], woods[1]);
        gatherStands();
        m_lightBase = {hill.x, groundAt(hill).height, hill.y};
        if (auto r = raiseLight(c, s); !r) return r;
        m_houseBase = {kHouse.x, groundAt(kHouse).height, kHouse.y};
        const KeeperHouse house;
        if (auto r = raisePart(c, s, house.timber, 8, "weatherboard", m_houseBase, &m_house); !r) return r;
        if (auto r = raisePart(c, s, house.hardware, 9, "house fittings", m_houseBase); !r) return r;
        // Rocks: a group that stands out of the lagoon, a few on the beach.
        struct Rock {
            glm::vec2 at;
            glm::vec3 size;
            float sink; // how far its middle lies under the ground there (in its height)
        };
        const std::array<Rock, 12> placedRocks{{{{-52.0f, -196.0f}, {6.1f, 5.2f, 4.3f}, 0.2f},
                                                {{-60.5f, -191.0f}, {3.6f, 3.4f, 3.9f}, 0.25f},
                                                {{-46.0f, -203.0f}, {2.9f, 2.4f, 2.6f}, 0.2f},
                                                {{-57.0f, -204.5f}, {2.2f, 3.6f, 2.1f}, 0.15f},
                                                {{-68.0f, -199.0f}, {1.9f, 1.5f, 2.3f}, 0.1f},
                                                {{86.0f, -168.0f}, {4.2f, 3.6f, 3.4f}, 0.2f},
                                                {{92.5f, -173.0f}, {2.4f, 2.9f, 2.6f}, 0.2f},
                                                {{-109.0f, -98.0f}, {1.5f, 1.1f, 1.8f}, 0.3f},
                                                {{-111.5f, -96.5f}, {0.9f, 0.7f, 1.0f}, 0.3f},
                                                {{94.0f, -103.0f}, {1.9f, 1.3f, 1.6f}, 0.35f},
                                                {{97.0f, -100.5f}, {1.0f, 0.8f, 1.1f}, 0.3f},
                                                {{-113.0f, -93.0f}, {2.3f, 1.6f, 2.0f}, 0.35f}}};
        for (std::size_t i = 0; i < placedRocks.size(); ++i) {
            const Rock& rock = placedRocks[i];
            const auto k = i % rocks.size();
            const auto transform =
                placed({rock.at.x, groundAt(rock.at).height + rock.size.y * (.5f - rock.sink), rock.at.y}, rock.size,
                       float(i) * 1.3f);
#if CRUISER_CLUSTER_LOD
#if CRUISER_PAGES
            if (m_pages) {
                m_pages->place(CoastPages::Shore, k, transform, stone, true);
                continue;
            }
#endif
            if (m_rockStream)
                m_rockSites.push_back(
                    {recipes[k], m_bed.size(), rocks[k], stone, transform, glm::length(rock.size) * 18.f});
#endif
            m_bed.push_back(
                s.addInstance({.mesh = rocks[k], .material = stone, .transform = transform, .waterBed = true}));
        }

        TextureId skyline{};
        if (c.sand) {
            auto map = coastReflection(s, town, woods);
            if (!map) return Error{map.error()};
            skyline = *map;
        }
        if (auto r = buildCruiser(c, s, *bulb, skyline); !r) return r;
        const auto marker = s.addMaterial({.surface = c.sand,
                                           .roughness = 0.52f,
                                           .params = {glm::vec4(0), glm::vec4(2, 0, 0, 0)},
                                           .name = "weathered buoy"});
        for (const glm::vec2 p : {glm::vec2(-34.0f, -205.0f), glm::vec2(58.0f, -262.0f), glm::vec2(-95.0f, -318.0f)})
            m_buoys.push_back(
                {.instance = s.addInstance({.mesh = *buoy, .material = marker, .custom = glm::vec4(p.x, 0, 0, 0)}),
                 .position = p,
                 .yaw = p.x * 0.1f,
                 .halfLength = 0.5f,
                 .halfWidth = 0.5f,
                 .ride = 0.0f});

        if (auto r = buildFleet(s, c.sand, c.bridge, c.inlay, c.hull, skyline); !r) return r;
        // Shore fixtures. The boats bring lamps of their own.
        const auto warmGlow = lantern(s);
        const auto lamp = makeLamp(s, *bulb);
        // Lead into the three navigable spans from either direction. Reuse
        // the pier bulbs and mount them clear of the fender and fascia.
        const island::Crossing crossing;
        const glm::vec3 pierRed(1, .031f, .014f), channelGreen(.014f, 1, .34f);
        const auto glass = [&](glm::vec3 color) {
            return s.addMaterial({.baseColor = glm::vec4(0, 0, 0, 1),
                                  .emissive = color * 18.f,
                                  .name = "channel marker"});
        };
        const auto danger = glass(pierRed), fairway = glass(channelGreen);
        for (const float side : {-1.f, 1.f}) {
            const auto across = crossing.across * side;
            for (int i = 6; i <= 9; ++i) {
                auto p = crossing.support(i, side) + across * 1.07f;
                p.y = 2.45f;
                lamp({.color = pierRed, .intensity = 4.5f, .position = p, .range = 4.6f},
                     danger, .19f, false);
                if (i == 9) break;
                const auto centre = .5f * (crossing.at(i) + crossing.at(i + 1));
                lamp({.color = channelGreen, .intensity = 3.2f,
                      .position = centre + across * 6.66f, .range = 3.2f},
                     fairway, .21f, false);
            }
        }
        for (const auto& site : town.shops) {
            const glm::mat3 rot(glm::rotate(glm::mat4(1), site.yaw, island::up));
            for (float side : {-1.f, 1.f})
                lamp({.type = LightType::Spot,
                      .color = kWarmLight,
                      .intensity = 1.28f,
                      .position = site.front + rot * island::QuayCafe::socket(side),
                      .direction = rot * glm::normalize(glm::vec3(0, -1, -0.23f)),
                      .range = 3.36f,
                      .innerAngle = 0.45f,
                      .outerAngle = 1.11f},
                     warmGlow, 0.046f, false);
        }
        for (const auto& [pos, emissiveGlass] : town.sconces) {
            const bool pier = pos.y < 1.7f;
            const float bulbRadius = pier ? 0.072f : 0.084f;
            lamp({.type = LightType::Point,
                  .color = {1.f, 0.55f, 0.245f},
                  .intensity = pier ? 1.38f : 4.7f,
                  .position = pos,
                  .range = pier ? 5.3f : 7.3f},
                 warmGlow, emissiveGlass ? 0.f : bulbRadius, false);
        }
        lamp({.type = LightType::Point,
              .color = kWarmLight,
              .intensity = 5.1f,
              .position = m_houseBase + KeeperHouse::lamp,
              .range = 7.1f},
             warmGlow, 0.084f, false);
        m_beacon = s.addLight({.type = LightType::Spot, .intensity = 0.f});
        lamp({.type = LightType::Point,
              .color = kWarmLight,
              .intensity = 4.8f,
              .position = m_lightBase + LightStation::up * LightStation::focus,
              .range = 6.f},
             warmGlow, 0.12f, false);
        lamp({.type = LightType::Point,
              .color = kWarmLight,
              .intensity = 6.f,
              .position = m_lightBase + glm::vec3(-0.76f, 3.55f, -3.6f),
              .range = 7.f},
             warmGlow, 0.093f, false);
        for (const glm::vec3& pos : jettyLamps)
            lamp({.type = LightType::Spot,
                  .color = kWarmLight,
                  .intensity = 2.4f,
                  .position = pos,
                  .direction = glm::normalize(glm::vec3(0, -0.85f, 1)),
                  .range = 4.1f,
                  .innerAngle = 0.47f,
                  .outerAngle = 0.98f},
                 warmGlow, 0.086f, false);
        for (const glm::vec3& socket : wharfModel.lanterns) {
            // Aim across the boards. Keep the pile directly below outside the cone.
            lamp({.type = LightType::Spot,
                  .color = kWarmLight,
                  .intensity = 2.8f,
                  .position = kPierFoot + socket,
                  .direction = glm::normalize(glm::vec3(-socket.x, -0.75f, 0.f)),
                  .range = 5.2f,
                  .innerAngle = 0.48f,
                  .outerAngle = 0.99f},
                 warmGlow, 0.086f, false);
        }
        m_manager->update();
        groupPalms();
        m_sun = s.addLight({.type = LightType::Directional});
        applySea();
        applySun();
        m_weather.setTime(kWeatherStart);
        s.setWeather(m_weather);
        floatThings();
        updateBeacon();
        updateAssets();
        m_manager->setUploadBudget(frameBudget);
        return {};
    }

    // The light that the Bowrider's lamps throw. The lenses of the model glow themselves. The lamps come with the boat,
    // so that she has them in every level.
    void lightBowrider(Scene& s) {
        const auto lamp = [throwLight = makeLamp(s, {})](boatlamps::Circuit circuit, const LightDesc& light) {
            throwLight(light, {}, 0.f, true, false, circuit);
        };
        // The all-round lamp on its staff.
        lamp(boatlamps::White, berth::bowStaff());
        for (const float side : {-1.f, 1.f}) {
            const auto at = [&](glm::vec3 p) { return Bowrider::mirror(p, side); };
            // The docking lights look ahead along the bow, each a little to its own side.
            lamp(boatlamps::Docking,
                 {.type = LightType::Spot,
                  .color = {.95f, .97f, 1.f},
                  .intensity = 42.f,
                  .position = at(Bowrider::docking + glm::vec3(.009f, .002f, -.008f)),
                  .direction = glm::normalize(at({.13f, -.10f, -1.f})),
                  .range = 45.f,
                  .innerAngle = .05f,
                  .outerAngle = .50f,
                  .sourceRadius = .30f});
            lamp(boatlamps::Side,
                 {.type = LightType::Spot,
                  .color = Bowrider::lensColor(side),
                  .intensity = .04f,
                  .position = at(Bowrider::sideLamp + glm::vec3(.026f, .001f, -.024f)),
                  .direction = glm::normalize(at({.8315f, -.06f, -.5556f})),
                  .range = .50f,
                  .innerAngle = .5f,
                  .outerAngle = 1.04f});
            // A pair in the transom at the waterline, on either side of the engine.
            lamp(boatlamps::Underwater, berth::bowWash(side));
        }
    }

    static glm::vec3 navigationColour(std::size_t index) {
        return index == 0 ? glm::vec3(1, 0.015f, 0.01f) : glm::vec3(0.01f, 1, 0.44f);
    }

    static MaterialDesc navigationLens(std::size_t index, bool on) {
        // A narrow window: bright enough to carry a halo across the anchorage.
        return {.emissive = on ? navigationColour(index) * 40.f : glm::vec3(0),
                .roughness = 0.18f,
                .metallic = 0.18f,
                .name = "sidelight"};
    }

    static MaterialDesc washLens(bool on) {
        return {.emissive = on ? glm::vec3(1.8f, 9.4f, 11.f) : glm::vec3(0),
                .roughness = 0.18f,
                .metallic = 0.18f,
                .name = "lamps under water"};
    }

    // Named maps reference the same KTX2 paths used by the Saltwind
    // profile on the independently animated boats, including parked copies.
    void loadMarineFinishes() {
        if (solo()) {
            for (std::size_t i = 0; i < m_liveries.size(); ++i) {
                const auto sheet = livery::finishes[i][m_menu->paint.index[i]].sheet;
                if (!sheet.empty()) m_liveries[i] = m_scans->loadTexture(sheet);
            }
        }
        m_registrations = m_scans->loadTexture("materials/registrations.ktx2");
        if (!m_strategy) m_anglerWrap = m_scans->loadTexture("materials/marine/marine_angler.ktx2");
        m_swimSheet = m_scans->loadTexture("materials/marine/marine_step_a.ktx2");
        m_teakRelief = {m_scans->loadTexture("materials/marine/marine_timber_n.ktx2"),
                        m_scans->loadTexture("materials/marine/marine_step_n.ktx2")};
        m_cruiserMaps = {m_scans->loadTexture("materials/marine/marine_timber_a.ktx2"),
                         m_scans->loadTexture("materials/marine/marine_vinyl_a.ktx2"),
                         m_scans->loadTexture("materials/cruiser_vinyl_mr.ktx2"),
                         m_scans->loadTexture("materials/cruiser_stainless_mr.ktx2"),
                         m_scans->loadTexture("materials/cruiser_enamel_a.ktx2")};
        if (!m_strategy) m_console = m_scans->loadTexture("materials/marine/marine_console.ktx2");
        if (!m_strategy) m_pilotChart = m_scans->loadTexture("materials/marine/marine_pilot_chart.ktx2");
        m_squallFaces = m_scans->loadTexture("materials/marine/marine_squall_faces_a.ktx2");
#if !CRUISER_ISLES_ONLY
        if (!m_strategy) m_pilotTach = m_scans->loadTexture("materials/marine/marine_pilot_tach.ktx2");
        if (!m_strategy) {
            for (std::size_t i = 0; i < pilotfinish::charts.size(); ++i)
                for (std::size_t j = 0; j < pilotfinish::charts[i].size(); ++j)
                    if (const auto path = pilotfinish::charts[i][j]; !path.empty())
                        m_pilotMaps[i][j] = m_scans->loadTexture(path);
            m_pilotSole = {m_scans->loadTexture("materials/marine/marine_pilot_sole_a.ktx2"),
                           m_scans->loadTexture("materials/marine/marine_pilot_sole_n.ktx2")};
            m_pilotBelting = {m_scans->loadTexture("materials/marine/marine_pilot_belting_a.ktx2"),
                              m_scans->loadTexture("materials/marine/marine_pilot_belting_n.ktx2")};
            m_pilotUpholstery = {m_scans->loadTexture("materials/marine/marine_squall_trim_a.ktx2"),
                                 m_scans->loadTexture("materials/marine/marine_squall_trim_n.ktx2")};
            m_pilotBoarding = {m_scans->loadTexture("materials/marine/marine_pilot_boarding_a.ktx2"),
                               m_scans->loadTexture("materials/marine/marine_pilot_boarding_n.ktx2")};
            m_pilotDash = m_scans->loadTexture("materials/marine/marine_grip_n.ktx2");
        }
#endif
        m_gelcoat = m_scans->loadTexture("materials/marine/marine_coat_a.ktx2");
        m_outboardArt = m_scans->loadTexture("materials/marine/marine_outboard.ktx2");
        m_rivaroArt = m_scans->loadTexture("materials/marine/marine_rivaro.ktx2");
        m_embossing = m_scans->loadTexture("materials/marine/marine_vinyl_n.ktx2");
        m_loungeMaps = {m_scans->loadTexture("materials/marine/marine_lounge_a.ktx2"),
                        m_scans->loadTexture("materials/marine/marine_lounge_n.ktx2"),
                        m_scans->loadTexture("materials/marine/marine_lounge_dials.ktx2"),
                        m_scans->loadTexture("materials/marine/marine_bridge.ktx2"),
                        m_scans->loadTexture("materials/marine/marine_bridge_n.ktx2")};
        m_braid = {m_scans->loadTexture("materials/marine/marine_braid_a.ktx2"),
                   m_scans->loadTexture("materials/marine/marine_braid_n.ktx2")};
    }

    MaterialDesc upholstery() const {
        return {.roughness = 1.f,
                .doubleSided = true,
                .textures = {m_cruiserMaps[1]->texture(), m_cruiserMaps[2]->texture(), m_embossing->texture()},
                .name = "marine upholstery"};
    }

    // The printed gauges and switches of Bowrider. Her chart and stereo have their own glass.
    MaterialDesc loungeDials(bool lit) const {
        const auto sheet = m_loungeMaps[2]->texture();
        return {.emissive = lit ? glm::vec3(.62f, .66f, .70f) : glm::vec3(.16f, .17f, .18f),
                .roughness = .24f,
                .doubleSided = true,
                .textures = {sheet, TextureId{}, TextureId{}, sheet},
                .name = "bowrider instruments"};
    }

    static MaterialDesc loungePointers(bool lit) {
        return {.emissive = lit ? glm::vec3(.85f, .17f, .05f) : glm::vec3(0),
                .roughness = .35f,
                .doubleSided = true,
                .name = "bowrider pointers"};
    }

    Result<void> buildBowrider(Context& c, Scene& s) {
        // Saltwind's finishes by name. Her deck and hull are one coat with the sea's image under the waterline's bulge.
        const auto coat = [&](MaterialDesc desc, std::string_view name,
                              const boatwater::Hull& boat = boatwater::bowrider) {
            desc.doubleSided = true;
            desc.name = name;
            gloss::finish(desc);
            if (name.starts_with("Pilot / Cabin ")) desc.waterLight = false;
            boatwater::reach(desc, boat);
            const bool launch = boat.half == boatwater::bowrider.half;
            boatwater::finish(desc, c.hull, boat, name, launch ? boatwater::launchScreen : boatwater::galeHouse);
            const auto id = s.addMaterial(desc);
            if (boatwater::kind(name) != boatwater::Dry) m_wetFinishes.add(id);
            return BoatModule::Finish{name, id, desc.blend == BlendMode::Opaque};
        };
        const MaterialDesc skin{.surface = c.sand,
                                .roughness = .21f,
                                .metallic = .13f,
                                .textures = {m_gelcoat->texture()},
                                .params = {glm::vec4(0), glm::vec4(-11, 0, 0, 0)}};
        const MaterialDesc bright{.roughness = .18f, .metallic = .85f};
        auto sides = skin;
        applyLivery(sides, ShowModel::Bowrider);
        const auto gelcoat = coat(sides, "Cruiser / Gelcoat");
        const auto steel = coat(bright, "Cruiser / Stainless");
        const auto trim = coat(
            {.roughness = .62f, .textures = {m_loungeMaps[0]->texture(), TextureId{}, m_loungeMaps[1]->texture()}},
            "Cruiser / Lounge trim");
        const auto helm = coat({.roughness = .26f, .metallic = .52f}, "Cruiser / Helm");
        const auto dials = BoatModule::Finish{"Cruiser / Lounge dials", s.addMaterial(loungeDials(false))};
        m_launchStereo = s.addMaterial({.surface = c.bridge,
                                        .roughness = .30f,
                                        .doubleSided = true,
                                        .textures = {m_squallFaces->texture()},
                                        .params = {glm::vec4(0), glm::vec4(0, 0, 0, BridgeDisplay::squallDials)},
                                        .name = "Cruiser / Squall dials",
                                        .wetness = 0.f, .snow = 0.f});
        // The deck and the fittings of the Pilot have the same finishes, at her own size.
        m_pilotCoat = coat(skin, "Cruiser / Gelcoat", boatwater::pilot).material;
        auto workSteel = bright;
        pilotfinish::polished(workSteel, m_cruiserMaps[3]->texture());
        m_pilotSteel = coat(workSteel, "Cruiser / Stainless", boatwater::pilot).material;
        const auto pane = [&](gloss::PilotGlass type) {
            return coat(gloss::pilotPane(type), "Cruiser / Glazing", boatwater::pilot).material;
        };
        m_pilotGlass = pane(gloss::PilotGlass::Wheelhouse);
        m_pilotDeflector = pane(gloss::PilotGlass::Deflector);
        m_pilotHatch = pane(gloss::PilotGlass::Hatch);
        m_pilotFender = coat({.roughness = .64f, .textures = {TextureId{}, TextureId{}, m_embossing->texture()}},
                             "Pilot / Fender", boatwater::pilot).material;
        if (m_pilotMaps[pilotfinish::Print][0]) {
            // Both stations share the metric cover charts. The lower
            // seats, buckles and service hatch are under the hard roof.
            const auto trimPair = [&](MaterialDesc fabric, const char* lower, const char* upper) {
                return PilotTrim{coat(fabric, lower, boatwater::pilot), coat(fabric, upper, boatwater::pilot)};
            };
            m_pilotVinyl = trimPair({.roughness = .48f, .textures = {m_cruiserMaps[1]->texture(), TextureId{},
                                                                       m_embossing->texture()}},
                                    "Pilot / Cabin vinyl", "Pilot / Bridge vinyl");
            m_pilotCovers = trimPair({.roughness = .53f, .textures = {m_pilotUpholstery[0]->texture(), TextureId{},
                                                                       m_pilotUpholstery[1]->texture()}},
                                     "Pilot / Cabin upholstery", "Pilot / Bridge upholstery");
            m_pilotHarness = trimPair({.roughness = .64f, .textures = {m_braid[0]->texture(), TextureId{},
                                                                        m_braid[1]->texture()}},
                                      "Pilot / Cabin belts", "Pilot / Bridge belts");
            m_pilotDrySteel = coat(workSteel, "Pilot / Cabin stainless", boatwater::pilot);
            m_pilotDryRubber = coat({.roughness = .64f, .textures = {TextureId{}, TextureId{}, m_embossing->texture()}},
                                    "Pilot / Cabin rubber", boatwater::pilot);
            m_pilotPanel = coat({.roughness = .66f, .textures = {m_pilotBoarding[0]->texture(), TextureId{},
                                                                 m_pilotBoarding[1]->texture()}},
                                "Pilot / Boarding deck", boatwater::pilot).material;
            m_pilotBelt = coat({.roughness = .656f, .textures = {m_pilotBelting[0]->texture(), TextureId{},
                                                                 m_pilotBelting[1]->texture()}},
                               "Pilot / Belting", boatwater::pilot).material;
            m_pilotCordage = coat({.roughness = .66f, .textures = {m_braid[0]->texture(), TextureId{},
                                                                   m_braid[1]->texture()}},
                                  "Cruiser / Cordage", boatwater::pilot).material;
            for (std::size_t i = 0; i < pilotfinish::finishes.size(); ++i) {
                const auto& spec = pilotfinish::finishes[i];
                MaterialDesc desc{};
                spec.bind(desc, [this](auto tile, auto j) { return m_pilotMaps[tile][j]->texture(); });
                desc.name = spec.name;
                desc.doubleSided = true;
                gloss::finish(desc);
                boatwater::finish(desc, c.hull, boatwater::pilot, spec.name, boatwater::galeHouse);
                if (livery::pilotUpper(spec.name)) {
                    desc.waterLight = false;
                    applyLivery(desc, ShowModel::Pilot);
                    m_pilotUpper[i] = desc;
                }
                const auto id = s.addMaterial(desc);
                m_pilotKit[i] = {spec.name, id};
                m_wetFinishes.add(id);
            }
        }
        m_launchPlotter.buildPanel(s, c.bridge, "bowrider display", BridgeDisplay::plotterPage);
        const auto plotter = BoatModule::Finish{"Cruiser / Lounge display", m_launchPlotter.material, false};
        const auto pointer = BoatModule::Finish{"Cruiser / Pointer", s.addMaterial(loungePointers(false))};
        const auto lens = coat({.surface = c.sand,
                                .roughness = .18f,
                                .metallic = .18f,
                                .params = {glm::vec4(0), glm::vec4(boatlamps::lensCode, boatlamps::lensGlow, .63f, 0)}},
                               "Cruiser / Lens");
        m_launchLenses = lens.material;
        m_launchDials = dials.material;
        m_launchPointers = pointer.material;
        // The hull and the gate of the windscreen share these.
        const auto drive = coat({.roughness = .36f, .metallic = .44f}, "Cruiser / Drive");
        const auto enamel = coat({.roughness = .17f, .metallic = .32f}, "Cruiser / Enamel");
        const auto screen = coat(
            {.baseColor = {1, 1, 1, .56f}, .roughness = .08f, .metallic = .23f, .blend = BlendMode::AlphaBlend},
            "Cruiser / Screen");
        if (auto r = m_launchGear.hull.load(
                s, "bowrider-hull", Bowrider::hullOrigin,
                {gelcoat, steel, trim, helm, dials, plotter, {"Cruiser / Squall dials", m_launchStereo, false},
                 coat({.roughness = .56f,
                       .textures = {m_cruiserMaps[1]->texture(), TextureId{}, m_embossing->texture()}},
                      "Cruiser / Vinyl"),
                 drive,
                 lens,
                 pointer,
                 enamel,
                 screen});
            !r)
            return r;
        if (auto r = m_launchGear.gate.load(s, "bowrider-gate", Bowrider::hullOrigin, {steel, drive, enamel, screen}); !r)
            return r;
        if (auto r = m_launchGear.lanyard.load(
                s, "bowrider-lanyard", Bowrider::hullOrigin,
                {coat({.roughness = .66f, .textures = {m_braid[0]->texture(), TextureId{}, m_braid[1]->texture()}},
                      "Cruiser / Cordage"),
                 steel, helm});
            !r)
            return r;
        if (auto r = m_launchGear.wheel.load(
                s, "bowrider-wheel", Bowrider::hullOrigin,
                {steel, trim, helm,
                 coat({.roughness = .52f,
                       .textures = {m_loungeMaps[3]->texture(), TextureId{}, m_loungeMaps[4]->texture()}},
                      "Cruiser / Lounge grip")});
            !r)
            return r;
        const auto rivaro =
            coat({.roughness = .22f, .metallic = .25f, .textures = {m_rivaroArt->texture()}}, "Rivaro / Enamel");
        const std::array<std::pair<BoatModule*, std::string_view>, 5> engine{
            {{&m_launchGear.mount, "bowrider-mount"},
             {&m_launchGear.tilt, "bowrider-tilt"},
             {&m_launchGear.hose, "bowrider-harness"},
             {&m_launchGear.drive, "bowrider-drive"},
             {&m_launchGear.prop, "bowrider-prop"}}};
        for (const auto& [module, name] : engine)
            if (auto r = module->load(s, name, Bowrider::driveOrigin, {rivaro}); !r) return r;
        lightBowrider(s);
        if (auto r = m_launchGlares.load(s, {{Bowrider::staffLamp},
                                             {Bowrider::mirror(Bowrider::sideLamp, -1), boatlamps::Side, -1},
                                             {Bowrider::sideLamp, boatlamps::Side, 1}});
            !r)
            return r;
        m_boat = bowrider(kMooring, kMooredYaw);
        return {};
    }

    // A finish of the engine's own with the water on it.
    MaterialId wetFinish(Scene& s, SurfaceId hull, MaterialDesc desc, const boatwater::Hull& boat,
                         std::string_view name = {}, const boatwater::Cabin& in = {}) {
        boatwater::finish(desc, hull, boat, name.empty() ? std::string_view(desc.name) : name, in);
        const auto id = s.addMaterial(desc);
        m_wetFinishes.add(id);
        return id;
    }

    // Each sister shares the shell and the Saltwind registration sheet.
    // Only the three tabular digits differ. Keep the water channels free.
    MaterialDesc cruiserEnamel(SurfaceId surface, int number, bool mouldings = false) const {
        auto enamel = sportEnamel(surface, m_cruiserMaps[4]->texture(), m_registrations->texture(),
                                  m_gelcoat->texture(), number, mouldings);
        if (number == 871) applyLivery(enamel, ShowModel::Sport);
        return enamel;
    }

    Result<void> buildCruiser(Context& c, Scene& s, MeshId bulb, TextureId skyline) {
        // The seas over her ride in these finishes, so her sisters get copies of their own.
        const auto splashed = [&](MaterialDesc desc) {
            const auto id = s.addMaterial(desc);
            m_sportFinishes.push_back({id, std::move(desc)});
            return id;
        };
        m_sportFinishes.clear();
        m_lidPaint = splashed(cruiserEnamel(c.sand, 871));
        const auto mouldings = splashed(cruiserEnamel(c.sand, 871, true));
        const auto bonded = splashed(
            gloss::glass({.surface = c.sand,
                          .roughness = 0.072f,
                          .metallic = 0.39f,
                          .doubleSided = true,
                          .params = {glm::vec4(0), glm::vec4(-8, 0, 0, 0), boatwater::reach(boatwater::sport)},
                          .name = "bonded cabin glass",
                          .waterLight = true}));
        m_wetFinishes.add(bonded);
        const auto wet = [&](MaterialDesc desc) {
            return wetFinish(s, c.hull, std::move(desc), boatwater::sport, {}, boatwater::sportHouse);
        };
        const auto smoke =
            wet(gloss::glass({.roughness = 0.082f, .metallic = 0.54f, .doubleSided = true, .name = "smoked glass"}));
        auto pane = gloss::glass({.surface = c.sand,
                                  .baseColor = {1, 1, 1, 0.645f},
                                  .roughness = 0.072f,
                                  .metallic = 0.15f,
                                  .blend = BlendMode::AlphaBlend,
                                  .doubleSided = true,
                                  .textures = {TextureId{}, TextureId{}, TextureId{}, skyline},
                                  .params = {glm::vec4(0), glm::vec4(-4, 0, 0, 0), boatwater::reach(boatwater::sport)},
                                  .name = "panoramic screen"});
        const auto windshield = splashed(pane);
        // The sliding roof: the same glass, dyed through. What the sun and the sky send in is dimmed with it.
        pane.baseColor.a = 1 - RoofPanel::passes;
        pane.params[1].y = 1;
        pane.name = "privacy roof glass";
        const auto shade = splashed(pane);
        const auto frame = wet({.roughness = 0.49f, .doubleSided = true, .name = "cockpit"});
        const auto steel = wet({.roughness = 1.f,
                                .metallic = 1.f,
                                .doubleSided = true,
                                .textures = {TextureId{}, m_cruiserMaps[3]->texture()},
                                .name = "polished stainless"});
        const auto alloy = wet({.roughness = .34f, .metallic = .82f, .doubleSided = true, .name = "satin alloy rails"});
        m_landingTeak =
            splashed({.surface = c.sand,
                           .roughness = .38f,
                           .textures = {m_swimSheet->texture(), TextureId{}, m_teakRelief[1]->texture()},
                           .params = {glm::vec4(0), glm::vec4(-3, 0, 2, 0), boatwater::reach(boatwater::sport)},
                           .name = "swim step teak"});
        if (auto r = m_locker.load(s, "sport-cruiser-aft", HelmStation::express.origin,
                                   {{"Locker / Lid", m_lidPaint},
                                    {"Locker / Fascia", frame},
                                    {"Locker / Alloy", steel},
                                    {"Locker / Teak", m_landingTeak}});
            !r)
            return r;
        m_planks = {.surface = c.sand,
                    .roughness = 0.38f,
                    .textures = {m_cruiserMaps[0]->texture(), TextureId{}, m_teakRelief[0]->texture()},
                    .params = {glm::vec4(0), glm::vec4(-3, 0, 1, 0), boatwater::reach(boatwater::sport)},
                    .name = "satin teak"};
        m_teakFinish = s.addMaterial(m_planks);
        m_sportSeas = {};
        for (std::size_t index = 0; index < m_cruiserLenses.size(); ++index)
            m_cruiserLenses[index] = s.addMaterial(navigationLens(index, m_lampsOn));
        m_washLens = s.addMaterial(washLens(m_lampsOn));
        const auto white = s.addMaterial({.surface = c.sand,
                                          .roughness = .18f,
                                          .params = {glm::vec4(0), glm::vec4(boatlamps::lensCode, 13.6f, 0, 3.f)},
                                          .name = "masthead and stern lamps"});
        if (auto r = m_sportRig.load(s, m_lidPaint, mouldings, bonded, smoke, windshield, shade, frame, steel, alloy,
                                     wet(upholstery()), m_teakFinish, m_cruiserLenses, m_washLens, white,
                                     wet({.roughness = .28f, .name = "radar scanner"}));
            !r)
            return r;
        BoatGlass::express(); // laid out while the picture is still that of the loading screen
        m_express.build(s, c.bridge, c.inlay, true);
        if (auto r = m_sportHelm.load(s, true, m_express); !r) return r;
        m_bowSprays = {};
        for (std::size_t i = 0; i < (m_strategy ? m_bowSprays.size() : 1); ++i) {
            const auto budget = m_strategy && i == int(Vessel::Bowrider) ? 1300u : 3072u;
            if (auto result = m_bowSprays[i].create(s, c.breaker, budget, !m_strategy); !result) return Error{result.error()};
        }
        auto cruiserWake = BowSpray::wakeDesc(BowSprayProfile::Planing);
        cruiserWake.halfLength += Cruiser::aftExtension * 0.5f;
        m_cruiserWake = s.addWake(cruiserWake);
        m_yachtWake = s.addWake(BowSpray::wakeDesc(BowSprayProfile::Displacement));
        m_wake = s.addWake(BowSpray::wakeDesc(BowSprayProfile::Runabout));
        auto foam = s.addParticles(frothDesc());
        if (!foam) return Error{foam.error()};
        m_froth = *foam;
        auto crestSpray = s.addParticles(WashStreams::crestDesc());
        if (!crestSpray) return Error{crestSpray.error()};
        m_crestSpray = *crestSpray;
        auto bubbles = s.addParticles(WashStreams::bubbleDesc());
        if (!bubbles) return Error{bubbles.error()};
        m_bubbles = *bubbles;
        s.setParticlesVisible(m_bubbles, false);
        auto drops = s.addParticles(AnchorWater::dropDesc());
        if (!drops) return Error{drops.error()};
        m_anchorDrops = *drops;
        if (c.plume)
            if (auto r = m_wash.create(c.app.device(), s, *m_jobs, c.plume); !r) return r;
        if (c.plume && c.silt)
            if (auto r = m_sand.create(s, c.silt, m_wash.grain()); !r) return r;
        if (c.plume && c.slam && !m_strategy)
            if (auto r = m_burst.create(s, c.slam, m_wash.grain()); !r) return r;
        const auto lamp = makeLamp(s, {});
        // The windows of all running lights glow themselves. These throw what falls on the hoop, the roof and the deck.
        lamp(berth::sportMast(), {}, 0.f, true, true, boatlamps::Mast);
        lamp({.type = LightType::Spot,
              .color = {0.91f, 0.97f, 1.0f},
              .intensity = 0.62f,
              .position = Cruiser::sternLight,
              .direction = glm::normalize(glm::vec3(0, -0.52f, 1.f)),
              .range = 3.4f,
              .innerAngle = 0.55f,
              .outerAngle = 1.28f},
             {}, 0.f, true, true, boatlamps::WhiteAft);
        lamp(berth::sportRoof(), {}, 0, true, true);
        for (float side : {-1.0f, 1.0f}) {
            // From ahead to abaft the beam, down onto the side deck and its rail. The screen shades everything inboard.
            const std::size_t index = side < 0 ? 0 : 1;
            lamp({.type = LightType::Spot,
                  .color = navigationColour(index),
                  .intensity = .46f,
                  .position = Cruiser::sidelight(side) + glm::vec3(side * 0.036f, 0, -0.006f),
                  .direction = glm::normalize(glm::vec3(side * .78f, -.46f, -.52f)),
                  .range = 2.3f,
                  .innerAngle = .55f,
                  .outerAngle = 1.24f},
                 {}, 0.f, true, true, boatlamps::Side);
            // One soft pool per staircase covers the three recessed
            // lenses. They already have emissive faces, so omit the bulb.
            lamp(berth::sportSteps(side), {}, 0.f, true, true);
            // Keep warm spill inside the cockpit and let the swim platform shade the transom.
            lamp(berth::sportCockpit(side), {}, 0.f, true, true);
            lamp(berth::sportWash(side), {}, 0, true, true, boatlamps::Underwater);
        }
        // A wind-torn veil of short streaks. Keep each drop narrow even as
        // the cloud disperses, including views straight down the wind.
        const auto mist = s.addParticles({.maxParticles = 8192,
                                          .seed = 17,
                                          .rate = 0,
                                          .lifetime = {0.24f, 0.72f},
                                          .speed = {0.86f, 3.1f},
                                          .direction = {0, 1, 0},
                                          .spread = 0.83f,
                                          .size = {0.009f, 0.057f},
                                          .gravity = {0, -8.9f, 0},
                                          .drag = 2.45f,
                                          .noise = 1.24f,
                                          .noiseScale = 1.15f,
                                          .wind = 0.61f,
                                          .color = {1.2f, 1.24f, 1.3f},
                                          .opacity = 0.38f,
                                          .sizeOverLife = {{0, 0.63f}, {0.21f, 1.f}, {1, 0.37f}},
                                          .brightnessVariation = 0.48f,
                                          .blend = particles::Blend::Alpha,
                                          .sprite = particles::Sprite::Soft,
                                          .facing = particles::Facing::Velocity,
                                          .stretch = 0.036f,
                                          .softness = 0.095f,
                                          .nearFade = 2.6f,
                                          .lit = true});
        if (!mist) return Error{mist.error()};
        m_mist = *mist;
        s.setParticlesVisible(m_mist, false);
        return m_sternDrives.build(s);
    }

    using Sector = std::pair<int, int>;
    static constexpr int sectorSize = 1000;
    static constexpr int sectorCells = 125;
    struct TreeParts {
        InstanceId stem, leaves;
    };
    struct Species {
        MeshId stem, crown;
    };
    struct CayPlant {
        TreeParts reduced, full;
        glm::vec3 at;
        glm::vec4 sway;
        float fine = 0, coarse = 0;
        strategy::SpeciesGroup group = strategy::SpeciesGroup::Coconut;
        unsigned model = 0;
        float casterArm = 0;
        glm::mat4 pose{1.f};
        TreeParts foreground{};
        float sharp = 0;
        float level = -1; // share of the LOD 1 mesh, negative before the first frame
        glm::vec3 shade = leafShade(at);
        // The plants of a wood get their instances when they come into view.
        enum class Habit : std::uint8_t { Placed, Tree, Shrub, Oats } habit = Habit::Placed;
        island::KeyWoods::Skyline skyline{};
        float sight = 0, range = 0, shown = 0; // KeyWoods::Plant, and the share of pixels it keeps
        bool inner = false;
    };
    // Plants that stand together, so that a distant shore costs one test.
    struct Wood {
        glm::vec2 centre;
        float radius;
        std::size_t first, end;
        bool near = false;
    };

    // Soil, age and season set the green of a tree, and neighbours resemble each other. Green stays the largest
    // channel: canopy.hlsl reads the light inside a crown from it.
    static glm::vec3 leafShade(const glm::vec3& at) {
        const float own = glm::fract(std::sin(at.x * 12.9898f + at.z * 78.233f) * 43758.547f);
        const float warm = glm::smoothstep(.12f, .88f, .5f * own + .5f * valueNoise(glm::vec2(at.x, at.z) / 19.f));
        return glm::mix(glm::vec3(.80f, 1.f, 1.02f), glm::vec3(1.f, 1.f, .74f), warm);
    }
    struct SectorMesh {
        float detail = -1.f;
        std::vector<CayPlant> props;
        std::vector<Wood> woods; // over `props`. Without any, all of them are near
        std::vector<InstanceId> bed;
        std::vector<MeshId> meshes;
    };
    struct CayScrub {
        Species shrub;
        MeshId sparse, oats, distantOats;
        float oatHeight = 0;
    };
    std::array<CayScrub, 3> m_cayScrub;
    MaterialId m_shoots, m_sparseShoots, m_twigs, m_oats, m_distantOats;
    MaterialId m_beachSand, m_limestone, m_channels;
    std::map<Sector, SectorMesh> m_sectors;
    struct HorizonIsland {
        InstanceId bank;
        std::vector<InstanceId> trees;
    };
    std::vector<HorizonIsland> m_horizon;
    MaterialId m_farIsland, m_fadingIsland;
    int m_detailedCays = 0, m_blendingCays = 0;
    strategy::Groves m_islandGroves;
    std::array<int, std::size_t(strategy::SpeciesGroup::Rosette) + 1> m_nearbyTrees{};
    std::bitset<64> m_nearbyBroadleaf;
    int m_closePalms = 0;
    float m_cayWind = 0, m_groveWind = 0, m_groveBend = 0;
    int m_closeGroveTrees = 0;

    void resetGroveStats() {
        m_nearbyTrees.fill(0);
        m_nearbyBroadleaf.reset();
        m_closePalms = m_closeGroveTrees = 0;
        m_cayWind = m_groveWind = m_groveBend = 0;
    }

    Result<void> buildHorizon(Context& c, Scene& scene) {
        if (!archipelago().half) return {};
#if CRUISER_CLUSTER_LOD
        m_clusterPilot = true;
        settings.clusterLodErrorPixels = 1.5f;
        settings.gpuClusterLod = true;
#endif
        m_farIsland = scene.addMaterial({.roughness = .95f, .doubleSided = true, .name = "distant keys"});
        if (c.cay && c.plants)
            m_fadingIsland = scene.addMaterial({.surface = c.cay, .roughness = .95f, .doubleSided = true,
                                                .params = {glm::vec4(0), glm::vec4(0), glm::vec4(0, 0, 2, 1)}, .name = "approaching keys"});
        std::array<MeshId, strategy::keys.size()> profiles{};
        const auto& islands = archipelago().islands;
        m_horizon.resize(islands.size());
        for (std::size_t i = strategy::keys.size(); i < islands.size(); ++i) {
            const auto& cay = islands[i];
            const auto& source = strategy::keys[cay.profile];
            auto& mesh = profiles[cay.profile];
            if (!mesh) {
                auto result = staticScenery(scene, strategy::horizonCay(source), true);
                if (!result) return Error{result.error()};
                mesh = *result;
            }
            const float scale = cay.radii.x / source.radii.x;
            const auto model = placed({cay.centre.x, 0, cay.centre.y}, glm::vec3(scale), -cay.angle);
            auto& far = m_horizon[i];
            far.bank =
                scene.addInstance({.mesh = mesh, .material = m_farIsland, .transform = model, .castsShadows = false});
            // Reuse authored LOD 3 at the horizon, with exactly the bank's coverage.
            const auto& palms = m_islandGroves.families.at(strategy::SpeciesGroup::Coconut);
            const int count = 3 + int(source.radii.x * source.radii.y / 115.f);
            for (int j = 0; j < count; ++j) {
                const float t = (j + .35f) * 3.f / count;
                const auto p =
                    glm::vec2(glm::mix(source.ridge[int(t)], source.ridge[int(t) + 1], glm::fract(t))) * source.radii;
                const float h = source.inland(p) * .135f;
                if (h < .3f) continue;
                const auto& palm = palms[(i + j) % palms.size()];
                const float size = (7.f + 2.2f * std::cos(j * 2.4f)) / palm.height;
                const auto pose = model * placed({p.x, h - .1f, p.y}, glm::vec3(size), j * 2.4f);
                for (auto part : {palm.distant.stem, palm.distant.crown})
                    far.trees.push_back(scene.addInstance({.mesh = part.mesh,
                                                           .material = part.material,
                                                           .transform = pose,
                                                           .custom = {0, 0, 0, -.125f},
                                                           .castsShadows = false}));
            }
        }
        return {};
    }

    // Coverage is a function of distance, independent of sector load order or direction of travel.
    // The channel bed stays in place under both representations.
    void cayDetail(int i, SectorMesh& tile, float detail) {
        if (tile.detail == detail) return;
        const auto far = m_horizon[i].bank;
        const bool blend = detail > 0 && detail < 1;
        const bool wasBlending = tile.detail > 0 && tile.detail < 1;
        if (blend != wasBlending) m_scene->setInstanceMaterial(far, blend ? m_fadingIsland : m_farIsland);
        const glm::vec4 coverage(0, blend ? detail - 1.f : 0.f, 0, 0);
        if (blend || wasBlending) m_scene->setInstanceColor(far, glm::vec4(1), coverage);
        m_scene->setVisible(far, detail < 1);
        for (auto id : m_horizon[i].trees) {
            m_scene->setVisible(id, detail < 1);
            if (blend || wasBlending) m_scene->setInstanceColor(id, glm::vec4(1), {0, coverage.y, 0, -.125f});
        }
        for (std::size_t j = 1; j < tile.bed.size(); ++j) {
            m_scene->setVisible(tile.bed[j], detail > 0);
            m_scene->setInstanceColor(tile.bed[j], glm::vec4(1), coverage);
        }
        tile.detail = detail;
    }

    using TreeBounds = std::map<std::string, island::TreeShape>;
    Result<void> loadGroves(Scene& scene, SurfaceId plants, SurfaceId garden = {}, TreeBounds* bounds = nullptr) {
        auto result = m_islandGroves.load(
            scene, plants, garden,
            [&](const char* path) {
                m_groveMaps.push_back(m_scans->loadTexture(path));
                return m_groveMaps.back()->texture();
            },
            [&](const std::string& key, const auto& vertices, auto indices) {
                if (bounds) (*bounds)[key].include(vertices, indices);
            });
        if (!result) return result;
        // The archipelago is seen from the water. Its trees keep the catalog's next level at arm's length, which saves
        // the website a download larger than everything else together.
        if (m_isles) return {};
        return loadGarden(scene, bounds);
    }

#if CRUISER_TREE_STREAM
    std::map<std::string, MeshStream::Id> m_garden;
#else
    std::map<std::string, Species> m_garden;
#endif

    Result<void> loadGarden(Scene& scene, TreeBounds* bounds) {
#if CRUISER_TREE_STREAM
        m_treeStream.emplace(scene, *m_jobs, MeshStream::Settings{.preload = 5, .keep = 12, .maxPending = 5});
#endif
        auto file = fs::readAsset("vegetation/garden.qmodel");
        if (!file) return Error{file.error()};
        auto detail = assets::readModel(*file);
        if (!detail) return Error{detail.error()};
        std::map<std::string, std::array<MeshData, 2>> parts;
        for (const auto& mesh : detail->meshes) {
            const auto& name = detail->materials[mesh.material].name;
            const auto split = name.find("/lod0/");
            if (split == std::string::npos || mesh.lods.empty())
                return Error{"Invalid Saltwind garden mesh " + name};
            const auto key = name.substr(0, split);
            auto& part = parts[key][name.ends_with("/crown") ? 1 : 0];
            const auto& lod = mesh.lods.front();
            part.vertices.reserve(mesh.vertices.size());
            for (const auto& v : mesh.vertices)
                part.vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
            auto indices = std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount);
            part.indices.assign(indices.begin(), indices.end());
            if (bounds) (*bounds)[key].include(part.vertices, part.indices);
        }
        for (const auto& [group, trees] : m_islandGroves.families) {
            for (const auto& tree : trees) {
                auto& pair = parts[tree.name];
                if (pair[0].indices.empty() || pair[1].indices.empty())
                    return Error{"Missing Saltwind garden detail for " + tree.name};
#if CRUISER_TREE_STREAM
                const auto trunk = tree.distant.stem.mesh;
                const auto crown = tree.close.crown.mesh;
                auto data = std::make_shared<const std::array<MeshData, 2>>(std::move(pair));
                m_garden[tree.name] = m_treeStream->add([data, trunk, crown] {
                    std::vector<MeshStream::Part> result;
                    result.reserve(2);
                    result.push_back({(*data)[0], trunk, .028f, true});
                    // The close crown casts the shadow of the intermediate one,
                    // which keeps its cut-out and a tenth of the triangles.
                    result.push_back({(*data)[1], crown, .028f, true});
                    return result;
                });
#else
                auto stem = addMesh(scene, pair[0]), crown = addMesh(scene, pair[1]);
                if (!stem) return Error{stem.error()};
                if (!crown) return Error{crown.error()};
                m_garden[tree.name] = {*stem, *crown};
#endif
            }
        }
        return {};
    }

    void placeGroveTree(Scene& scene, SectorMesh& tile, strategy::GroveLayout& layout,
                        strategy::SpeciesGroup group, unsigned variant, glm::vec2 p, float ground, float scale, float yaw) {
        const auto& family = m_islandGroves.families.at(group);
        const auto model = layout.choose(group, p, variant, unsigned(family.size()));
        const auto& tree = family[model];
        const bool mangrove = group == strategy::SpeciesGroup::Mangrove;
        const auto size = mangrove ? scale * glm::vec3(1.12f, .86f, 1.12f) : glm::vec3(scale);
        const auto pose = placed({p.x, ground, p.y}, size, yaw);
        const auto place = [&](const strategy::Groves::Level& level) {
            const auto part = [&](const strategy::Groves::Part& x) {
                return scene.addInstance({.mesh = x.mesh, .material = x.material, .transform = pose, .visible = false});
            };
            return TreeParts{part(level.stem), part(level.crown)};
        };
        const float h = size.y * tree.height;
        // The GLB is already rooted and posed. The shader only applies the wind.
        tile.props.push_back({place(tree.distant), place(tree.close), {p.x, ground + h * .7f, p.y},
                              {h, 0, 0, -.375f}, 0, 0, group, model, tree.casterArm * std::max(size.x, size.y), pose});
    }

    // Grow a connected patch before submitting any instances. A narrow or
    // occupied shore stays bare if it can't support a continuous canopy.
    int mangrovePatch(Scene& scene, SectorMesh& tile, MeshData& shelf, std::size_t first, const island::Key& key,
                      glm::vec2 seed, Random& rng, const auto& blocked) {
        struct Site {
            glm::vec2 q, p;
            float ground;
        };
        std::array<Site, 30> patch;
        const int target = std::clamp(int(key.radii.x * .8f), 14, int(patch.size()) - 4) + int(rng.next() % 5);
        int count = 0;
        const auto sample = [&](glm::vec2 q) -> std::optional<Site> {
            if (std::abs(q.x) >= 1.59f || std::abs(q.y) >= 1.79f) return {};
            const float ground = island::Key::ground(shelf, first, q);
            const auto p = key.world(q);
            if (ground < -.26f || ground > .42f) return {};
            if (std::any_of(patch.begin(), patch.begin() + count, [&](const Site& site) {
                    return glm::distance(p, site.p) < 1.16f;
                }) || blocked(p)) return {};
            return Site{q, p, ground};
        };
        const auto root = sample(seed);
        if (!root) return 0;
        patch[count++] = *root;

        // Walk both ways along the waterline before filling the banks behind
        // the roots. Prefer sites near sea level and turn with the shore.
        const auto offset = [&](float angle) {
            return glm::vec2(std::cos(angle), std::sin(angle)) * rng.uniform(1.35f, 1.92f) / key.radii;
        };
        for (int arm = 0; arm < 2; ++arm) {
            auto tip = *root;
            for (int step = 0; step < target / 4; ++step) {
                std::optional<Site> next;
                float best = 0;
                const float phase = rng.uniform(0, glm::two_pi<float>());
                for (int j = 0; j < 12; ++j) {
                    const auto site = sample(tip.q + offset(phase + j * glm::two_pi<float>() / 12.f));
                    if (!site) continue;
                    if (arm && !step && count > 1 && glm::dot(site->p - root->p, patch[1].p - root->p) > 0) continue;
                    const float progress = glm::distance(site->p, root->p) - glm::distance(tip.p, root->p);
                    const float score = progress - 3.f * std::abs(site->ground);
                    if (score > best) {
                        next = site;
                        best = score;
                    }
                }
                if (!next) break;
                tip = *next;
                patch[count++] = tip;
            }
        }
        const int shoreline = count;
        for (int attempt = 0; attempt < 180 && count < target; ++attempt) {
            const auto& parent = patch[rng.next() % shoreline];
            const auto site = sample(parent.q + offset(rng.uniform(0, glm::two_pi<float>())));
            if (site) patch[count++] = *site;
        }
        if (count < 7) return 0;
        strategy::GroveLayout layout;
        for (int i = 0; i < count; ++i) {
            const auto& site = patch[i];
            // The outer crowns sit just above the prop roots. Let a few
            // taller stems emerge from the back of the stand.
            const float fringe = 1.f - glm::smoothstep(-.2f, .19f, site.ground);
            const float edge = glm::smoothstep(.16f * target, .42f * target, glm::distance(site.p, root->p));
            const float maturity = glm::smoothstep(.24f, .76f, valueNoise(site.p / 5.f));
            const float scale = rng.uniform(.64f, .84f) * (.86f + .2f * maturity) *
                                (1.f - .28f * edge - .21f * fringe);
            const auto variety = rng.next();
            placeGroveTree(scene, tile, layout, strategy::SpeciesGroup::Mangrove, variety, site.p, site.ground, scale,
                           rng.uniform(0, glm::two_pi<float>()));
            island::crownShade(shelf, first, site.q, site.p, 3.2f * scale);
        }
        return count;
    }

    // Two levels of a tree trade places in a moment once it crosses the limit. At rest it shows only
    // one of them, without a dither. A margin keeps a tree near the limit from turning back.
    static float exchange(float share, float distance, float limit, float dt, float seconds) {
        const bool fine = distance < limit * (share > .5f ? 1.06f : .96f);
        if (share < 0 || dt <= 0) return fine ? 1.f : 0.f;
        return glm::clamp(share + (fine ? dt : -dt) / seconds, 0.f, 1.f);
    }

    // Closeness to the bole, not just the centre of a high crown. A camera
    // beside a tall palm needs the root flare at the same time as the fronds.
    float foregroundTree(CayPlant& plant, glm::vec3 eye, float fine, float dt) {
        const float h = plant.sway.x;
        const glm::vec3 base(plant.pose[3]);
        const float distance = glm::distance(eye, base + glm::vec3(0, glm::clamp(eye.y - base.y, 0.f, h), 0));
        const float limit = glm::clamp(1.45f * h, 7.f, 15.f) * (m_mobileTrees ? .72f : 1.f);
        if (fine == 1.f && distance < limit + 5.f && !m_garden.empty()) {
            const auto& tree = m_islandGroves.families.at(plant.group)[plant.model];
            const auto& source = m_garden.at(tree.name);
#if CRUISER_TREE_STREAM
            m_treeStream->request(source, distance - limit);
            const auto meshes = m_treeStream->meshes(source);
            if (meshes.empty()) return 0.f;
            const Species high{meshes[0], meshes[1]};
#else
            const Species high = source;
#endif
            const float weight = exchange(plant.sharp, distance, .88f * limit, dt, .3f);
            if (weight > 0) {
                if (!plant.foreground.stem) {
                    const auto part = [&](MeshId id, MaterialId material) {
                        return m_scene->addInstance({.mesh = id, .material = material, .transform = plant.pose,
                            .visible = false, .castsShadows = m_treePass != TreePass::NoCaster});
                    };
                    plant.foreground = {part(high.stem, tree.close.stem.foreground),
                                        part(high.crown, tree.close.crown.foreground)};
                }
                return weight;
            }
        }
        releaseForeground(plant);
        return 0.f;
    }

    // Both instances go before the stream evicts the mesh pair.
    void releaseForeground(CayPlant& plant) {
        if (!plant.foreground.stem) return;
        m_scene->removeInstance(plant.foreground.stem);
        m_scene->removeInstance(plant.foreground.leaves);
        plant.foreground = {};
    }

    std::array<strategy::Groves::Level, 2> plantLevels(const CayPlant& plant) const {
        using Part = strategy::Groves::Part;
        if (plant.habit == CayPlant::Habit::Shrub) {
            const auto& bush = m_cayScrub[plant.model];
            return {{{Part{}, Part{bush.sparse, m_sparseShoots}},
                     {Part{bush.shrub.stem, m_twigs}, Part{bush.shrub.crown, m_shoots}}}};
        }
        if (plant.habit == CayPlant::Habit::Oats) {
            const auto& bush = m_cayScrub[plant.model];
            return {{{Part{}, Part{bush.distantOats, m_distantOats}}, {Part{}, Part{bush.oats, m_oats}}}};
        }
        const auto& tree = m_islandGroves.families.at(plant.group)[plant.model];
        return {tree.distant, tree.close};
    }

    // Behind ten metres of other crowns nothing of it shows from the eye's height.
    static bool covered(const CayPlant& plant, glm::vec3 eye) {
        const glm::vec2 d(eye.x - plant.pose[3].x, eye.z - plant.pose[3].z);
        constexpr int n = island::KeyWoods::bearings;
        const float turn = std::atan2(d.y, d.x) * (float(n) / 6.283185f);
        if (plant.inner) // The canopy hides the screen in the heart of a wood from above.
            return eye.y - plant.sight > (plant.shown > .5f ? .24f : .20f) * glm::length(d);
        const auto k = unsigned(int(std::floor(turn)) + n);
        const float skyline = float(std::min(plant.skyline[k % n], plant.skyline[(k + 1) % n])) / 64.f;
        return (eye.y - plant.sight) / glm::length(d) < skyline - (plant.shown > .5f ? .03f : .012f);
    }

    void cayWind(SectorMesh& tile, float detail, float dt) {
        const auto eye = camera.eye();
        const wx::TreeWindResponse response(m_weather, dt);
        for (auto& plant : std::span(tile.props).first(tile.woods.empty() ? tile.props.size() : 0))
            growPlant(plant, eye, detail, dt, response);
        // Far woods stand still in one level. A quarter of them is looked at in a frame.
        constexpr float reach = 150.f;
        const bool all = dt <= 0 || cameraCut || detail != tile.detail;
        const float zoom = std::tan(.5f * glm::radians(50.f)) / std::tan(.5f * camera.fovY);
        for (std::size_t i = 0; i < tile.woods.size(); ++i) {
            auto& wood = tile.woods[i];
            const bool near = glm::distance(glm::vec2(eye.x, eye.z), wood.centre) < wood.radius + reach;
            if (!all && !near && !wood.near && (m_woodTurn + i) % 4) continue;
            for (auto& plant : std::span(tile.props).subspan(wood.first, wood.end - wood.first)) {
                const float distance = near ? glm::distance(eye, plant.at) : 1e9f;
                if (distance < reach || plant.habit != CayPlant::Habit::Tree) {
                    plant.shown = 1.f;
                    growPlant(plant, eye, detail, dt, response);
                    continue;
                }
                // covered() uses the previous share to keep crowns stable along the skyline.
                // A temporary visibility probe must not reset that history.
                const bool hidden = m_treePass == TreePass::Hidden;
                if (!hidden) {
                    const bool wanted = detail > 0 && !covered(plant, eye) &&
                                        glm::distance(eye, plant.at) < std::min(210.f * plant.sway.x, plant.range) * zoom;
                    const float step = near ? dt / .35f : 4.f * dt / .35f;
                    plant.shown = all ? float(wanted) : glm::clamp(plant.shown + (wanted ? step : -step), 0.f, 1.f);
                }
                plant.level = 0;
                auto sway = plant.sway;
                sway.y = sway.z = 0;
                releaseForeground(plant);
                plant.sharp = 0;
                showPlant(plant, plant.full, 0.f, plant.fine, true, sway);
                showPlant(plant, plant.reduced, hidden ? 0.f : plant.shown, plant.coarse, false, sway);
                plant.sway = sway;
            }
            wood.near = near;
        }
        if (!tile.woods.empty()) tile.detail = detail;
        ++m_woodTurn;
    }
    unsigned m_woodTurn = 0;

    // Instance alpha carries the fraction of pixels assigned to the
    // fine mesh. Both levels test the same pattern in plants.hlsl.
    void showPlant(CayPlant& plant, TreeParts& parts, float weight, float& previous, bool close, glm::vec4 sway) {
        if (previous == weight && sway == plant.sway) return;
        const bool own = plant.habit != CayPlant::Habit::Placed && &parts != &plant.foreground;
        if (own && weight > 0 && !parts.leaves) {
            const auto level = plantLevels(plant)[close];
            const auto part = [&](const strategy::Groves::Part& x) {
                return x.mesh ? m_scene->addInstance({.mesh = x.mesh,
                                                      .material = x.material,
                                                      .transform = plant.pose,
                                                      .visible = false,
                                                      .castsShadows = m_treePass != TreePass::NoCaster && !plant.inner})
                              : InstanceId{};
            };
            parts.stem = part(level.stem);
            parts.leaves = part(level.crown);
            previous = 0;
        }
        const float cover = 1.f + (close ? weight : 1.f - weight);
        for (auto id : {parts.stem, parts.leaves}) {
            if (!id) continue;
            if ((weight > 0) != (previous > 0)) m_scene->setVisible(id, weight > 0);
            if (weight > 0)
                m_scene->setInstanceColor(id, glm::vec4(id == parts.stem ? glm::vec3(1) : plant.shade, cover), sway);
        }
        previous = weight;
        if (own && weight <= 0 && parts.leaves) {
            if (parts.stem) m_scene->removeInstance(parts.stem);
            m_scene->removeInstance(parts.leaves);
            parts = {};
        }
    }

    void growPlant(CayPlant& plant, glm::vec3 eye, float detail, float dt, const wx::TreeWindResponse& response) {
        const float distance = glm::distance(eye, plant.at);
        auto sway = plant.sway;
        const auto update = [&](TreeParts& parts, float weight, float& previous, bool close) {
            showPlant(plant, parts, weight, previous, close, sway);
        };
        if (sway.w >= 0) {
            // Saltwind scrub uses the ordinary root-pinned plant wind.
            // The grass has a lower silhouette than the woody scrub.
            const bool grass =
                plant.habit == CayPlant::Habit::Placed ? !plant.full.stem : plant.habit == CayPlant::Habit::Oats;
            const float thinning = grass ? glm::smoothstep(7.f, 15.f, distance) : glm::smoothstep(24.f, 42.f, distance);
            const float fine = detail * (1.f - thinning);
            const float cover = detail * (1.f - (grass ? glm::smoothstep(42.f, 75.f, distance)
                                                       : glm::smoothstep(85.f, 125.f, distance)));
            update(plant.full, fine, plant.fine, true);
            if (plant.reduced.leaves || plant.habit != CayPlant::Habit::Placed)
                update(plant.reduced, cover - fine, plant.coarse, false);
            return;
        }
        using enum strategy::SpeciesGroup;
        if (distance < 90.f && detail > 0) {
            ++m_nearbyTrees[std::size_t(plant.group)];
            if (plant.group == Broadleaf) m_nearbyBroadleaf.set(plant.model);
        }
        const float range = m_spit && m_spitWeather.stage >= 3 ? .8f : (m_reduceTrees && !m_strategy ? .9f : 1.f);
        const float reach = glm::clamp(plant.sway.x * 8.f, 36.f, 96.f) * range;
        if (detail == 1 && m_treePass != TreePass::Reduced)
            plant.level = exchange(plant.level, distance, .86f * reach, dt, .4f);
        else
            plant.level = 0;
        const float fine = plant.level;
        if (fine == 1 && plant.group != Coconut) ++m_closeGroveTrees;
        if (fine == 1 && plant.group != Broadleaf && plant.group != Mangrove) ++m_closePalms;
        // Distant palms use the same coverage as their beach. Near palms
        // share the weather and the two response times of Free mode.
        float motion =
            m_strategy ? 1.f - glm::smoothstep(140.f, 360.f, distance) : settings.distanceDetail.motion(distance);
        if (plant.habit != CayPlant::Habit::Placed) motion *= 1.f - glm::smoothstep(105.f, 145.f, distance);
        if (detail < 1 || motion == 0) {
            sway.y = detail - 1.f;
            sway.z = 0;
        } else {
            const auto wind = windAt(plant.at);
            const float speed = motion * glm::length(glm::vec2(wind.x, wind.z));
            const float offset = plant.at.x * .37f + plant.at.z * .28f;
            const auto kind = plant.group == Mangrove    ? wx::TreeKind::Mangrove
                              : plant.group == Broadleaf ? wx::TreeKind::Broadleaf
                                                         : wx::TreeKind::Palm;
            const auto state = response.step({std::max(0.f, sway.y), sway.z}, speed, kind, offset, fine);
            sway.y = state.bend;
            sway.z = state.crownSpeed;
            if (!m_strategy)
                m_canopyMotion.cayShift =
                    std::max(m_canopyMotion.cayShift, CanopyMotion::filtered(plant.casterArm, sway.x, sway.y, sway.z));
            m_cayWind = std::max(m_cayWind, sway.z);
            if (distance < 90.f) m_groveBend = std::max(m_groveBend, sway.y);
            if (plant.group != Coconut) m_groveWind = std::max(m_groveWind, sway.z);
        }
        const float sharp = foregroundTree(plant, eye, fine, dt);
        update(plant.reduced, detail > 0 ? 1.f - fine : 0.f, plant.coarse, false);
        update(plant.full, fine - sharp, plant.fine, true);
        update(plant.foreground, sharp, plant.sharp, false);
        plant.sway = sway;
    }

    // Turns the plan of a shore into plants of the home scene, by squares that are looked at one by one.
    void addPlants(std::span<const island::KeyWoods::Plant> plants) {
        using Kind = island::KeyWoods::Kind;
        constexpr float side = 96.f;
        const auto square = [](const island::KeyWoods::Plant& plant) {
            return std::pair{int(std::floor(plant.at.z / side)), int(std::floor(plant.at.x / side))};
        };
        std::vector<const island::KeyWoods::Plant*> order;
        order.reserve(plants.size());
        for (const auto& plant : plants) order.push_back(&plant);
        std::ranges::stable_sort(order, {}, [&](const auto* plant) { return square(*plant); });
        Random stagger{0x5a7d1u + std::uint32_t(m_homeKeys.props.size())};
        std::size_t first = m_homeKeys.props.size();
        glm::vec2 low(1e9f), high(-1e9f);
        const auto close = [&] {
            const auto end = m_homeKeys.props.size();
            if (end > first)
                m_homeKeys.woods.push_back({.5f * (low + high), .5f * glm::distance(low, high) + 6.f, first, end});
            first = end;
            low = glm::vec2(1e9f), high = glm::vec2(-1e9f);
        };
        for (std::size_t i = 0; i < order.size(); ++i) {
            const auto& plant = *order[i];
            if (i > 0 && square(*order[i - 1]) != square(plant)) close();
            auto pose = placed(
                {}, plant.size * (plant.kind == Kind::Tree ? island::KeyWoods::shape(plant.group) : glm::vec3(1)),
                plant.yaw);
            if (plant.slope != glm::vec2(0))
                pose = glm::mat4_cast(
                           glm::quat(island::up, glm::normalize(glm::vec3(-plant.slope.x, 1, -plant.slope.y)))) *
                       pose;
            pose = glm::translate(glm::mat4(1), plant.at) * pose;
            if (plant.kind == Kind::Grass || plant.kind == Kind::Daisies) {
                addStrandStand(pose, plant.size, plant.kind == Kind::Daisies, stagger);
                continue;
            }
            low = glm::min(low, glm::vec2(plant.at.x, plant.at.z));
            high = glm::max(high, glm::vec2(plant.at.x, plant.at.z));
            CayPlant grown{.at = plant.at, .group = plant.group, .model = plant.model, .pose = pose};
            grown.skyline = plant.skyline;
            grown.sight = plant.sight;
            grown.range = plant.range;
            grown.inner = plant.inner;
            if (plant.kind == Kind::Tree) {
                const auto& tree = m_islandGroves.families.at(plant.group)[plant.model];
                grown.habit = CayPlant::Habit::Tree;
                grown.at.y += .7f * plant.top;
                grown.sway = {plant.top, 0, 0, -.375f};
                grown.casterArm = tree.casterArm * plant.size * island::KeyWoods::shape(plant.group).x;
            } else if (plant.kind == Kind::Shrub) {
                grown.habit = CayPlant::Habit::Shrub;
                grown.sway = {1.32f * plant.size, 3.8f, .009f * plant.size, 0};
            } else {
                grown.habit = CayPlant::Habit::Oats;
                grown.sway = {plant.size * m_cayScrub[plant.model].oatHeight, 1.65f, .016f * plant.size, 0};
            }
            grown.shade = leafShade(grown.at);
            // The catalogue's fan palms are a blue green that stands out from a canopy of olive.
            if (plant.group == strategy::SpeciesGroup::Fan) grown.shade *= glm::vec3(1.02f, .89f, .66f);
            m_homeKeys.props.push_back(grown);
        }
        close();
    }

    struct DepthTile {
        std::vector<glm::vec2> samples;
        unsigned long long used = 0;
    };
    mutable std::map<Sector, DepthTile> m_depths;
    mutable unsigned long long m_query = 0;
    int channelCells = 320;
    static constexpr float channelStep = 8.f;
    struct Channel {
        float height, coral;
    };

    Channel channel(glm::vec2 p) const {
        const auto q = glm::vec2(p.x + .4f * p.y, p.y - .4f * p.x) / 115.f;
        const float depth = 4.7f + 9.5f * glm::smoothstep(.24f, .76f, fbm(q + glm::vec2(4.3f, 3.6f), 4));
        const auto warp = glm::vec2(valueNoise(p / 16.f), valueNoise(p / 19.f + 5.f)) - .5f;
        float coral = 0, shelf = 0;
        const auto bank = [&](const strategy::Cay& key) {
            const float r = glm::distance(p + 5.f * warp, key.centre) - key.radii.x;
            shelf = std::max(shelf, 1.f - glm::smoothstep(23.f, 59.f, r));
        };
        if (std::max(std::abs(p.x), std::abs(p.y)) < sectorSize) {
            for (const auto& reef : strategy::reefs)
                coral = std::max(coral, reef.cover(p + 13.f * warp));
            for (const auto& key : strategy::keys) bank(key);
        } else {
            const auto [x, z] = sectorAt(p);
            const int id = archipelago().islandAt(x, z);
            if (id >= 0) bank(archipelago().islands[id]);
        }
        // Even the tallest coral heads (1.24 m) have water above the keel.
        return {-glm::mix(depth, 2.95f + .6f * warp.x, std::max(coral, shelf)),
                coral * (.24f + .73f * valueNoise(p / 8.f))};
    }

    static Sector sectorAt(glm::vec2 p) {
        return {int(std::floor(p.x / float(sectorSize))), int(std::floor(p.y / float(sectorSize)))};
    }

    // Sample past the edges before grading. The 12-cell apron exceeds the
    // maximum relief divided by the grade, plus the final smoothing stencil.
    std::vector<glm::vec2> channelGrid(glm::vec2 origin, int n) const {
        const int pad = archipelago().half ? 12 : 0;
        const int side = n + 1 + 2 * pad;
        std::vector<float> depths(side * side);
        std::vector<glm::vec2> samples((n + 1) * (n + 1));
        for (int j = -pad; j <= n + pad; ++j)
            for (int i = -pad; i <= n + pad; ++i) {
                const auto [y, cover] = channel(origin + channelStep * glm::vec2(i, j));
                depths[(j + pad) * side + i + pad] = y;
                if (i >= 0 && j >= 0 && i <= n && j <= n)
                    samples[j * (n + 1) + i].y = cover;
            }
        strategy::grade(depths, glm::ivec2(side), glm::vec2(channelStep), .15f);
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i)
                samples[j * (n + 1) + i].x = depths[(j + pad) * side + i + pad];
        return samples;
    }

    // Physics can request a distant sector without creating render objects.
    const std::vector<glm::vec2>& sectorDepths(Sector id) const {
        auto [it, fresh] = m_depths.try_emplace(id);
        it->second.used = ++m_query;
        if (fresh) {
            it->second.samples = channelGrid(glm::vec2(id.first, id.second) * float(sectorSize), sectorCells);
            if (m_depths.size() > 32) {
                const auto oldest = std::min_element(m_depths.begin(), m_depths.end(),
                    [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
                m_depths.erase(oldest);
            }
        }
        return it->second.samples;
    }

    MeshData channelMesh(glm::vec2 origin, int n, const std::vector<glm::vec2>& grid) const {
        MeshData bed;
        bed.vertices.reserve(grid.size());
        bed.indices.reserve(6 * n * n);
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i) {
                const auto a = std::uint32_t(j * (n + 1) + i), b = a + n + 1;
                const auto p = origin + channelStep * glm::vec2(i, j);
                bed.vertices.push_back({{p.x, grid[a].x, p.y}, {0, 1, 0}, {}, {.82f, .74f, .51f, 1.f - grid[a].y}});
                if (i != n && j != n) bed.indices.insert(bed.indices.end(), {a, b, a + 1, b, b + 1, a + 1});
            }
        return bed;
    }

    Channel channelAt(glm::vec2 p) const {
        auto cell = p / channelStep + float(channelCells / 2);
        int n = channelCells;
        const auto* grid = &m_channel;
        if (cell.x < 0 || cell.y < 0 || cell.x >= n || cell.y >= n) {
            if (!archipelago().half) return channel(p);
            const auto id = sectorAt(p);
            cell = (p - glm::vec2(id.first, id.second) * float(sectorSize)) / channelStep;
            n = sectorCells;
            grid = &sectorDepths(id);
        }
        const int x = std::clamp(int(cell.x), 0, n - 1), y = std::clamp(int(cell.y), 0, n - 1);
        const auto f = cell - glm::vec2(x, y);
        const int i = y * (n + 1) + x, j = i + n + 1;
        const auto& g = *grid;
        const auto v = f.x + f.y <= 1 ? g[i] * (1 - f.x - f.y) + g[i + 1] * f.x + g[j] * f.y
                                     : g[j + 1] * (f.x + f.y - 1) + g[j] * (1 - f.x) + g[i + 1] * (1 - f.y);
        return {v.x, v.y};
    }

    const strategy::Shelf& bankAt(int i, bool seat = true) const {
        auto& shelf = m_shelves[i];
        if (shelf.height.empty()) shelf.shapeDepths(archipelago().islands[i], valueNoise);
        if (seat) shelf.seat([this](glm::vec2 p) { return channelAt(p); });
        return shelf;
    }

    float openSeaFloor(glm::vec2 p) const {
        if (m_survey) return m_survey->ground(p);
        float bed = channelAt(p).height;
        if (std::max(std::abs(p.x), std::abs(p.y)) < sectorSize) {
            for (std::size_t i = 0; i < strategy::keys.size(); ++i)
                bed = std::max(bed, m_shelves[i].at(p));
        } else {
            const auto [x, z] = sectorAt(p);
            const int id = archipelago().islandAt(x, z);
            if (id >= 0) bed = std::max(bed, bankAt(id).at(p));
        }
        return bed;
    }

    // The highest possible channel sample is -2.65 m, even on a reef.
    // For ordinary drafts only island shelves can block a crossing.
    void surveyPatch(glm::vec2 origin, int step, int side, float cutoff, std::vector<float>& d) const {
        const auto mark = [&](int x, int z) {
            if (d.empty()) d.assign(side * side, -200.f);
            d[z * side + x] = 0;
        };
        const auto point = [&](int x, int z) { return origin + glm::vec2(x, z) * float(step); };
        if (cutoff <= -2.65f) {
            for (int z = 0; z < side; ++z)
                for (int x = 0; x < side; ++x)
                    if (openSeaFloor(point(x, z)) >= cutoff) mark(x, z);
            return;
        }
        const auto visit = [&](int i) {
            const auto& key = archipelago().islands[i];
            const float size = glm::length(glm::vec2(1.6f, 1.8f) * key.radii + 30.f);
            const auto lo = glm::max(glm::ivec2(0), glm::ivec2(glm::floor((key.centre - size - origin) / float(step))));
            const auto hi = glm::min(glm::ivec2(side - 1), glm::ivec2(glm::ceil((key.centre + size - origin) / float(step))));
            if (lo.x > hi.x || lo.y > hi.y) return;
            const auto& bank = bankAt(i, false);
            for (int z = lo.y; z <= hi.y; ++z)
                for (int x = lo.x; x <= hi.x; ++x)
                    if (bank.at(point(x, z)) >= cutoff) mark(x, z);
        };
        for (int i = 0; i < int(strategy::keys.size()); ++i) visit(i);
        const auto [x0, z0] = sectorAt(origin);
        const auto [x1, z1] = sectorAt(point(side - 1, side - 1));
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x)
                if (const int i = archipelago().islandAt(x, z); i >= 0) visit(i);
    }

    // Keep the library's positions, leaf UVs and vertex pigment. Select its
    // authored levels instead of simplifying the tiny leaves again at runtime.
    Result<void> loadCayScrub(Scene& scene, assets::ModelMaterial& foliage, assets::ModelMaterial& grass) {
        m_cayScrub = {};
        const auto load = [&](const std::string& path, MeshId& leaves, MeshId* twigs = nullptr,
                              float* bladeHeight = nullptr) -> Result<void> {
            auto bytes = fs::readAsset("vegetation/" + path + ".qmodel");
            if (!bytes) return Error{bytes.error()};
            auto model = assets::readModel(*bytes);
            if (!model) return Error{model.error()};
            for (const auto& mesh : model->meshes) {
                const auto& material = model->materials[mesh.material];
                const bool wood = material.name == "Shrub twigs";
                if (wood && !twigs) continue;
                if (!wood && twigs) foliage = material;
                if (bladeHeight) {
                    grass = material;
                    *bladeHeight = mesh.boundsMax.y;
                }
                std::vector<Vertex> vertices;
                vertices.reserve(mesh.vertices.size());
                for (const auto& v : mesh.vertices)
                    vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
                const auto& lod = mesh.lods.front();
                auto id = scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), path});
                if (!id) return Error{id.error()};
                if (wood) *twigs = *id;
                else leaves = *id;
            }
            if (!leaves || (twigs && !*twigs)) return Error{"Missing vegetation part in " + path};
            return {};
        };
        for (std::size_t i = 0; i < m_cayScrub.size(); ++i) {
            auto& bush = m_cayScrub[i];
            const auto n = std::to_string(i + 1);
            const auto name = "coastal-shrub-" + n;
            if (auto r = load(name + "-lod0", bush.shrub.crown, &bush.shrub.stem); !r) return r;
            if (auto r = load(name + "-lod3", bush.sparse); !r) return r;
            const auto oats = "sea-oats-" + n;
            if (auto r = load(oats + "-lod0", bush.oats, nullptr, &bush.oatHeight); !r) return r;
            if (auto r = load(oats + "-lod3", bush.distantOats); !r) return r;
        }
        return {};
    }

    struct Flotsam {
        InstanceId id;
        glm::mat4 pose;
    };
    std::vector<Flotsam> m_flotsam;

    struct StrandLevel {
        MeshId mesh;
        MaterialId material;
        std::size_t map; // Index in m_groveMaps for the two cutout levels.
    };
    struct StrandStand {
        glm::mat4 pose;
        glm::vec4 sway;
        std::array<float, 4> limits;
        bool flowers;
        int level = 4; // Outside the visible range.
        InstanceId id{};
        InstanceId blend{};
        float alpha = 1.f;
    };
    std::array<std::array<StrandLevel, 4>, 2> m_strandLevels{};
    std::vector<StrandStand> m_strandStands;
    // Neighbouring stands, so that a far shore costs one test.
    struct StandPatch {
        glm::vec2 centre;
        std::size_t first, end;
        bool awake = false;
    };
    std::vector<StandPatch> m_standPatches;
    static constexpr float kStandPatch = 24.f;

    void gatherStands() {
        const auto square = [](const StrandStand& stand) {
            return glm::ivec2(glm::floor(glm::vec2(stand.pose[3].x, stand.pose[3].z) / kStandPatch));
        };
        std::ranges::stable_sort(m_strandStands, [&](const auto& a, const auto& b) {
            const auto p = square(a), q = square(b);
            return p.x != q.x ? p.x < q.x : p.y < q.y;
        });
        m_standPatches.clear();
        for (std::size_t i = 0; i < m_strandStands.size(); ++i) {
            const auto at = square(m_strandStands[i]);
            if (!i || at != square(m_strandStands[i - 1]))
                m_standPatches.push_back({(glm::vec2(at) + .5f) * kStandPatch, i, i});
            m_standPatches.back().end = i + 1;
        }
    }

    void updateStands() {
        // Use the two complementary masks already used by the canopies.
        // At most two authored levels share a stand, with one shadow caster.
        const auto eye = camera.eye();
        const bool fade = m_spitWeather.stage >= 3;
        for (auto& patch : m_standPatches) {
            const float away = glm::distance(glm::vec2(eye.x, eye.z), patch.centre) - .7072f * kStandPatch;
            if (away > 127.f && !patch.awake) continue;
            const auto stands = std::span(m_strandStands).subspan(patch.first, patch.end - patch.first);
            updateStands(stands, eye, fade);
            patch.awake = std::ranges::any_of(stands, [](const auto& stand) { return stand.level < 4; });
        }
    }

    void updateStands(std::span<StrandStand> stands, glm::vec3 eye, bool fade) {
        for (auto& stand : stands) {
            const auto delta = eye - glm::vec3(stand.pose[3]);
            const float distance2 = m_spitGroundCover ? glm::dot(delta, delta) : 1e12f;
            if (stand.level == 4 && distance2 >= stand.limits.back() * stand.limits.back()) continue;
            const float distance = std::sqrt(distance2);
            int level = 0;
            float fraction = 0.f;
            if (fade) {
                // The blades thin to subpixel widths before the flower heads.
                // Keep the reach of the final coverage atlas unchanged.
                static constexpr std::array grassScale{.70f, .62f, .76f, 1.f};
                static constexpr std::array flowerScale{.74f, .65f, .76f, 1.f};
                const auto& scale = stand.flowers ? flowerScale : grassScale;
                for (; level < 4; ++level) {
                    const float limit = stand.limits[level] * scale[level];
                    if (distance >= limit) continue;
                    fraction = glm::smoothstep(limit * (level == 3 ? .85f : .91f), limit, distance);
                    break;
                }
            } else {
                level = stand.level;
                while (level < 4 && distance > stand.limits[level] * 1.05f) ++level;
                while (level > 0 && distance < stand.limits[level - 1] * .95f) --level;
            }
            const auto& levels = m_strandLevels[stand.flowers];
            const bool pair = fraction > 0.f && level < 3;
            const auto ready = [&](int i) { return i < 2 || i == 4 || m_groveMaps[levels[i].map].ready(); };
            if (!ready(level) || (pair && !ready(level + 1))) continue;
            // Instance alpha stores coverage of even levels. One side
            // discards exactly the pixels the other side keeps.
            const float alpha = fraction == 0.f ? 1.f :
                1.f + glm::clamp((level & 1) ? fraction : 1.f - fraction, .0001f, .9999f);
            if (level == stand.level && alpha == stand.alpha && pair == bool(stand.blend)) continue;
            const glm::vec4 tint(1, 1, 1, alpha);
            auto update = [&](InstanceId& id, int part, bool shadow) {
                if (id && (level != stand.level || part == 4)) {
                    m_scene->removeInstance(id);
                    id = {};
                }
                if (part == 4) return;
                if (id) m_scene->setInstanceColor(id, tint, stand.sway);
                else id = m_scene->addInstance({.mesh = levels[part].mesh, .material = levels[part].material,
                    .transform = stand.pose, .color = tint, .custom = stand.sway, .castsShadows = shadow});
            };
            update(stand.id, level, level < 3);
            update(stand.blend, pair ? level + 1 : 4, false);
            stand.level = level;
            stand.alpha = alpha;
        }
    }

    void updateStrandCover() {
        const auto eye = camera.eye();
        for (auto& stand : m_strandStands) {
            const float distance = glm::distance(eye, glm::vec3(stand.pose[3]));
            if (stand.level == 4 && distance >= stand.limits.back()) continue;
            // Stagger whole stands. A small dead band keeps wave motion from
            // flipping the same tuft back and forth at a boundary.
            int level = stand.level;
            while (level < 4 && distance > stand.limits[level] * 1.05f) ++level;
            while (level > 0 && distance < stand.limits[level - 1] * .95f) --level;
            if (level == stand.level) continue;
            const auto& levels = m_strandLevels[stand.flowers];
            if (level >= 2 && level < 4 && !m_groveMaps[levels[level].map].ready()) continue;
            // One mesh and one shadow per stand, with no overlapping LODs.
            if (stand.id) m_scene->removeInstance(stand.id);
            stand.id = {};
            stand.level = level;
            if (level < 4) {
                const auto& part = levels[level];
                stand.id = m_scene->addInstance({.mesh = part.mesh, .material = part.material,
                    .transform = stand.pose, .custom = stand.sway, .castsShadows = level < 3});
            }
        }
    }

    // A part of the light station. sand.hlsl tells their finishes apart by the code.
    static Result<void> raisePart(Context& c, Scene& s, const MeshData& part, float code, std::string_view name,
                                  glm::vec3 base, InstanceId* out = nullptr) {
        const auto id = addMesh(s, part);
        if (!id) return Error{id.error()};
        const bool clear = code == 5 || code == 7;
        const auto material = s.addMaterial({.surface = c.sand,
                                             .blend = clear ? BlendMode::AlphaBlend : BlendMode::Opaque,
                                             .shadows = clear ? ShadowMode::None : ShadowMode::Auto,
                                             .params = {glm::vec4(0), glm::vec4(code, 0, 0, 0)},
                                             .name = name,
                                             // The lit air ends softly where the beam meets the land.
                                             .softness = code == 7 ? 4.f : 0.f});
        const auto instance = s.addInstance({.mesh = *id,
                                             .material = material,
                                             .transform = placed(base),
                                             .custom = glm::vec4(base, 0),
                                             .castsShadows = !clear});
        if (out) *out = instance;
        return {};
    }
    // The tower at m_lightBase.
    Result<void> raiseLight(Context& c, Scene& s) {
        const LightStation station;
        if (auto r = raisePart(c, s, station.wall, 3, "light tower", m_lightBase); !r) return r;
        if (auto r = raisePart(c, s, station.fittings, 4, "gallery", m_lightBase); !r) return r;
        if (auto r = raisePart(c, s, station.glass, 5, "lantern panes", m_lightBase); !r) return r;
        if (auto r = raisePart(c, s, station.lens, 6, "Fresnel optic", m_lightBase, &m_lens); !r) return r;
        return raisePart(c, s, station.shaft, 7, "lit air", m_lightBase, &m_beam);
    }

    Result<void> loadStrandPlants(Context& c, Scene& s, strategy::Groves::Part* driftwood) {
        for (const std::string key : {"strand-branch", "strand-grass", "strand-daisies"}) {
            const bool plant = key != "strand-branch";
            if (!plant && !driftwood) continue;
            for (int level = 0; level < (plant ? 4 : 1); ++level) {
                auto model = strategy::strandModel(key, level);
                if (!model) return Error{model.error()};
                if (model->meshes.size() != 1) return Error{"Expected one mesh for " + key};
                const auto& mesh = model->meshes.front();
                const auto& mat = model->materials[mesh.material];
                std::vector<Vertex> vertices;
                vertices.reserve(mesh.vertices.size());
                for (const auto& v : mesh.vertices)
                    vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
                const auto& lod = mesh.lods.front();
                auto id = s.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), key});
                if (!id) return Error{id.error()};
                if (!plant) {
                    *driftwood = {*id, s.addMaterial({.roughness = mat.roughness, .doubleSided = true, .name = key})};
                    continue;
                }
                const bool cutout = level >= 2;
                const auto map = m_groveMaps.size();
                TextureId texture{};
                if (cutout) {
                    if (mat.baseColorTexture.empty() || mat.alphaMode != assets::AlphaMode::Mask)
                        return Error{"Missing Saltwind cutout for " + key};
                    m_groveMaps.push_back(m_scans->loadTexture(mat.baseColorTexture));
                    texture = m_groveMaps.back()->texture();
                }
                const float cover = openSea() ? 0.f : level % 2 == 0 ? -1.f : 1.f;
                const auto finish = s.addMaterial({
                    .surface = c.plants, .baseColor = mat.baseColor, .roughness = mat.roughness,
                    .alphaCutoff = cutout ? mat.alphaCutoff : 0.f, .doubleSided = true, .textures = {texture},
                    .params = {glm::vec4(.25f, 0, 0, 0), {}, {}, glm::vec4(cover, cutout ? 2.f : 1.f, 0, 0)},
                    .name = key});
                m_strandLevels[key == "strand-daisies"][level] = {*id, finish, map};
            }
        }
        return {};
    }

    void addStrandStand(const glm::mat4& pose, float size, bool flowers, Random& stagger) {
        const float jitter = stagger.uniform(.90f, 1.10f);
        const float reach = flowers ? stagger.uniform(85.f, 115.f) : stagger.uniform(65.f, 96.f);
        const std::array limits{(flowers ? 9.f : 6.f) * jitter, (flowers ? 18.f : 12.f) * jitter,
                                (flowers ? 39.f : 29.f) * jitter, reach};
        m_strandStands.push_back({pose, {.32f * size, 1.65f, .009f * size, 1}, limits, flowers});
    }

    // The meadow of the eastern spit and its dune. Woods stand behind it.
    static bool duneMeadow(glm::vec2 p) { return p.x > 101.f && p.y < -58.f; }
    void plantDunes(const island::Waterfront& town, const island::Bluff& bluff, const island::KeyWoods& woods) {
        using glm::vec2;
        using glm::vec3;
        Random seeds{0x5bad9b7cu};
        // Stay on the fine beach grid and leave paths and the wet swash clear.
        const auto stand = [&](vec2 p, bool flowers, float size) {
            const float h = strandHeight(p);
            if (h < .61f || h > 4.8f || island::town(p) || bluff.topAt(p) > h || !duneMeadow(p) || woods.shade(p) > .5f)
                return false;
            if (std::ranges::any_of(town.beachPaths, [p](vec2 q) { return glm::distance(p, q) < 2.5f; }))
                return false;
            const float span = size * (flowers ? .41f : .89f);
            const auto grade = [&](vec2 step) { return (strandHeight(p + step) - strandHeight(p - step)) / (2 * span); };
            const vec3 normal(-grade({span, 0}), 1, -grade({0, span}));
            if (glm::dot(normal, normal) > 1.24f) return false;
            const auto slope = glm::mat4_cast(glm::quat(island::up, glm::normalize(normal)));
            const auto base = glm::translate(glm::mat4(1), vec3(p.x, h - .028f, p.y));
            addStrandStand(base * slope * placed({}, vec3(size), seeds.uniform(0, 6.28f)), size, flowers, seeds);
            return true;
        };
        for (float z = -134; z < -13; z += 1.33f) {
            for (float x = 102; x < 172; x += 1.43f) {
                const vec2 p(x + seeds.uniform(-.57f, .57f), z + seeds.uniform(-.58f, .58f));
                const float h = groundAt(p).height;
                if (h < .52f || h > 5.f) continue;
                const float drift = fbm(p / vec2(5.3f, 9.7f), 3);
                if (drift + .35f * glm::smoothstep(.65f, 1.65f, h) < seeds.uniform(.34f, .75f)) continue;
                if (!stand(p, false, seeds.uniform(.91f, 1.21f))) continue;
                if (drift < .49f || seeds.uniform() > .34f) continue;
                const int count = 2 + int(seeds.next() % 4);
                for (int k = 0; k < count; ++k) {
                    const vec2 offset(seeds.uniform(-.68f, .68f), seeds.uniform(-1.06f, 1.06f));
                    stand(p + offset, true, seeds.uniform(.82f, 1.22f));
                }
            }
        }
    }

    Result<void> buildStrand(Context& c, Scene& s) {
        const auto centre = strategy::keys[strategy::strandIndex].centre;
        const auto base = glm::vec3(centre.x, -16, centre.y);
        auto& shelf = m_shelves[strategy::strandIndex];
        auto land = strategy::strandModel("strand-key", 0);
        if (!land) return Error{land.error()};
        for (const auto& mesh : land->meshes) {
            const auto& mat = land->materials[mesh.material];
            MeshData part;
            part.vertices.reserve(mesh.vertices.size());
            for (const auto& v : mesh.vertices)
                part.vertices.push_back({base + v.position, v.normal, v.uv, v.color, v.tangent});
            const auto& level = mesh.lods.front();
            const auto start = mesh.indices.begin() + level.firstIndex;
            part.indices.assign(start, start + level.indexCount);
            if (mat.name == "Strand sand") {
                if (auto r = strategy::strandShelf(shelf, part); !r) return r;
                if (auto r = uploadBed(s, m_homeKeys, part, m_beachSand); !r) return r;
            } else {
                auto id = addMesh(s, part);
                if (!id) return Error{id.error()};
                auto finish = s.addMaterial({.roughness = mat.roughness, .doubleSided = true, .name = mat.name});
                s.addInstance({.mesh = *id, .material = finish});
            }
        }
        if (!shelf.seated) return Error{"Missing Strand Key bed"};

        strategy::Groves::Part driftwood{};
        if (auto r = loadStrandPlants(c, s, &driftwood); !r) return r;
        auto file = fs::readAssetText("strand/placement.txt");
        if (!file) return Error{file.error()};
        std::istringstream plan(*file);
        std::string key;
        glm::vec3 at;
        float size, yaw, dx, dz;
        Random stagger{176203u};
        while (plan >> key) {
            if (!(plan >> at.x >> at.y >> at.z >> size >> yaw >> dx >> dz)) return Error{"Incomplete Strand Key placement"};
            at += glm::vec3(centre.x, 0, centre.y);
            auto pose = placed(at, glm::vec3(size), yaw);
            if (dx != 0 || dz != 0) {
                const auto slope = glm::quat(glm::vec3(0, 1, 0), glm::normalize(glm::vec3(-dx, 1, -dz)));
                pose = glm::translate(glm::mat4(1), at) * glm::mat4_cast(slope) * placed({}, glm::vec3(size), yaw);
            }
            const auto place = [&](MeshId mesh, MaterialId material) {
                return s.addInstance({.mesh = mesh, .material = material, .transform = pose, .visible = false});
            };
            if (key == "strand-branch") {
                m_flotsam.push_back({place(driftwood.mesh, driftwood.material), pose});
            } else if (key == "strand-grass" || key == "strand-daisies") {
                addStrandStand(pose, size, key == "strand-daisies", stagger);
            } else if (key.starts_with("coastal-shrub-")) {
                const auto& bush = m_cayScrub.at(key.back() - '1');
                m_homeKeys.props.push_back({{{}, place(bush.sparse, m_sparseShoots)},
                    {place(bush.shrub.stem, m_twigs), place(bush.shrub.crown, m_shoots)}, at,
                    {1.32f * size, 3.8f, .009f * size, 0}});
            } else {
                using enum strategy::SpeciesGroup;
                const auto group = key.starts_with("coconut-palm-") ? Coconut : Broadleaf;
                const auto& family = m_islandGroves.families.at(group);
                auto tree = std::ranges::find(family, key, &strategy::Groves::Tree::name);
                if (tree == family.end()) return Error{"Missing Strand Key tree " + key};
                const auto parts = [&](const strategy::Groves::Level& level) {
                    return TreeParts{place(level.stem.mesh, level.stem.material), place(level.crown.mesh, level.crown.material)};
                };
                const auto h = size * tree->height;
                m_homeKeys.props.push_back({parts(tree->distant), parts(tree->close), at + glm::vec3(0, .7f*h, 0),
                    {h, 0, 0, -.375f}, 0, 0, group, unsigned(tree - family.begin()), tree->casterArm * size, pose});
            }
        }
        return {};
    }

    // A potted hibiscus has every petal modelled and only one level. Beyond its reach it is a few pixels tall.
    struct BalconyBush {
        InstanceId id;
        glm::vec3 at;
        float reach;
        bool shown = true;
    };
    std::vector<BalconyBush> m_balconies;

    void updateBalconies() {
        const auto eye = camera.eye();
        const float zoom = std::tan(.5f * glm::radians(50.f)) / std::tan(.5f * camera.fovY);
        for (auto& bush : m_balconies) {
            const float limit = bush.reach * zoom * (bush.shown ? 1.06f : 1.f);
            const bool show = glm::distance(eye, bush.at) < limit;
            if (show == bush.shown) continue;
            bush.shown = show;
            m_scene->setVisible(bush.id, show);
        }
    }

    void updateFlotsam() {
        for (const auto& item : m_flotsam) {
            auto pose = item.pose;
            const auto p = glm::vec2(pose[3].x, pose[3].z);
            const bool close = glm::distance(camera.eye(), glm::vec3(pose[3])) < 100;
            m_scene->setVisible(item.id, close);
            if (!close) continue;
            const auto axis = glm::vec2(pose[0].x, pose[0].z);
            const auto a = waterAt(p - .46f * axis), b = waterAt(p + .46f * axis);
            pose[3].y += m_desc.level + .5f * (a + b);
            const auto tilt = std::atan2(b - a, .92f * glm::length(axis));
            m_scene->setTransform(item.id, glm::rotate(pose, tilt, glm::vec3(0, 0, 1)));
        }
    }

    // Sea grape and sea oats with their materials.
    Result<void> loadUndergrowth(const Context& c, Scene& s) {
        const auto scan = [&](const char* path) {
            m_maps.push_back(m_scans->loadTexture(path));
            return m_maps.back()->texture();
        };
        assets::ModelMaterial foliage, grass;
        if (auto r = loadCayScrub(s, foliage, grass); !r) return r;
        // The three library shrubs share one pair of leaf maps.
        const auto pigment = scan(foliage.baseColorTexture.c_str());
        const auto relief = scan(foliage.normalTexture.c_str());
        const auto shoots = [&](float level) {
            return s.addMaterial({.surface = c.plants,
                                  .roughness = foliage.roughness,
                                  .doubleSided = true,
                                  .textures = {pigment, TextureId{}, relief},
                                  .params = {glm::vec4(.48f, 0, 0, 0), {}, {}, glm::vec4(level, 0, 0, 0)},
                                  .name = "coastal shrub leaves"});
        };
        m_shoots = shoots(-1);
        m_sparseShoots = shoots(1);
        m_twigs = s.addMaterial({.surface = c.plants,
                                 .roughness = .87f,
                                 .doubleSided = true,
                                 .params = {glm::vec4(0), {}, {}, glm::vec4(-1, 0, 0, 0)},
                                 .name = "coastal shrub twigs"});
        const auto blades = scan(grass.baseColorTexture.c_str());
        const auto folds = scan(grass.normalTexture.c_str());
        const auto oats = [&](float level) {
            return s.addMaterial({.surface = c.plants,
                                  .baseColor = grass.baseColor,
                                  .roughness = grass.roughness,
                                  .doubleSided = grass.doubleSided,
                                  .textures = {blades, TextureId{}, folds},
                                  .params = {glm::vec4(.52f, 0, 0, 0), {}, {}, glm::vec4(level, 0, 0, 0)},
                                  .name = "cay sea oats"});
        };
        m_oats = oats(-1);
        m_distantOats = oats(1);
        return {};
    }

    Result<void> loadKeyMaterials(Context& c, Scene& s, TextureId aggregate) {
        const auto turf = island::sward(s);
        Slices::breathe();
        if (!turf) return Error{turf.error()};
        m_mobileTrees = c.app.mobile();
        if (auto r = loadGroves(s, c.canopy); !r) return r;
        Slices::breathe();
        if (auto r = loadUndergrowth(c, s); !r) return r;
        m_beachSand = s.addMaterial({.surface = c.cay ? c.cay : c.shore,
                                     .roughness = .93f,
                                     .textures = {TextureId{}, *turf, aggregate},
                                     .params = {glm::vec4(0), glm::vec4(0), glm::vec4(m_spit ? 1.f : 0.f, 0, 1, 1)},
                                     .name = "cay beaches"});
        m_limestone = s.addMaterial({.surface = c.cay, .roughness = .9f,
                                     .params = {glm::vec4(0), glm::vec4(0), glm::vec4(0, 0, 3, 1)}, .name = "limestone"});
        return {};
    }

    Result<void> buildStrategyKeys(Context& c, Scene& s, TextureId aggregate) {
        if (auto r = loadKeyMaterials(c, s, aggregate); !r) return r;
        Slices::breathe();
        // Preserve the original home grove coordinates independently of the nursery.
        if (auto r = buildStrand(c, s); !r) return r;
        Slices::breathe();
        return buildKeys(s, m_homeKeys, 0, strategy::strandIndex, Random{3966421477u});
    }

    Result<void> uploadBed(Scene& s, SectorMesh& out, const MeshData& data, MaterialId material) {
        const auto mesh = addMesh(s, data);
        if (!mesh) return Error{mesh.error()};
        out.meshes.push_back(*mesh);
        out.bed.push_back(s.addInstance({.mesh = *mesh, .material = material, .waterBed = m_shores}));
        return {};
    }

    // Colonies spread from the shelter of the grove onto the higher sand.
    // Use a private random stream so grass never moves the canopy or the next island.
    void duneGrass(Scene& scene, SectorMesh& tile, const strategy::Shelf& bank, glm::vec2 root, unsigned seed) {
        Random rng{seed};
        const float heading = rng.uniform(0, glm::two_pi<float>());
        const glm::vec2 along(std::cos(heading), std::sin(heading)), across(-along.y, along.x);
        const auto centre = root + along * rng.uniform(.38f, 1.65f);
        const int count = 9 + int(rng.next() % 8);
        for (int j = 0; j < count; ++j) {
            const float u = rng.uniform(-1.f, 1.f);
            const auto p = centre + across * (1.55f * u) + along * (rng.uniform(-.74f, .74f) + .58f * u * u);
            const float h = bank.at(p);
            if (h < .16f) continue;
            const float cover = strategy::Shelf::grassCover(p, h, valueNoise);
            if (cover < rng.uniform(-.05f, .68f)) continue;
            const auto& model = m_cayScrub[rng.next() % m_cayScrub.size()];
            const float width = rng.uniform(.55f, .96f) * (.74f + .26f * cover);
            const float size = width * rng.uniform(.66f, .96f) * (.62f + .38f * cover);
            const auto pose = placed({p.x, h - .025f, p.y}, {width, size, width}, rng.uniform(0, glm::two_pi<float>()));
            const auto part = [&](MeshId mesh, MaterialId material) {
                return scene.addInstance({.mesh = mesh, .material = material, .transform = pose, .visible = false});
            };
            tile.props.push_back({{{}, part(model.distantOats, m_distantOats)}, {{}, part(model.oats, m_oats)},
                                  {p.x, h, p.y}, {size * model.oatHeight, 1.65f, .016f * size, 0}});
        }
    }

    Result<void> buildKeys(Scene& s, SectorMesh& out, std::size_t first, std::size_t end, Random rng) {
        MeshData beaches, rocks;
        for (std::size_t i = first; i < end; ++i) {
            const auto& def = archipelago().islands[i];
            const auto& bank = bankAt(int(i));
            MeshData shelf;
            bank.shape(shelf, valueNoise);
            const auto& key = bank.key;
            if (def.limestone) {
                Random stone{4751u};
                const auto head = glm::vec2(def.ridge.front());
                const auto out = glm::normalize((head - glm::vec2(def.ridge[1])) * key.radii);
                const float radius = def.ridge.front().z * key.radii.y;
                for (int j = 0; j < 10; ++j) {
                    const auto q = head + (out * stone.uniform(.8f, 1.22f) + glm::vec2(-out.y, out.x) *
                                           stone.uniform(-.48f, .48f)) * radius / key.radii;
                    const auto p = key.world(q);
                    const float y = island::Key::ground(shelf, 0, q);
                    if (y < -.35f || y > .48f) continue;
                    const float r = stone.uniform(.3f, 1.08f);
                    append(rocks, rockMesh(stone.uniform(0, 12), 8),
                           placed({p.x, y - .18f, p.y}, {r, .73f * r, .88f * r}, stone.uniform(0, 6.28f)),
                           {.48f, .41f, .33f});
                }
            }
            const auto habitat = strategy::habitat(def, i);
            strategy::GroveLayout layout;
            std::vector<glm::vec2> roots;
            const int stands = 2 + int(key.radii.x * key.radii.y / 115.f);
            for (int j = 0; j < stands; ++j) {
                // Cluster the grove on the broad shoulders, leaving the low hook bare.
                const float t = (j + rng.uniform(.2f, .8f)) * 3.f / stands;
                const auto centre = glm::vec2(glm::mix(def.ridge[int(t)], def.ridge[int(t) + 1], glm::fract(t)));
                // Leave the lagoon's taper low. Keep the same root samples
                // and random stream for the understory and tidal edge.
                const bool clearing = habitat == strategy::Habitat::Lagoon && t > 2.3f;
                for (int k = 0; k < 13; ++k) {
                    const bool palm = k < 4;
                    const float a = k * 2.4f + rng.uniform(-.4f, .4f);
                    const float radius = rng.uniform(.45f, std::min(6.f, key.radii.y * .52f));
                    const auto q = centre + glm::vec2(std::cos(a), std::sin(a)) * radius / key.radii;
                    const auto p = key.world(q);
                    const float h = island::Key::ground(shelf, 0, q);
                    if (h < (palm ? .34f : .24f)) continue;
                    if (std::any_of(roots.begin(), roots.end(), [&](auto root) {
                            return glm::distance(p, root) < (palm ? 2.8f : .95f);
                        })) continue;
                    roots.push_back(p);
                    const auto variant = rng.next();
                    duneGrass(s, out, bank, p, variant);
                    const bool tall = palm && !clearing;
                    const float scale = tall ? rng.uniform(.58f, 1.05f) : rng.uniform(.72f, 1.38f);
                    const float yaw = rng.uniform(0, 6.28f);
                    const float growth = rng.uniform();
                    if (!tall) {
                        const auto& scrub = m_cayScrub[variant % m_cayScrub.size()];
                        const float height = scale * (.73f + .29f * growth);
                        const auto shrub = placed({p.x, h - .16f * height, p.y}, {scale, height, scale}, yaw);
                        const auto part = [&](MeshId mesh, MaterialId material) {
                            return s.addInstance({.mesh = mesh, .material = material, .transform = shrub, .visible = false});
                        };
                        out.props.push_back({{{}, part(scrub.sparse, m_sparseShoots)},
                                             {part(scrub.shrub.stem, m_twigs), part(scrub.shrub.crown, m_shoots)},
                                             {p.x, h, p.y}, {height * 1.32f, 3.8f, .009f * height, 0}});
                        island::crownShade(shelf, 0, q, p, .93f * scale);
                        continue;
                    }
                    // Give the landing beach a single fan among the coconuts.
                    const auto group = i == 0 && roots.size() == 1 ? strategy::SpeciesGroup::Fan
                                                                   : strategy::canopy(habitat, h, growth);
                    const float size = scale * layout.canopyScale(habitat, group, p, h);
                    const bool broad = group == strategy::SpeciesGroup::Broadleaf;
                    placeGroveTree(s, out, layout, group, variant, p, h, size, yaw);
                    island::crownShade(shelf, 0, q, p, (broad ? 3.9f : 3.f) * size);
                }
            }
            // Carry clumps out onto open banks without shifting the tree or tidal seeds.
            Random dunes{unsigned(8713 + int(def.centre.x) * 317 + int(def.centre.y) * 181)};
            for (float x = -key.radii.x; x < key.radii.x; x += 3.f) {
                for (float z = -key.radii.y; z < key.radii.y; z += 3.f) {
                    const auto p = key.world(glm::vec2(x + dunes.uniform(0, 3), z + dunes.uniform(0, 3)) / key.radii);
                    const float h = bank.at(p);
                    if (h < .22f || h > .9f) continue;
                    if (std::any_of(roots.begin(), roots.end(), [&](auto r) { return glm::distance(p, r) < 1.65f; }))
                        continue;
                    duneGrass(s, out, bank, p, dunes.next());
                }
            }
            if (habitat == strategy::Habitat::Lagoon) {
                // Follow one side of the ridge out to the high-water line.
                // Keep the opposite beach and the sand spit free of roots.
                Random tide{unsigned(29017 + int(def.centre.x) * 317 + int(def.centre.y) * 181)};
                const float side = tide.uniform() < .5f ? -1.f : 1.f;
                const auto blocked = [&](glm::vec2 p) {
                    return std::any_of(roots.begin(), roots.end(), [&](auto root) {
                        return glm::distance(p, root) < 1.8f;
                    });
                };
                bool planted = false;
                for (int n = 0; n < 12 && !planted; ++n) {
                    const float t = tide.uniform(.58f, 2.42f);
                    const auto a = glm::vec2(def.ridge[int(t)]), b = glm::vec2(def.ridge[int(t) + 1]);
                    const auto d = glm::normalize((b - a) * key.radii);
                    const auto step = side * glm::vec2(-d.y, d.x) / key.radii;
                    const auto start = glm::mix(a, b, glm::fract(t));
                    const float target = tide.uniform(-.13f, .04f);
                    for (float r = 0; r < key.radii.y * 1.3f; r += .35f) {
                        const auto q = start + step * r;
                        if (std::abs(q.x) >= 1.59f || std::abs(q.y) >= 1.79f) break;
                        const float ground = island::Key::ground(shelf, 0, q);
                        if (ground > target) continue;
                        planted = mangrovePatch(s, out, shelf, 0, key, q, tide, blocked) > 0;
                        break;
                    }
                }
            }
            bank.build(beaches, shelf, def, valueNoise, [this](glm::vec2 p) { return channelAt(p); });
        }
        if (auto result = uploadBed(s, out, beaches, m_beachSand); !result) return result;
        if (!rocks.indices.empty()) return uploadBed(s, out, rocks, m_limestone);
        return {};
    }

    void releaseSector(SectorMesh& tile) {
        for (const auto& plant : tile.props) {
            for (auto parts : {plant.reduced, plant.full, plant.foreground}) {
                if (parts.stem) m_scene->removeInstance(parts.stem);
                if (parts.leaves) m_scene->removeInstance(parts.leaves);
            }
        }
        for (auto id : tile.bed) m_scene->removeInstance(id);
        for (auto id : tile.meshes) m_scene->removeMesh(id);
    }

    Result<void> loadSector(Sector id, SectorMesh& tile) {
        const auto [x, z] = id;
        const auto bed = channelMesh(glm::vec2(x, z) * float(sectorSize), sectorCells, sectorDepths(id));
        if (auto r = uploadBed(*m_scene, tile, bed, m_channels); !r) return r;
        const int i = archipelago().islandAt(x, z);
        if (i < 0) return {};
        return buildKeys(*m_scene, tile, i, i + 1, Random{98154u + 7919u * unsigned(x) + 104729u * unsigned(z)});
    }

    void updateSectors(float dt) {
#if CRUISER_TREE_STREAM
        if (m_treeStream) m_treeStream->update();
#endif
        resetGroveStats();
        m_blendingCays = m_detailedCays = 0;
        cayWind(m_homeKeys, 1.f, dt);
        updateStrandCover();
        updateFlotsam();
        if (!archipelago().half) return;
        // The home group stays resident. Keep a wider buffer when flying
        // or looking towards the horizon. Hysteresis prevents edge churn.
        const auto focus = manualStrategy() ? camera.eye() : camera.target;
        const glm::vec2 p(focus.x, focus.z);
        const float reach = manualStrategy() || camera.pitch < .65f ? 1450.f : 650.f;
        const auto distance = [&](Sector id) {
            const glm::vec2 corner = glm::vec2(id.first, id.second) * float(sectorSize);
            return glm::distance(p, glm::clamp(p, corner, corner + float(sectorSize)));
        };
        for (auto it = m_sectors.begin(); it != m_sectors.end();) {
            if (distance(it->first) <= reach + 240.f) {
                ++it;
            } else {
                const auto [x, z] = it->first;
                if (int i = archipelago().islandAt(x, z); i >= 0) cayDetail(i, it->second, 0);
                releaseSector(it->second);
                it = m_sectors.erase(it);
            }
        }
        const auto lo = sectorAt(p - reach), hi = sectorAt(p + reach);
        // Fill the view on a map jump, then prefetch at most one more
        // sector per frame, closest first, even when switching to Fly.
        std::optional<Sector> next;
        float nearest = reach;
        const auto load = [&](Sector id) {
            auto& tile = m_sectors[id];
            if (auto r = loadSector(id, tile); !r) {
                log::error("strategy", "Sector {}, {} failed: {}", id.first, id.second, r.error());
                releaseSector(tile);
                m_sectors.erase(id);
            }
        };
        for (int z = lo.second; z <= hi.second; ++z)
            for (int x = lo.first; x <= hi.first; ++x) {
                if ((x == -1 || x == 0) && (z == -1 || z == 0)) continue;
                const Sector id{x, z};
                if (m_sectors.contains(id)) continue;
                const float d = distance(id);
                if (d <= 350.f) load(id);
                else if (d <= nearest) {
                    nearest = d;
                    next = id;
                }
            }
        if (next) load(*next);
        for (auto& [id, tile] : m_sectors) {
            const int i = archipelago().islandAt(id.first, id.second);
            if (i < 0) continue;
            const float range = glm::distance(p, archipelago().islands[i].centre);
            const float detail = m_fadingIsland ? 1.f - glm::smoothstep(850.f, 1400.f, range) : 1.f;
            cayDetail(i, tile, detail);
            cayWind(tile, detail, dt);
            m_detailedCays += detail == 1;
            m_blendingCays += detail > 0 && detail < 1;
        }
    }

    strategy::Foam m_trails;
    MeshId m_foamMesh;
    MaterialId m_foamMaterial;
    std::vector<InstanceId> m_foamPool;
    std::size_t m_foamVisible = 0;
    glm::vec2 m_foamCurrent{0};

    bool strategyFoam() const {
        return m_strategy && m_foamMesh && settings.waterWakes && settings.water != Water::Off;
    }

    void drawStrategyFoam() {
        std::size_t used = 0;
        const auto eye = camera.eye();
        for (const auto& track : m_trails.tracks) {
            for (const auto& parcel : track.parcels) {
                const float age = float(m_trails.time - parcel.born);
                const auto plume = parcel.spread(age);
                const auto p = parcel.at + m_trails.drift + plume.offset;
                const float range = glm::distance(eye, glm::vec3(p.x, m_desc.level, p.y));
                if (range > 600.f) continue;
                // Close to the boat the solver already supplies the fresh white water.
                const float delayed = glm::mix(2.4f, .3f, glm::smoothstep(42.f, 108.f, range));
                const float opacity = std::min(1.f, m_sea.foam) * parcel.strength * glm::smoothstep(0.f, delayed, age) *
                                      plume.density * (1.f - glm::smoothstep(420.f, 600.f, range));
                if (opacity < .01f) continue;
                const float depth = m_desc.level - bottomAt(p);
                if (depth <= 0) continue;
                const float surface = m_desc.level + m_surface.height(p, m_waves.shoals(m_shores ? depth : 1e6f));
                if (used == m_foamPool.size())
                    m_foamPool.push_back(m_scene->addInstance({.mesh = m_foamMesh, .material = m_foamMaterial,
                                                             .castsShadows = false}));
                const auto id = m_foamPool[used];
                if (used++ >= m_foamVisible) m_scene->setVisible(id, true);
                const auto pose = placed({p.x, surface + .13f, p.y},
                                         {plume.width, 1, 1.34f * parcel.spacing + .12f * age},
                                         parcel.heading);
                m_scene->setTransform(id, pose, true);
                const float life = age / strategy::Foam::lifetime;
                m_scene->setInstanceColor(id, glm::vec4(1), glm::vec4(m_trails.drift, -1.f - life, opacity));
            }
        }
        for (auto i = used; i < m_foamVisible; ++i) m_scene->setVisible(m_foamPool[i], false);
        m_foamVisible = used;
    }

    // The survey is a separate world. No port, free-cruise mesh, home
    // islands, procedural planting, old vessel routes or strategy sectors.
    static constexpr unsigned spitViews = 12;

    void spitView(unsigned index) {
        struct Viewpoint {
            float yaw, pitch, radius, x, y, z;
        };
        static constexpr std::array views{
            Viewpoint{9, 45, 349, -9, 0, 27},
            Viewpoint{73, 20, 200, -55, 1, 36},
            Viewpoint{-9, 13, 104, -98, 1, 20},
            Viewpoint{56, 4, 36, -180, 1, -8},
            Viewpoint{148, 29, 68, 105, 0, 39},
            Viewpoint{30, 36, 100, 177, 0, -26},
            Viewpoint{0, 85, 326, -10, 0, 0},
            Viewpoint{105, 9, 3.8f, -28.71f, .9f, 65.14f},
            Viewpoint{-58, 12, 135, 7, 0, 49},
            Viewpoint{-23, 71, 16, 125, -1.6f, 73},
            Viewpoint{22, 17, 2.05f, 124.36f, -1.48f, 70.97f},
            Viewpoint{13, 61, 23, -171, -2.7f, 94}};
        static_assert(views.size() == spitViews);
        m_spitCamera = index % views.size();
        const auto& v = views[m_spitCamera];
        camera = {.target = {v.x, v.y, v.z}, .distance = v.radius, .yaw = glm::radians(v.yaw),
                  .pitch = glm::radians(v.pitch), .minPitch = glm::radians(-50.f), .minDistance = 1.f,
                  .maxDistance = 850.f, .fovY = glm::radians(47.f)};
        cameraCut = true;
    }

    Result<void> initSpit(Context& c, Scene& s) {
        m_manager = std::make_unique<assets::AssetManager>(c.app.jobs(), c.app.assets().settings());
        SceneAssetsSettings scanSettings;
        textures::configure(scanSettings, m_menu->textures(), c.app.mobile());
        m_scans.emplace(s, *m_manager, scanSettings);
        const auto aggregate = roadMix(s);
        if (!aggregate) return Error{aggregate.error()};
        Slices::breathe();
        if (auto r = loadKeyMaterials(c, s, *aggregate); !r) return r;
        if (auto r = loadReefModels(s, c.sand); !r) return r;
        if (auto r = loadStrandPlants(c, s, nullptr); !r) return r;
        auto model = strategy::strandModel("tern-spit", 0);
        if (!model) return Error{model.error()};
        if (model->meshes.size() != 1 || model->meshes.front().lods.empty())
            return Error{"Missing Tern Spit survey"};
        const auto& mesh = model->meshes.front();
        MeshData bed;
        bed.vertices.reserve(mesh.vertices.size());
        for (const auto& v : mesh.vertices)
            bed.vertices.push_back({v.position - glm::vec3(0, 38, 0), v.normal, v.uv, v.color, v.tangent});
        const auto& level = mesh.lods.front();
        const auto first = mesh.indices.begin() + level.firstIndex;
        bed.indices.assign(first, first + level.indexCount);
        if (auto r = uploadBed(s, m_homeKeys, bed, m_beachSand); !r) return r;
        m_chart.prepare(c.app.jobs(), std::move(bed));
        if (auto r = plantSpit(s); !r) return r;
        if (auto r = trialLedge(); !r) return r;
        m_sun = s.addLight({.type = LightType::Directional});
        m_weather.setTime(kWeatherStart);
        m_sea = {.preset = -1, .look = 5, .wind = 4.2f, .windFrom = 205.f, .swell = .12f,
                 .swellPeriod = 8.5f, .swellFrom = 193.f, .murk = 1.08f, .fetch = 45000.f};
        applySea();
        setSky(skyIndex("trades"));
        m_grade = 0.f;
        setTimeOfDay(15 * 60 + 25);
        applyConditions();
        return {};
    }

    Result<void> plantSpit(Scene& s) {
        auto file = fs::readAssetText("strand/tern-spit.txt");
        if (!file) return Error{file.error()};
        std::istringstream plan(*file);
        Random stagger{0x7e12a01u};
        std::string key;
        glm::vec3 at;
        float size, yaw, dx, dz;
        while (plan >> key) {
            if (!(plan >> at.x >> at.y >> at.z >> size >> yaw >> dx >> dz) ||
                !(size > 0 && size < 4 && std::abs(at.x) < 1200 && std::abs(at.z) < 1200 &&
                  std::abs(at.y) < 40 && std::abs(yaw) < 20 && std::abs(dx) < 1 && std::abs(dz) < 1))
                return Error{"Bad Tern Spit placement for " + key};
            const auto slope = glm::quat(glm::vec3(0, 1, 0), glm::normalize(glm::vec3(-dx, 1, -dz)));
            const auto pose = glm::translate(glm::mat4(1), at) * glm::mat4_cast(slope) * placed({}, glm::vec3(size), yaw);
            const auto place = [&](MeshId id, MaterialId material) {
                return s.addInstance({.mesh = id, .material = material, .transform = pose, .visible = false});
            };
            if (key == "strand-grass" || key == "strand-daisies") {
                addStrandStand(pose, size, key == "strand-daisies", stagger);
                continue;
            }
            if (key.starts_with("reef-")) {
                const auto it = std::ranges::find(reefKeys, key);
                if (it == reefKeys.end()) return Error{"Missing Tern Spit reef " + key};
                m_reefRocks.push_back({pose, glm::vec4(1), size, unsigned(it - reefKeys.begin())});
                continue;
            }
            if (key.starts_with("coastal-shrub-") || key.starts_with("sea-oats-")) {
                if (key.back() < '1' || key.back() > '3') return Error{"Missing Tern Spit plant " + key};
                const auto& bush = m_cayScrub[key.back() - '1'];
                if (key.starts_with("sea-oats-")) {
                    m_homeKeys.props.push_back({{{}, place(bush.distantOats, m_distantOats)}, {{}, place(bush.oats, m_oats)},
                                                at, {size * bush.oatHeight, 1.65f, .016f * size, 0}});
                } else {
                    m_homeKeys.props.push_back({{{}, place(bush.sparse, m_sparseShoots)},
                        {place(bush.shrub.stem, m_twigs), place(bush.shrub.crown, m_shoots)}, at,
                        {1.32f * size, 3.8f, .009f * size, 0}});
                }
                continue;
            }
            using enum strategy::SpeciesGroup;
            const auto group = key.starts_with("coconut-palm-") ? Coconut : key.starts_with("fan-palm-") ? Fan
                              : key.starts_with("mangrove-") ? Mangrove : Broadleaf;
            const auto& family = m_islandGroves.families.at(group);
            const auto tree = std::ranges::find(family, key, &strategy::Groves::Tree::name);
            if (tree == family.end()) return Error{"Missing Tern Spit tree " + key};
            const auto parts = [&](const strategy::Groves::Level& level) {
                return TreeParts{place(level.stem.mesh, level.stem.material), place(level.crown.mesh, level.crown.material)};
            };
            const float h = size * tree->height;
            m_homeKeys.props.push_back({parts(tree->distant), parts(tree->close), at + glm::vec3(0, .7f*h, 0),
                {h, 0, 0, -.375f}, 0, 0, group, unsigned(tree - family.begin()), tree->casterArm * size, pose});
        }
        if (m_homeKeys.props.empty() || m_reefRocks.empty() || m_strandStands.empty())
            return Error{"Incomplete Tern Spit planting"};
        gatherStands();
        return {};
    }

    void spitWeather(int preset, bool rainCell = false) {
        m_weather.clearCells();
        setSky(preset);
        m_spitWeather.shower = rainCell;
        if (rainCell) {
            // Pass the western cove and leave the pale eastern tip in the sun.
            // An upwind bank shades the western flank. The precipitation
            // core rides the same wind, independently of the observer.
            m_weather.addCell({.position = {-1420, 515}, .radius = 590.f, .type = wx::CloudType::Towering,
                               .coverage = .95f, .precipitation = 0.f, .drifts = true});
            m_weather.addCell({.position = {-387, -15}, .radius = 824.f, .type = wx::CloudType::Cumulonimbus,
                               .coverage = 1.f, .precipitation = .91f, .drifts = true});
            m_weather.update(0.);
        }
        cameraCut = true;
    }

    void nextSpitWeather() {
        if (m_spitWeather.shower) spitWeather(skyIndex("mist"));
        else if (m_sky == skyIndex("trades")) spitWeather(m_sky, true);
        else spitWeather(skyIndex("trades"));
    }

    void clearSpitFloor() {
        camera.clearancePitch = OrbitCamera{}.clearancePitch;
        camera.clearanceReach = 1;
        const auto floor = [&](const glm::vec3& p) {
            return m_chart.sounding({p.x, p.z}).value_or(-5.f) + .21f;
        };
        camera.target.y = std::max(camera.target.y, floor(camera.target));
        if (const auto eye = camera.eye(); eye.y >= floor(eye)) return;
        // Lift the orbit on this frame only. Restore the requested angle
        // as soon as the eye is clear of the slope.
        float low = camera.pitch, high = glm::radians(87.f);
        for (int i = 0; i < 10; ++i) {
            camera.clearancePitch = .5f * (low + high);
            const auto eye = camera.eye();
            if (eye.y < floor(eye)) low = camera.clearancePitch;
            else high = camera.clearancePitch;
        }
        camera.clearancePitch = high;
    }

    void updateSpit(Context& c, double frameDt) {
        const auto& input = c.app.input();
        if (c.sceneInput) {
            if (input.keyPressed(SDL_SCANCODE_M)) m_chart.open = !m_chart.open;
            if (input.keyPressed(SDL_SCANCODE_ESCAPE)) m_chart.open = false;
            if (!m_chart.open && input.pressed(m_chase)) spitView(m_spitCamera + 1);
            if (!m_chart.open && input.pressed(m_relaunch)) spitView(0);
            if (!m_chart.open && input.pressed(m_nextCruise)) nextSpitWeather();
            if (!m_chart.open && input.keyPressed(SDL_SCANCODE_T)) {
                const int minute = timeOfDay();
                setTimeOfDay(float(minute < 560 ? 925 : minute < 1020 ? 1050 : minute < 1150 ? 1260 : 465));
                cameraCut = true;
            }
        }
        if (auto point = m_chart.update(c.app, c.sceneInput && !input.uiCapturesMouse())) {
            camera.target = {point->x, .8f, point->y};
            camera.pitch = glm::radians(35.f);
            camera.distance = 62.f;
            cameraCut = true;
            m_chart.open = false;
        }
        clearSpitFloor();
        if (m_freeze) sectionTime = m_clock;
        else {
            m_clock = sectionTime;
            m_weather.update(std::min(frameDt, .1));
        }
        applyConditions();
        m_scene->setWater(m_desc);
#if CRUISER_TREE_STREAM
        if (m_treeStream) m_treeStream->update();
#endif
        resetGroveStats();
        cayWind(m_homeKeys, 1.f, m_freeze ? 0.f : float(frameDt));
        updateStands();
        updateReefDetail();
    }

    static constexpr auto housePath = "saltmarsh/Saltmarsh.qmodel";

#if CRUISER_CLUSTER_LOD
    // --cluster-lod: before the first model loads, because its clusters are built as it is decoded.
    void useClusterLod(Context& c, SceneAssetsSettings& scanSettings) {
        m_clusterPilot = c.clusterLod;
        if (!m_clusterPilot) return;
        [&](auto& cfg) {
            if constexpr (requires { cfg.clusterAllRigidModels; })
                cfg.clusterAllRigidModels = true;
            else
                cfg.clusterLodModels.emplace_back(housePath);
        }(scanSettings);
        settings.clusterLodErrorPixels = 1.5f;
        settings.gpuClusterLod = true;
        // The home lagoon also draws with command lists and tests the depth. In the port, with its 1,500 draws, these two
        // made the frame up to 28 % longer (devlog/2027-01-01-clusters.md), so Great Bay goes without them.
        if (!m_isles) {
            [](auto& cfg) {
                if constexpr (requires { cfg.gpuDrivenClusters; }) cfg.gpuDrivenClusters = true;
                if constexpr (requires { cfg.clusterLodTemporalHiZ; }) cfg.clusterLodTemporalHiZ = true;
                if constexpr (requires { cfg.clusterLodAdaptiveHiZ; }) cfg.clusterLodAdaptiveHiZ = true;
            }(settings);
        }
        m_canCompact = c.app.device().caps().computeShaders && c.app.device().caps().indirectDraw;
    }
#endif

    Result<void> initOpenSea(Context& c, Scene& s) {
        if (c.propWash) {
            const auto quad = addMesh(s, planeMesh({1, 1}));
            if (!quad) return Error{quad.error()};
            m_foamMesh = *quad;
            m_foamMaterial = s.addMaterial({.surface = c.propWash, .blend = BlendMode::AlphaBlend,
                                             .name = "drifting wake foam", .onSurface = true});
        }
        if (m_strategy) m_strategy->setFont(m_menu->hudFont());
        MeshData bed;
        if (m_isles && !m_menu->archipelagoStart) {
            m_survey = bay::Survey::load();
            if (!m_survey) return Error{"Missing or invalid Great Bay survey"};
            m_lee.survey(m_survey, m_desc.level, c.app.jobs());
            if (auto result = m_yard.load(s); !result) return result;
            if (auto result = m_docks.load(s, c.port, c.vehicle); !result) return result;
            const auto add = [](auto& to, const auto& from) { to.insert(to.end(), from.begin(), from.end()); };
            add(m_wharves, m_yard.site().wharves);
            add(m_soundWalls, m_yard.soundWalls());
            for (const auto& place : m_docks.all()) {
                add(m_quays, place.site().wharves);
                add(m_soundWalls, place.site().walls);
            }
            add(m_wharves, m_quays);
            m_gulls.emplace(c.app.deterministic() || c.app.scripted() ? 7127u : std::random_device{}());
        } else {
            archipelago() = strategy::Archipelago(c.strategyWidth);
            m_shelves.resize(archipelago().islands.size());
            channelCells = archipelago().half ? 2 * sectorCells : 320;
            const glm::vec2 origin(-channelCells * channelStep * .5f);
            Slices::breathe();
            m_channel = channelGrid(origin, channelCells);
            bed = channelMesh(origin, channelCells, m_channel);
            Slices::breathe();
            m_channels = s.addMaterial({.surface = c.shore,
                                        .roughness = .92f,
                                        .params = {glm::vec4(0), glm::vec4(0), glm::vec4(0, 0, 0, 1)},
                                        .name = "channels"});
            if (auto r = uploadBed(s, m_homeKeys, bed, m_channels); !r) return r;
        }
        if (m_isles) m_moorings.assign(homes().begin(), homes().end());
        Slices::breathe();
        m_manager = std::make_unique<assets::AssetManager>(c.app.jobs(), c.app.assets().settings());
        SceneAssetsSettings scanSettings;
        // The keys and the yard share the town's crushed stone and fracture map.
        const auto aggregate = roadMix(s);
        if (!aggregate) return Error{aggregate.error()};
        Slices::breathe();
        if (m_isles)
            scanSettings.configureMaterial = marineFinish(c.sand, c.hull, c.yard, c.yardRig, c.port, *aggregate, c.plumage);
        textures::configure(scanSettings, m_menu->textures(), c.app.mobile());
#if CRUISER_CLUSTER_LOD
        if (m_isles) useClusterLod(c, scanSettings);
#endif
        m_scans.emplace(s, *m_manager, scanSettings);
        loadMarineFinishes();
        Slices::breathe();
        if (m_survey) {
            if (auto r = loadStrandPlants(c, s, nullptr); !r) return r;
        } else {
            if (auto r = buildStrategyKeys(c, s, *aggregate); !r) return r;
            Slices::breathe();
            if (auto r = buildHorizon(c, s); !r) return r;
        }
        Slices::breathe();
        if (m_strategy) {
            strategy::Autopilot chart;
            chart.survey([this](glm::vec2 p) { return openSeaFloor(p); });
            if (archipelago().half) {
                chart.extend(archipelago().radius, [this](glm::vec2 p, int step, int n, float cutoff, auto& d) {
                    surveyPatch(p, step, n, cutoff, d);
                });
            }
            m_strategy->pilots.fill(chart);
        }
        for (auto id : strategy::vessels) {
            auto& ship = m_berths[int(id)];
            ship.m_model = id;
            ship.m_cruiser = id == Vessel::Cruiser;
            ship.m_boat.ride = .02f;
        }
        if (auto r = plantReef(s, c.sand, c.plants, bed); !r) return r;
        Slices::breathe();
        const auto bulb = addMesh(s, sphereMesh(1.0f, 10, 16));
        if (!bulb) return Error{bulb.error()};
        if (auto r = buildBowrider(c, s); !r) return r;
        Slices::breathe();
        if (auto r = buildFleet(s, c.sand, c.bridge, c.inlay, c.hull, {}); !r) return r;
        Slices::breathe();
        if (auto r = buildCruiser(c, s, *bulb, {}); !r) return r;
        Slices::breathe();
        m_sun = s.addLight({.type = LightType::Directional});
        m_boat.ride = .02f;
        cruiseConditions(DepartureWeather{});
        if (m_isles) {
            if (m_survey) {
                const auto waves = departureWaves();
                m_lee.update(waves, 0, c.app.jobs());
                if (auto r = raiseBay(c, s); !r) return r;
                Slices::breathe();
                if (auto r = buildYardFleet(s, c.sand); !r) return r;
                m_lee.settle(waves, c.app.jobs(), [] { Slices::breathe(true); });
            }
            if (!m_menu->menuFleet) m_harbourMenu.showIsles();
            showLaunch(false);
            m_weather.setTime(kWeatherStart);
            s.setWeather(m_weather);
            floatThings();
            updateAssets();
            return {};
        }
        addAircraft();
        restartStrategy();
        return {};
    }

    // Keep the seat and its orbit intact while the eye moves independently of the vehicle.
    struct FreeFlight {
        OrbitCamera previous;
        glm::vec3 eye;
        int seat;
        bool cockpit;
    };
    std::optional<FreeFlight> m_freeFlight;
    bool m_releaseFlightKeys = false;

    void beginFreeFlight() {
        m_freeFlight = FreeFlight{camera, camera.eye(), m_riderView, m_cockpit};
        m_riderView = 0;
        m_cockpit = false;
        m_engineMenu.release();
        m_helmConsole.release();
        m_pressedPads.fill(false);
        camera.pitch = std::max(camera.pitch, camera.clearancePitch);
        camera.clearancePitch = OrbitCamera{}.clearancePitch;
        camera.clearanceReach = 1;
        camera.up = {0, 1, 0};
        camera.distance = 5.f;
        camera.focusFar = true;
        cameraCut = true;
    }

    void viewDaybreak() {
        const auto& cat = bay::Ships::roadstead[1];
        // Saltwind's Daybreak portrait, with the sun to port and slightly aft.
        // Its elevation and bearing fall outside the game's daily arc.
        m_night = false;
        constexpr glm::vec3 sun(-.89f, -.12f, .697f); // starboard, forward, up in Blender
        m_minute = -1;
        m_elevation = glm::degrees(std::atan2(sun.z, std::hypot(sun.x, sun.y)));
        m_azimuth = glm::degrees(std::atan2(sun.x, sun.y) - cat.yaw);
        setLamps(false);
        selectWeather(skyIndex("clear"));
        // Keep ripples without pitching the hull away from the render's level waterline.
        m_sea.preset = -1;
        m_sea.wind = 1.45f;
        m_sea.swell = 0.f;
        applySea();

        beginFreeFlight();
        // The 65 mm lens uses the full 36 mm width at 16:9. The focus point
        // in the GLB frame includes the exporter's 6.332 mm shift towards the bow.
        constexpr float right = 1.145887f, forward = .381257f;
        camera.target = {cat.at.x + right * std::cos(cat.yaw) - forward * std::sin(cat.yaw),
                         m_desc.level + 2.98369f,
                         cat.at.y - right * std::sin(cat.yaw) - forward * std::cos(cat.yaw)};
        camera.yaw = cat.yaw + glm::radians(230.10438f);
        camera.pitch = glm::radians(12.081994f);
        camera.distance = 46.481305f;
        camera.fovY = 2.f * std::atan(18.f * 9.f / (65.f * 16.f));
        camera.minFovX = 0.f;
        m_freeFlight->eye = camera.eye();
    }

    void endFreeFlight() {
        if (!m_freeFlight) return;
        camera = m_freeFlight->previous;
        m_riderView = m_freeFlight->seat;
        m_cockpit = m_freeFlight->cockpit;
        m_freeFlight.reset();
        cameraCut = true;
    }

    bool pauseRequested(Context& c, bool active) const {
        const auto& input = c.app.input();
        return !c.covered && ((input.keyPressed(SDL_SCANCODE_ESCAPE) &&
                               (m_menu->open || !tacticalView() || !m_strategy->mapOpen())) ||
                              input.keyPressed(SDL_SCANCODE_P) ||
                              (active && ownsGamepad() && input.gamepadPressed(app::GamepadButton::Start)));
    }

    // Consume the exit frame too, so a held W cannot start the boat.
    bool freeFlightInput(Context& c, float dt) {
        const auto& input = c.app.input();
        // Wait for the flight controls to come up before sharing these keys with the vehicle again.
        const auto moving = [&] {
            constexpr std::array keys{SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D,
                                      SDL_SCANCODE_E, SDL_SCANCODE_Q, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT,
                                      SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT};
            return std::ranges::any_of(keys, [&](int key) { return input.keyDown(key); });
        };
        if (m_releaseFlightKeys) m_releaseFlightKeys = moving();
        // Let the usual pause menu own the camera until Resume, including its live graphics preview.
        if (m_menu->open || m_helmConsole.modal()) return false;
        if (!c.sceneInput || ImGui::GetIO().WantTextInput) return m_freeFlight.has_value();
        const bool toggle = input.keyPressed(SDL_SCANCODE_U);
        if ((toggle || m_freeFlight) && !m_freeze && pauseRequested(c, true)) return false;
        if (!m_freeFlight) {
            if (!toggle || !m_helm || m_strategy || m_rescue || m_logbook.opened ||
                m_harbourMenu.open || m_transfer.active() || m_drone || m_surveyCamera)
                return false;
            beginFreeFlight();
        } else if (toggle) {
            endFreeFlight();
            m_releaseFlightKeys = moving();
            return true;
        }

        auto& eye = m_freeFlight->eye;
        if (!m_freeze && input.keyPressed(SDL_SCANCODE_T)) m_menu->toggleRayShadows(c.app, settings);
        if (m_survey && input.keyPressed(SDL_SCANCODE_Y)) {
            // The yard first, from there the port, and back.
            const auto quay = bay::Yard::quay;
            const glm::vec3 above(quay.x + 98.f, m_desc.level + 34.f, quay.y + 84.f);
            const auto* port = glm::distance(eye, above) < 400.f ? m_docks.find("port") : nullptr;
            eye = port ? port->view({-70, m_desc.level + 62.f, 150}) : above;
            camera.yaw = glm::radians(port ? -port->bearing(38.f) : 50.f);
            camera.pitch = glm::radians(port ? 14.f : 16.f);
            camera.fovY = glm::radians(50.f);
            camera.minFovX = OrbitCamera{}.minFovX;
            cameraCut = true;
        }
        // Free flight changes the focal length without moving the observer.
        // Leave the actual helm and its lens untouched on return.
        if (m_survey && !input.uiCapturesMouse() && input.wheel().y != 0.f) {
            const float zoom = std::pow(.88f, input.wheel().y);
            camera.fovY = glm::clamp(2.f * std::atan(std::tan(.5f * camera.fovY) * zoom),
                                     glm::radians(3.5f), glm::radians(75.f));
            camera.minFovX = 0.f;
        }
        const auto held = [&](int key) { return input.keyDown(key); };
        const auto axis = [&](int a, int b) { return float(held(a)) - float(held(b)); };
        glm::vec2 turn(axis(SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT), axis(SDL_SCANCODE_DOWN, SDL_SCANCODE_UP));
        turn *= 1.5f * dt;
        if (!input.uiCapturesMouse() && !input.mouseFromTouch() && input.mouseDown(app::MouseButton::Left))
            turn += input.mouseDelta() * .004f;
        if (camera.minFovX == 0.f) turn *= std::min(1.f, std::tan(.5f * camera.fovY) / .46f);
        camera.yaw -= turn.x;
        camera.pitch = glm::clamp(camera.pitch + turn.y, glm::radians(-89.f), glm::radians(89.f));

        // Evaluate the orbit about zero so even a long pan never rounds the position through the focus point.
        camera.target = {};
        const auto offset = camera.eye();
        const glm::vec3 right(std::cos(camera.yaw), 0.f, -std::sin(camera.yaw));
        const auto move = right * axis(SDL_SCANCODE_D, SDL_SCANCODE_A) + camera.up * axis(SDL_SCANCODE_E, SDL_SCANCODE_Q)
                          - offset / camera.distance * axis(SDL_SCANCODE_W, SDL_SCANCODE_S);
        const float speed = held(SDL_SCANCODE_LCTRL) || held(SDL_SCANCODE_RCTRL) ? 1.f
                          : held(SDL_SCANCODE_LSHIFT) || held(SDL_SCANCODE_RSHIFT) ? 120.f : 8.f;
        eye += move * (speed * dt / std::max(1.f, glm::length(move)));
        camera.target = eye - offset;
        return true;
    }

    // Scripts: an eye anywhere, "x y z heading pitch [fov]" in metres over the water and degrees. "off" lets go.
    bool flyDrone(std::string_view value) {
        m_stand.reset();
        if (value == "off") {
            m_drone.reset();
            m_surveyCamera = false;
            cameraCut = true;
            return true;
        }
        const auto v = numbers(value);
        if (v.size() < 5) return false;
        endFreeFlight();
        OrbitCamera eye = camera;
        eye.up = {0, 1, 0};
        eye.distance = 10.f;
        eye.yaw = -glm::radians(v[3]);
        eye.pitch = -glm::radians(v[4]);
        eye.clearancePitch = OrbitCamera{}.clearancePitch;
        eye.clearanceReach = 1;
        eye.fovY = glm::radians(v.size() > 5 ? v[5] : 50.f);
        eye.target = {0, 0, 0};
        eye.target = glm::vec3(v[0], m_desc.level + v[1], v[2]) - eye.eye();
        cameraCut = !m_drone || glm::distance(m_drone->eye(), eye.eye()) > 60.f;
        m_drone = eye;
        m_surveyCamera = true;
        return true;
    }
    // Scripts: look from there to here, over the water at rest. In free flight the flying eye goes there.
    bool aimDrone(glm::vec3 from, glm::vec3 to, float fov) {
        const auto d = to - from;
        const float heading = std::atan2(d.x, -d.z), pitch = std::atan2(d.y, glm::length(glm::vec2(d.x, d.z)));
        if (!m_freeFlight)
            return flyDrone(std::format("{},{},{},{},{},{}", from.x, from.y, from.z, glm::degrees(heading), glm::degrees(pitch), fov));
        m_freeFlight->eye = from + glm::vec3(0, m_desc.level, 0);
        camera.yaw = -heading;
        camera.pitch = -pitch;
        camera.fovY = glm::radians(fov);
        camera.minFovX = OrbitCamera{}.minFovX;
        cameraCut = true;
        return true;
    }
    // Scripts: the gulls choose where they live, so a scenario asks for them and not for a place. "gull_home n[,metres]"
    // flies to the n-th home, 0 is the best, or with a kind of perch for n to the best home with a bird on one.
    // "gull_shore n[,metres]" flies to a small group elsewhere and "gull_islet n[,metres]" to a small island with a lookout
    // over it. Then "gull_view what[,metres[,fov[,down]]]" looks at a bird from its open side (BayGulls::example says at
    // which), with less than no metres from the same place away from it. "gull_boat what,metres[,turn]" lays the boat
    // there, her side to the bird, or her bow after a turn of 90 degrees.
    bool flyToGulls(std::string_view name, std::string_view value) {
        if (!m_gulls) return false;
        std::string place(value);
        if (const auto kind = value.substr(0, value.find(',')); name == "gull_home" && !parseFloat(kind)) {
            const auto home = m_gulls->homeWith(kind);
            if (!home) return false;
            place.replace(0, kind.size(), std::to_string(*home));
        }
        const auto v = numbers(place);
        if (v.empty() || v[0] < 0) return false;
        const float away = v.size() > 1 ? v[1] : 130.f;
        if (name != "gull_home") {
            const auto group = m_gulls->shore(*m_survey, name == "gull_islet", int(v[0]));
            return group && aimDrone(group->at + away * group->out + glm::vec3(0, .16f * away, 0), group->at, 50.f);
        }
        if (std::size_t(v[0]) >= m_gulls->homes().size()) return false;
        const auto at = m_gulls->homes()[std::size_t(v[0])].at;
        // From the side where the water is open.
        glm::vec2 out(1, 0);
        float deepest = 1e6f;
        for (int k = 0; k < 24; ++k) {
            const float a = float(k) * 6.2831853f / 24.f;
            float height = 0;
            for (float d = 30; d <= away; d += 10) height += std::max(-8.f, m_survey->height(at + d * glm::vec2(std::cos(a), std::sin(a))));
            if (height < deepest) deepest = height, out = {std::cos(a), std::sin(a)};
        }
        return aimDrone({at.x + away * out.x, .16f * away, at.y + away * out.y}, {at.x, 2, at.y}, 50.f);
    }
    bool watchGulls(std::string_view value, bool boat) {
        const auto comma = value.find(',');
        const auto v = comma == value.npos ? std::vector<float>{} : numbers(value.substr(comma + 1));
        const auto bird = m_gulls ? m_gulls->example(value.substr(0, comma)) : std::nullopt;
        if (!bird) return false;
        const float away = v.empty() ? 6.f : v[0];
        if (boat) {
            m_boat.position = glm::vec2(bird->at.x, bird->at.z) + away * glm::vec2(bird->out.x, bird->out.z);
            m_boat.yaw = std::atan2(-bird->out.x, -bird->out.z) + glm::half_pi<float>() + glm::radians(v.size() > 1 ? v[1] : 0.f);
            moveHull();
            return true;
        }
        const float down = glm::radians(v.size() > 2 ? v[2] : 8.f);
        const auto at = bird->at + glm::vec3(0, .15f, 0);
        const auto out = glm::normalize(bird->out + .45f * glm::vec3(bird->out.z, 0, -bird->out.x));
        const auto eye = at + std::abs(away) * (std::cos(down) * out + std::sin(down) * glm::vec3(0, 1, 0));
        const auto ahead = away < 0 ? eye + std::cos(down) * out - std::sin(down) * glm::vec3(0, 1, 0) : at;
        return aimDrone(eye, ahead, v.size() > 1 ? v[1] : 32.f);
    }
    // Scripts: the eyes of someone standing on the player's boat, "x y z heading down [fov]". Metres in the frame of her
    // waterline, the bow towards negative z, and degrees, heading 0 over the bow and positive to starboard. The deck
    // carries them and throws them about as it does the driver. "off" lets go.
    bool standOnDeck(std::string_view value) {
        if (value == "off") return flyDrone(value);
        const auto v = numbers(value);
        if (v.size() < 5) return false;
        const glm::vec3 eye(v[0], v[1], v[2]);
        if (!m_stand || glm::distance(m_stand->mount.eye, eye) > .5f) {
            endFreeFlight();
            m_stand.emplace();
            cameraCut = true;
        }
        m_stand->mount = {eye, v[4]};
        m_stand->heading = glm::radians(v[3]);
        m_stand->field = glm::radians(v.size() > 5 ? v[5] : DeckCamera::eyeFov);
        m_surveyCamera = true;
        return true;
    }
    // Scripts: the seaplane in the air, "x z altitude heading [speed [bank]]". A bank to the right is positive.
    bool placePlane(std::string_view value) {
        const auto v = numbers(value);
        if (v.size() < 4 || !flying()) return false;
        auto& f = m_plane;
        // Scripted airborne placements start in cruise, even from a cold berth.
        if (!f.ignition || f.cranking()) f = {};
        f.pos = {v[0], v[1]};
        f.altitude = v[2];
        f.yaw = glm::radians(540.f - v[3]);
        f.pitch = f.bank = f.climb = 0;
        f.attitude = glm::angleAxis(f.yaw, glm::vec3(0, 1, 0)) *
                     glm::angleAxis(glm::radians(v.size() > 5 ? v[5] : 0.f), glm::vec3(0, 0, 1));
        f.speed = v.size() > 4 ? v[4] : 42.f;
        const auto along = f.forward();
        f.velocity = f.speed * glm::vec3(along.x, 0, along.y);
        f.rollRate = f.pitchRate = f.yawRate = 0;
        f.wings = {};
        f.gust = {};
        m_vapour.clear(*m_scene);
        f.throttle = .72f;
        f.afloat = f.stall = f.grounded = false;
        m_dials.reset();
        cameraCut = true;
        return true;
    }
    static std::vector<float> numbers(std::string_view text) {
        std::vector<float> out;
        while (!text.empty()) {
            const auto end = std::min(text.find_first_of(" ,"), text.size());
            if (end) {
                const auto n = parseFloat(text.substr(0, end));
                if (!n) return {};
                out.push_back(*n);
            }
            text.remove_prefix(std::min(end + 1, text.size()));
        }
        return out;
    }

    Result<void> raiseBay(Context& c, Scene& s) {
        m_bayPatterns = m_scans->loadTexture("strand/great-bay-ground.ktx2");
        m_bay.emplace(s, c.app.jobs(), m_survey);
        if (auto r = m_bay->init(c.bay, m_bayPatterns->texture(), bayView(c)); !r) return r;
        for (const auto& place : m_docks.all())
            if (const auto* field = place.lights()) m_bay->lamplight(field->land);
        m_summits.load(*m_scans, m_desc.level);
        Slices::breathe();
        if (auto r = m_ships.load(s, *m_scans, c.ships); !r) return r;
        if (auto* port = m_docks.find("port")) m_ships.dock(*m_scans, *port, "all");
        Slices::breathe();
        const auto plants = bay::Flora::load(*m_survey);
        if (!plants) return {};
        Slices::breathe();
        settleGulls(*plants);
        const std::shared_ptr<const bay::Flora> flora = plants;
        Slices::breathe();
        m_bayPictures = {m_scans->loadTexture("strand/great-bay-plants.ktx2"),
                         m_scans->loadTexture("strand/great-bay-relief.ktx2")};
        m_bayStands.emplace(s, m_survey, flora);
        Slices::breathe();
        if (auto r = m_bayStands->init(c.canopy, m_bay->growth(), [&](const std::string& path) {
                m_groveMaps.push_back(m_scans->loadTexture(path));
                return m_groveMaps.back()->texture();
            }); !r) return r;
        m_bayBodies.emplace(m_survey, flora, m_bayStands->takeSolids());
        raiseSurf(*flora);
        m_bayWoods.emplace(s, c.app.jobs(), m_survey, flora);
        Slices::breathe();
        if (auto r = m_bayWoods->init(c.woods, c.woodShade,
                                      {m_bayPictures[0]->texture(), m_bayPictures[1]->texture(), m_bay->growth(),
                                       m_bayPatterns->texture()}); !r)
            return r;
        std::array<bay::Sward::Levels, 2> dunes;
        for (std::size_t kind = 0; kind < 2; ++kind)
            for (std::size_t level = 0; level < 4; ++level)
                dunes[kind][level] = {m_strandLevels[kind][level].mesh, m_strandLevels[kind][level].material};
        m_baySward.emplace(s, m_survey, *flora);
        Slices::breathe();
        if (auto r = m_baySward->init(c.hillGrass, m_bay->growth(), dunes, m_yard); !r) return r;
        Slices::breathe();
        return markBay(c, s);
    }
    // Everything that the sea can strike is known by now.
    void raiseSurf(const bay::Flora& flora) {
        m_surf.setDesc(bay::surfOf({.survey = m_survey,
                                    .stones = std::make_shared<bay::SeaStones>(*m_survey, flora, m_bayBodies->solids()),
                                    .places = bay::SitePlan::load(),
                                    .decks = m_wharves,
                                    .level = m_desc.level,
                                    .ship = [this](glm::vec3 p) { return m_ships.hits(p); }}));
    }
    // The gulls look for their homes on whatever this map has.
    void settleGulls(bay::Flora& flora) {
        const auto perches = bay::loadPerches();
        if (!m_gulls || !perches) return;
        auto built = m_yard.fixtures();
        const auto stations = bay::Summits::fixtures();
        built.insert(built.end(), stations.begin(), stations.end());
        auto bulks = m_yard.bulks();
        const auto ships = m_ships.bulks();
        bulks.insert(bulks.end(), ships.begin(), ships.end());
        for (const auto& place : m_docks.all()) {
            const auto fixtures = place.site().fixtures();
            built.insert(built.end(), fixtures.begin(), fixtures.end());
            const auto more = place.site().bulks();
            bulks.insert(bulks.end(), more.begin(), more.end());
        }
        auto homes = bay::findColonies(*m_survey, &flora, *perches, built, bulks);
        // From afar a gull may not sit on a picture of its stone, or on none.
        for (const auto& home : homes) flora.kept.insert(flora.kept.end(), home.stones.begin(), home.stones.end());
        std::ranges::sort(flora.kept);
        flora.kept.erase(std::unique(flora.kept.begin(), flora.kept.end()), flora.kept.end());
        m_gulls->settle(std::move(homes));
    }

    // The lighthouse on the rocky head west of the mouth and the buoys of the channel that passes it: green to port and
    // red to starboard for a boat that comes in, as in the Caribbean.
    Result<void> markBay(Context& c, Scene& s) {
        const glm::vec2 head(-1244, -1558);
        m_lightBase = {head.x, m_desc.level + m_survey->height(head) + .12f, head.y};
        m_beacon = s.addLight({.type = LightType::Spot, .intensity = 0.f});
        if (auto r = raiseLight(c, s); !r) return r;
        const auto marker = s.addMaterial({.surface = c.sand,
                                           .roughness = .52f,
                                           .params = {glm::vec4(0), glm::vec4(2, 0, 0, 0)},
                                           .name = "weathered buoy"});
        const glm::vec3 green(.016f, .150f, .070f), red(.42f, .030f, .018f);
        std::array<MeshId, 2> marks;
        for (std::size_t side = 0; side < 2; ++side) {
            const auto colour = side ? red : green;
            auto mesh = buoyMesh(colour, colour);
            for (auto& v : mesh.vertices) v.position *= 1.75f;
            const auto id = addMesh(s, mesh);
            if (!id) return Error{id.error()};
            marks[side] = *id;
        }
        const auto bulb = addMesh(s, sphereMesh(1.f, 10, 16));
        if (!bulb) return Error{bulb.error()};
        const std::array<glm::vec3, 2> shine{{{.014f, 1.f, .34f}, {1.f, .031f, .014f}}};
        std::array<MaterialId, 2> lit;
        for (std::size_t side = 0; side < 2; ++side)
            lit[side] = s.addMaterial({.baseColor = glm::vec4(0, 0, 0, 1), .emissive = shine[side] * 46.f, .name = "channel flash"});
        struct Mark {
            glm::vec2 at;
            int side;
        };
        for (const auto& [at, side] : {Mark{{-1058, -1452}, 0}, {{-906, -1432}, 1}, {{-1002, -1838}, 0}, {{-838, -1846}, 1},
                                       {{-752, -2466}, 0}, {{-578, -2452}, 1}, {{190, -2610}, 0}, {{1250, -2496}, 1}})
            if (m_survey->height(at) < -5.f) {
                m_markLamps.push_back({.buoy = m_buoys.size(),
                                       .bulb = s.addInstance({.mesh = *bulb, .material = lit[std::size_t(side)], .visible = false}),
                                       .light = s.addLight({.type = LightType::Point, .intensity = 0.f, .castsShadows = false}),
                                       .colour = shine[std::size_t(side)],
                                       .phase = .83f * float(m_markLamps.size())});
                m_buoys.push_back({.instance = s.addInstance({.mesh = marks[std::size_t(side)], .material = marker,
                                                              .custom = glm::vec4(at.x, 0, 0, 0)}),
                                   .position = at,
                                   .yaw = at.x * .1f,
                                   .halfLength = .85f,
                                   .halfWidth = .85f,
                                   .ride = 0.f});
            }
        return {};
    }
    // How far the eye stands under closed crowns, for the exposure there (environment).
    void openToShade(float share) {
        const glm::vec2 at{camera.eye().x, camera.eye().z};
        const float crowns = std::max(m_survey->natureAt(at).y * bay::Survey::tallest, 1.f);
        const float up = (camera.eye().y - m_desc.level - m_survey->ground(at)) / crowns;
        const float shade =
            glm::smoothstep(.45f, .85f, m_survey->plantsAt(at).x) * (1.f - glm::smoothstep(.35f, .85f, up));
        m_shade += share * (shade - m_shade);
    }
    bay::View bayView(const Context& c) const {
        const float height = m_stats.renderHeight ? float(m_stats.renderHeight) : 1080.f;
        const float aspect = float(c.app.pixelWidth()) / float(std::max(1u, c.app.pixelHeight()));
        return {.eye = camera.eye(),
                .pixelScale = .5f * height / std::tan(.5f * camera.fovY),
                .towardSun = skyDirection(m_night ? std::max(m_elevation, 8.f) : m_elevation, m_azimuth),
                .level = m_desc.level,
                .models = m_bayModels * m_menu->treeReach(),
                .sight = SimulationView(camera.view(), camera.fovFor(aspect), aspect, .18f),
                .night = m_lampsOn};
    }

    // The plants of the great bay: models near the eye, pictures beyond.
    void growBay(Context& c, float dt) {
        // Models of plants and flags stand near the eye, so one figure does for all of them.
        const auto eye = camera.eye();
        const float fresher = m_showering ? m_passing.freshens({eye.x, eye.z}) : 1.f;
        if (m_survey) {
            const int slots = settings.water == Water::Off ? 0 : settings.water == Water::Low ? 1 : 4;
            // All places live on the same slots for lamps and shadow maps. The nearest one takes what it needs.
            bay::Site::View view{eye, camera.target, m_desc.level, m_lampsOn, m_weather, fresher, dt, slots};
            view.seconds = sectionTime;
            view.dusk = bay::PortNight::dusk(m_night, m_elevation) *
                        bay::PortNight::eye(m_scene->environment().exposure, m_weather, eye,
                                            settings.clouds == Clouds::Off ? 0.f : settings.cloudAdaptation);
            view.sea = [this](glm::vec2 p) { return waterAt(p); };
            std::vector<std::pair<float, bay::Port*>> order{{glm::distance(glm::vec2(eye.x, eye.z), bay::Yard::quay), nullptr}};
            for (auto& place : m_docks.all()) order.push_back({place.lampDistance(eye), &place});
            std::ranges::sort(order, {}, &std::pair<float, bay::Port*>::first);
            for (const auto& [away, place] : order) {
                place ? place->update(*m_scans, view) : m_yard.update(*m_scans, view);
                const auto& site = place ? place->site() : m_yard.site();
                view.lampSlots -= site.pools;
                view.depthSlots -= site.shadowPools;
            }
            const bay::Ships::View ships{.eye = eye, .target = camera.target, .level = m_desc.level, .pixelScale = bayView(c).pixelScale,
                                         .night = m_lampsOn, .dt = dt, .wind = [this](glm::vec3 p) { return windAt(p); }, .cut = cameraCut,
                                         .lampSlots = view.lampSlots, .mapped = view.depthSlots < slots};
            m_ships.update(*m_scans, ships, [this](glm::vec2 p) { return waterAt(p); });
            m_ships.light(*m_scene, ships);
            const auto [model, pivot] = m_yard.rope();
            m_ships.rig(*m_scans, {model, pivot}, ships);
        }
        if (m_bayStands) m_bayStands->update(bayView(c), m_weather, fresher, dt);
        if (m_bayWoods) {
            const auto& effects = c.renderer.effects();
            // Neither kind of traced sunlight meets the distant pictures. Start their ground
            // shadows at the model transition even if the ordinary frame uses shadow maps.
            m_bayWoods->update(bayView(c), effects.pathTracer || effects.sunShadows == render::SunShadows::RayTraced,
                               settings.shadowDistance);
        }
    }

    void restartStrategy(bool operation = false) {
        closeOperation();
        eachVessel([&] { setSail(false); });
        useVessel(Vessel::Cruiser);
        (void)m_scene->setParticles(m_froth, frothDesc());
        m_plane = {};
        m_vapour.clear(*m_scene);
        m_dials.reset();
        m_plane.pos = {16, -16};
        m_cockpit = false;
        m_strategy->restart();
        m_resetWaterAudio = true;
        m_trails = {};
        if (archipelago().half && !m_manualGraphics) applyDistantScenery();
        m_strategy->paused = m_freeze = false;
        sectionTime = m_clock = 0;
        m_weather.setTime(kWeatherStart);
        m_propPhase = 0;
        resetPropWash();
        for (auto& spray : m_bowSprays) spray.reset(*m_scene);
        eachVessel([&] {
            m_propPhase = 0;
            m_trailTime = -1;
            if (isYacht()) {
                m_boat.halfLength = 15.8f;
                m_boat.halfWidth = 3.04f;
                launch({18, 35}, -90, m_model);
            } else if (m_cruiser) {
                m_boat.halfLength = 4.5f;
                m_boat.halfWidth = 1.34f;
                launch({0, 0}, -116, m_model);
            } else {
                launch({6, -29}, -65, m_model);
            }
            updatePilotHull();
            m_throttle = m_rudder = 0;
        });
        m_follow = false;
        applyConditions();
        floatThings();
        updateFlight(0);
        m_strategy->track(strategyPose());
        if (operation) openOperation();
    }

    bool manualStrategy() const { return m_strategy && m_strategy->manualControl(); }
    bool ownsGamepad() const override { return m_helm && !m_strategy; }
    bool usesVerticalPad() const override { return freeHelm() && MarineHorn::available(m_cruiseIndex); }
    bool usesGKey() const override {
        return (m_helm || manualStrategy()) && (m_craft.rigged() || hasHatch());
    }
    bool ownsCameraControls() const override {
        if (m_freeFlight || m_releaseFlightKeys) return true;
        if (m_spit) return m_chart.open;
        if (m_transfer.active() || m_harbourMenu.open || m_helmConsole.modal() || showingDispatch() || atFinder() ||
            (m_helm && m_menu->open))
            return true;
        return m_strategy && (!m_strategy->manualControl() || m_strategy->transitioning() || m_menu->open);
    }

    void enter(Context& c) override {
        m_detailHud = c.detailHud;
        m_streamPass = c.renderer.addPass(PassStage::Opaque, "Aerated streams",
                                          [this, device = &c.app.device()](PassContext& context) {
                                              m_wash.draw(*device, context);
                                          });
        m_marinePass = c.renderer.addPass(PassStage::PostHdr, "Marine atmosphere",
                                         [this, device = &c.app.device()](PassContext& context) {
            const bool chase = !m_freeFlight && m_helm && m_follow && m_craft.type == FleetBoat::Thunder &&
                               !m_transfer.active() && !capsized();
            m_turboBlur.draw(*device, context, chase ? m_boostView : 0.f);
            if (m_signal.searching())
                m_beamMist.draw(*device, context, m_signal.cone);
            else
                for (const auto& cone : m_searchCones)
                    if (cone) m_beamMist.draw(*device, context, *cone);
            if (m_showBowWater) m_bowWater.draw(*device, context);
            const auto hull = m_glassRoute == airRoute ? PilotHead::cabin(m_plane.pose(m_desc.level)) : m_boat.transform;
            for (std::size_t i = 0; i < m_panes.panes.size(); ++i)
                m_glass.pane[i].frame = hull * paneOf(i).frame();
            // The pane of an open gate lies over the port wing.
            m_glass.pane[0].folded = m_panes.gate && ScreenGate::swing(screenGate().share) > .5f;
            m_glassWork.wait();
            m_glass.draw(*device, context);
        });
        m_menu->strategy = m_strategy.has_value();
        m_menu->isles = m_isles;
        m_menu->woods = m_bayStands.has_value();
        m_menu->showerChoice = BayShowers::inMenu;
#ifndef CRUISER_ISLES_ONLY
        m_menu->elsewhere = !m_menu->menuFleet && !m_spit && c.app.canRelaunch() && !c.app.scripted();
#endif
        m_menu->onCall = m_rescue.has_value();
        if (m_strategy || m_helm) startGraphics();
    }

    // The other level in a new process, which keeps the engine's own options.
    void changeLevel(Context& c) {
        std::vector<std::string> args;
        const auto old = c.app.arguments();
        for (std::size_t i = 0; i < old.size(); ++i) {
            if (old[i] == "--section" || old[i] == "--strategy-km") ++i;
            else if (!startsScene(old[i])) args.push_back(old[i]);
        }
        args.push_back(m_isles ? "--helm" : "--isles");
        if (auto r = c.app.relaunch(args); !r) log::error("cruiser", "{}", r.error());
    }
    static bool startsScene(std::string_view flag) {
        constexpr std::string_view flags[]{"--menu",   "--isles",  "--helm",  "--strategy", "--saltbay", "--saltmarsh", "--bowrider",
                                           "--spark",  "--rescue", "--angler",  "--pilot",   "--thunder", "--squall",   "--jet",
                                           "--sloop",  "--tiki",   "--fastback", "--cay172",  "--yacht",   "--yard",  "--port",
                                           "--view-daybreak"};
        return std::ranges::find(flags, flag) != std::end(flags);
    }

    void startGraphics() {
        applyDistantScenery();
        settings.shadowDistance = m_menu->shadowRange(m_cruiseShadowDistance);
        settings.sunShadows = m_menu->startWithRayShadows() ? SunShadows::RayTraced : SunShadows::ShadowMaps;
        lightLeaves();
    }
    // As far as the woods around the great bay are models. Their pictures farther off light themselves.
    void lightLeaves() {
        [&](auto& s) {
            if constexpr (requires { s.backlightRange; })
                s.backlightRange = m_isles ? 42.f + 118.f * bay::farthestEnd(m_menu->treeReach()) : 0.f;
        }(settings);
    }

    void leave(Context& c) override {
        endFreeFlight();
        m_releaseFlightKeys = false;
        c.renderer.removePass(m_marinePass);
        c.renderer.removePass(m_streamPass);
        m_marinePass = m_streamPass = {};
        m_turboBlur = {};
        m_beamMist = {};
        stopAudio(c.app.audio());
        m_menu->helmMap = nullptr;
        m_menu->helmGlass = false;
        m_helmConsole.overlay = helm::Overlay::None;
        m_helmConsole.expanded = false;
        m_helmConsole.labels = {};
        m_helmConsole.chart.clear();
        m_helmConsole.waypoint.reset();
        m_harbourMenu.open = false;
        m_menu->open = false;
        if (m_strategy) m_strategy->cancelDrag();
    }

    bool flying() const { return m_strategy ? m_strategy->flying() : m_helm && m_cruiseIndex == CruiserMenu::cay; }
    float focusScale() const override {
        if (!flying()) return 1.f;
        // Hold the normal 35-110 m range on the step. At altitude keep
        // water within about eight eye heights in focus, taper to the horizon.
        const float h = std::max(0.f, camera.eye().y - m_desc.level);
        return 1.f + glm::smoothstep(6.f, 24.f, h) * (h / 4.5f);
    }
    bool usesArrowKeys() const override { return flying() || m_car || showingDispatch(); }
    bool freeCamera() const override {
        return !showingDispatch() && (!flying() || !m_cockpit) && !m_hood && !m_riderView;
    }
    // The big cruiser's sliding roof answers to whoever stands at its wheel.
    bool hasRoofPanel() const {
        return m_cruiser && !m_craft && !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy());
    }
    // So does the top on the Jet 190's tower.
    bool hasFoldingTop() const {
        return m_craft.type == FleetBoat::Jet && !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy());
    }
    // And the walk-through gate in the windscreen of the Bowrider and the Jet 190. Where a top folds as well, the gate has
    // a key and a pad of its own.
    bool hasScreenGate() const {
        return (m_craft ? m_craft.type == FleetBoat::Jet : m_model == Vessel::Bowrider) && !m_car && !flying() && !atFinder() &&
               (!m_strategy || manualStrategy());
    }
    const ScreenGate& screenGate() const { return m_craft.type == FleetBoat::Jet ? m_craft.gate : m_launchGate; }
    ScreenGate& screenGate() { return m_craft.type == FleetBoat::Jet ? m_craft.gate : m_launchGate; }
    // The Squall 33 has a hatch in her wheelhouse roof and a searchlight on it.
    bool hasWheelhouse() const {
        return m_craft.type == FleetBoat::Squall && !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy());
    }
    // The searchlights of the Squall 33 and of Gale 38 have one switch.
    bool hasSearchlight() const {
        return hasWheelhouse() ||
               (m_craft.type == FleetBoat::Pilot && !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy()));
    }
    // Seas run over these boats, and wipers clear their windscreens (BoatGlass.h).
    bool hasWipers() const {
        return (m_craft.type == FleetBoat::Squall || m_craft.type == FleetBoat::Angler || m_craft.type == FleetBoat::Pilot ||
                hasSternDrives()) &&
               !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy());
    }
    // The open boats with a gate take the same water. Nothing wipes their glass.
    bool takesSeas() const { return hasWipers() || hasScreenGate(); }
    // A view change in the sandbox can put a different hull in the same berth before anyone takes the helm.
    int screenRoute() const { return m_craft ? aboard() : hasSternDrives() ? 0 : kBowriderRoute; }
    // The pane before whoever steers: Gale 38 has a second helm, on her flybridge.
    std::size_t mainPane() const {
        return m_glassRoute != airRoute && m_craft.type == FleetBoat::Pilot && m_riderView >= 3 ? BoatGlass::pilotUpper
                                                                                               : m_panes.main;
    }
    // The panes as they stand now.
    BoatGlass::Pane paneOf(std::size_t i) const {
        const auto& pane = m_panes.panes[i];
        return i == 0 && m_panes.gate ? BoatGlass::swung(pane, ScreenGate::pose(*m_panes.gate, screenGate().share)[0]) : pane;
    }
    ScreenWipers& wipers() { return m_craft ? m_craft.wipers : m_sportWipers; }
    const ScreenWipers& wipers() const { return m_craft ? m_craft.wipers : m_sportWipers; }
    bool hasHatch() const { return hasRoofPanel() || hasFoldingTop() || hasScreenGate() || hasWheelhouse(); }
    // The boats whose outboards tilt: the Angler, the Squall 33 and the Bowrider.
    bool hasOutboards() const { return m_craft ? m_craft.outboardCount() > 0 : m_model == Vessel::Bowrider; }
    bool hasSternDrives() const { return !m_craft && m_model == Vessel::Cruiser; }
    float sportTrim() const { return m_sportTrim.angle + TwinDrive::trimIn; }
    // Both switches share the controls. The stern drives only have running trim.
    bool hasTilt() const {
        return (hasOutboards() || hasSternDrives()) && !m_car && !flying() && !atFinder() && (!m_strategy || manualStrategy());
    }
    bool atIgnition() const {
        return (m_helm || manualStrategy()) && m_craft.type != FleetBoat::Thunder &&
               !m_car && !flying() && !atFinder() && !showingDispatch() && !capsized();
    }
    OutboardTilt& engineTilt() { return hasSternDrives() ? m_sportTrim : m_craft ? m_craft.tilt : m_launchTilt; }
    const OutboardTilt& engineTilt() const { return hasSternDrives() ? m_sportTrim : m_craft ? m_craft.tilt : m_launchTilt; }
    float tiltLimit() const {
        return hasSternDrives() ? TwinDrive::stroke : m_craft ? m_craft.tiltLimit() : OutboardTilt::rivaro.limit;
    }
    // Game simplification: a raised outboard idles once its entire propeller is clear.
    // In running trim a wave can still unload the engine and let it race.
    float outboardPower(const VesselMotion& ship) const {
        const auto& tilt = m_craft ? m_craft.tilt : m_launchTilt;
        const auto clear = [&](unsigned i) {
            return tilt.angle > OutboardTilt::trimRange && driveImmersion(ship, Vessel::Bowrider, i) == 0.f;
        };
        if (!m_craft) return clear(0) ? 0.f : launchPower();
        if (!m_craft.outboardCount()) return 1.f;
        float most = 0.f;
        for (unsigned i = 0; i < m_craft.outboardCount(); ++i)
            if (!clear(i)) most = std::max(most, m_craft.outboardPower(i));
        return most;
    }
    TiltReadout tiltReadout() const {
        if (hasSternDrives()) {
            const int running = m_keyOff ? 0 : m_starters.pending(1) ? 1 : 2;
            return {&m_sportTrim, TwinDrive::stroke, 2, running, false, TwinDrive::trimIn};
        }
        const auto engines = craftCooling();
        int running = 0;
        for (unsigned i = 0; !m_keyOff && i < engines.size(); ++i)
            if (!engines[i].stopped && !m_starters.pending(i)) ++running;
        return {&engineTilt(), tiltLimit(), int(engines.size()), running,
                std::ranges::any_of(engines, &OutboardCooling::hot), 0.f, running > 0 && outboardPower(*this) == 0.f};
    }
    // Of each outboard of the boat at hand.
    std::span<const OutboardCooling> craftCooling() const {
        return m_craft ? std::span<const OutboardCooling>(m_craft.cooling).first(m_craft.outboardCount())
                       : std::span<const OutboardCooling>(&m_launchCooling, 1);
    }
    float launchPower() const {
        return m_launchCooling.stopped ? 0.f : OutboardTilt::power(m_launchTilt.angle, m_launchCooling.hot());
    }
    static float limitedThrottle(const VesselMotion& ship, float most) {
        return ship.m_keyOff ? 0.f : glm::clamp(ship.m_throttle, -most, most);
    }
    // What the lever asks of the engines after the tilt has had its say.
    float engineDemand(const VesselMotion& ship, Vessel id) const {
        return limitedThrottle(ship, id == Vessel::Bowrider ? outboardPower(ship) : 1.f);
    }
    float engineDemand() const { return engineDemand(*this, m_model); }
    // Stations are ordered from the wheelhouse up. Mode zero is chase.
    // Each helm owns an eye on springs followed by a fixed deck overview.
    struct Overview {
        glm::vec3 eye;
        float down, field;
    };
    struct HelmViews {
        std::optional<DeckCamera::Mount> driver;
        Overview overview;
    };
    std::span<const HelmViews> helmViews() const {
        using Mount = DeckCamera::Mount;
        using V = glm::vec3;
        static const HelmViews pilot[] = {
            {Mount{HarbourBoat::pilotStation + WorkHelm::hub + V(0, .61f, .642f), 15.5f},
             {HarbourBoat::pilotOverview, 18.5f, 72.f}},
            // Clear the top rail of the deflector through the hump.
            {Mount{HarbourBoat::pilotBridge + WorkHelm::hub + V(0, .715f, .642f), 19.f},
             {HarbourBoat::bridgeOverview, 23.5f, 72.f}}};
        static const HelmViews jet[] = {{Mount{FleetBoat::jetHub + V(0, .744f, .593f), 19.f},
                                         {{0, 1.758f, .42f}, 28.f, 80.f}}};
        static const HelmViews angler[] = {{Mount{HarbourBoat::anglerStation + WorkHelm::hub + V(0, .655f, .43f), 18.f},
                                            {{0, 2.025f, 1.40f}, 19.f, 76.f}}};
        static const HelmViews spark[] = {{Mount{{0, 1.12f, .40f}, 22.f}, {{0, 1.45f, .75f}, 24.f, 70.f}}};
        static const HelmViews sloop[] = {{Mount{{.75f, 1.64f, 2.65f}, 8.f}, {{0, 1.9f, 3.2f}, 12.f, 73.f}}};
        static const HelmViews tiki[] = {{Mount{{1.02f, 1.99f, 2.64f}, 8.f}, {{0, 2.2f, 3.3f}, 12.f, 73.f}}};
        static const HelmViews thunder[] = {{std::nullopt, {{0, 2.43f, 1.025f}, 8.f, 69.f}}};
        static const HelmViews squall[] = {{Mount{Rib::eye, 17.f}, {Rib::overview, 14.f, 76.f}}};
        static const HelmViews yacht[] = {{Mount{{0, 6.615f, -2.36f}, 12.f}, {{0, 6.80f, -2.15f}, 20.f, 76.f}}};
        static const HelmViews express[] = {{Mount{HelmStation::express.hub + V(0, .56f, .48f), 14.f},
                                             {{0, 2.14f, .468f}, 14.f, 73.f}}};
        static const HelmViews bow[] = {{Mount{Bowrider::hub + V(0, .56f, .53f), 18.f}, {{0, 1.54f, .30f}, 21.f, 76.f}}};
        switch (m_craft.type) {
        case FleetBoat::Jet: return jet;
        case FleetBoat::Angler: return angler;
        case FleetBoat::Pilot: return pilot;
        case FleetBoat::Spark: return spark;
        case FleetBoat::Sloop: return sloop;
        case FleetBoat::Tiki: return tiki;
        case FleetBoat::Thunder: return thunder;
        case FleetBoat::Squall: return squall;
        case FleetBoat::None: break;
        }
        if (isYacht()) return yacht;
        if (m_cruiser) return express;
        return bow;
    }
    int riderViews() const {
        if (!m_helm || m_strategy || flying() || m_car || showingDispatch()) return 0;
        int count = 0;
        for (const auto& seat : helmViews()) count += seat.driver ? 2 : 1;
        return count;
    }

    struct Seat {
        int station = 0;
        bool driver = false;
    };
    Seat riderSeat() const {
        int index = 0, mode = m_riderView;
        if (mode > 0) {
            for (const auto& seat : helmViews()) {
                ++index;
                if (seat.driver && !--mode) return {index, true};
                if (!--mode) return {index, false};
            }
        }
        return {};
    }
    bool pilotLowerHelm() const { return m_craft.type == FleetBoat::Pilot && riderSeat().station == 1; }

    struct HelmPads {
        std::array<glm::vec2, Count> centres;
        float radius;
        bool aircraft, rig, rider, thunder, cover, screen, tilt, ignition, lines, search, anchor, wipers;
        bool used(int i) const {
            return i < NoseUp || (aircraft && i < Canvas) || (rig && i >= Canvas && i <= SheetOut) ||
                   (rider && i == ViewPad) || (thunder && i == Turbo) || (cover && i == Hatch) ||
                   (screen && i == ScreenPad) || (tilt && (i == SheetIn || i == SheetOut)) ||
                   (ignition && i == Ignition) || (lines && i == MoorPad) || (search && i == LampPad) || (anchor && i == AnchorPad) ||
                   (wipers && i == WiperPad);
        }
        explicit HelmPads(app::WindowRect area, bool flight, const FleetBoat& craft, bool onboard, bool rescue,
                          bool overhead, bool both, bool outboards, bool key, bool tie, bool beam, bool tackle, bool wiped)
            : aircraft(flight), rig(craft.rigged()), rider(onboard), thunder(craft.type == FleetBoat::Thunder),
              cover(overhead), screen(both), tilt(outboards), ignition(key), lines(tie), search(beam), anchor(tackle), wipers(wiped) {
            radius = hud::padRadius(glm::vec2(area.width, area.height));
            const float edge = radius + 14, x = float(area.x) + edge, right = float(area.x + area.width) - edge;
            const float y = float(area.y + area.height) - edge, top = float(area.y) + 0.87f * edge;
            const float gap = hud::padSpacing(radius);
            centres[Left] = {x, y};
            centres[Right] = {x + gap, y};
            centres[Chase] = {right, top};
            centres[Pause] = {x, top};
            centres[Ignition] = {right - gap, top};
            if (!aircraft) {
                centres[MoorPad] = {right - gap, y};
                if (thunder) centres[Turbo] = {right, y - 2 * gap};
                if (cover) centres[Hatch] = {x, y - (tilt ? 2 : 1) * gap};
                if (screen) centres[ScreenPad] = {x, y - 2 * gap};
                if (search) centres[LampPad] = {x + gap, y - 2 * gap};
                if (anchor) centres[AnchorPad] = {right - gap, y - gap};
                if (wipers) centres[WiperPad] = {right - gap, y - 2 * gap};
                // Rigged boats use the left pads above the rudder to ease the sheets, the Angler to tilt her engines.
                if (rider)
                    centres[ViewPad] = rescue || rig || tilt ? glm::vec2(right, y - 2 * gap) : glm::vec2(x + gap, y - gap);
                if (rig) centres[Canvas] = {x, y - 2 * gap};
                if (rig || tilt) {
                    centres[SheetIn] = {x, y - gap};
                    centres[SheetOut] = {x + gap, y - gap};
                }
                centres[Ahead] = {right, y - gap};
                centres[Reverse] = {right, y};
                return;
            }
            // Left thumb controls power and roll. Right thumb controls pitch and yaw.
            centres[Reverse] = {x, y - gap};
            centres[Ahead] = {x + gap, y - gap};
            centres[Flaps] = {x, y - 2 * gap};
            centres[ViewPad] = {x + gap, y - 2 * gap};
            const float pitchX = right - .5f * gap;
            centres[RudderLeft] = {right - gap, y - 2 * gap};
            centres[RudderRight] = {right, y - 2 * gap};
            // Push forward to lower the nose, pull back to raise it.
            centres[NoseDown] = {pitchX, y - gap};
            centres[NoseUp] = {pitchX, y};
        }
        Pad hit(glm::vec2 p) const {
            for (int i = 0; i < Count; ++i)
                if (used(i) && glm::distance(p, centres[std::size_t(i)]) <= radius * 1.14f) return Pad(i);
            return Count;
        }
    };
    HelmPads helmPads(const app::App& app) const {
        return HelmPads(app.safeArea(), flying(), m_craft, riderViews() > 0, m_rescue.has_value(), hasHatch(),
                        hasFoldingTop() && hasScreenGate(), hasTilt(), flying() ? !m_plane.grounded : atIgnition(),
                        madeFast() || berthAlongside().has_value(), hasSearchlight() && !m_rescue, hasAnchor(), hasWipers());
    }
    MarineHorn m_horn;
    bool m_hornPressed = false, m_zoomingOut = false;
    helm::Console m_helmConsole;
    std::vector<helm::Contact> m_contacts;

    bool freeHelm() const {
        return m_helm && !m_strategy && !m_rescue && !m_spit && !m_freeFlight && !m_surveyCamera &&
               !m_transfer.active();
    }
    std::string_view craftName(int route) const {
        if (route <= 4) return "Sport Cruiser";
        if (route == 6) return "Motor Yacht";
        if (route == CruiserMenu::angler) return "Angler 28";
        return m_menu->routeName(route);
    }
    helm::Equipment equipment() const {
        using kit::Icon;
        helm::Equipment gear;
        gear.aircraft = flying();
        gear.boat = !gear.aircraft && !m_car;
        gear.throttle = gear.boat ? engineDemand() : gear.aircraft ? m_plane.throttle : m_driveInput.pedal;
        gear.fleet = m_harbour;
        gear.view = riderViews() > 0 || gear.aircraft || m_car;
        if (gear.aircraft) {
            if (!m_plane.grounded) gear.add(Ignition, Icon::Propeller, "Engine", m_plane.ignition);
            gear.add(Flaps, Icon::Flight, "Flaps", m_plane.flap > 0, std::format("{:.0f}°", m_plane.flap));
            gear.add(RudderLeft, Icon::Rudder, "Rudder", false);
        } else if (gear.boat) {
            gear.rig = m_craft.rigged();
            gear.turbo = m_craft.type == FleetBoat::Thunder;
            if (atIgnition()) {
                const auto n = engineCount(m_model);
                const auto name = hasOutboards() ? n == 3   ? "Outboards ×3"
                                                   : n == 2 ? "Outboards ×2"
                                                            : "Outboard"
                                  : gear.rig     ? "Auxiliary"
                                  : n == 1       ? "Engine"
                                                 : "Engines ×2";
                const bool jet = m_craft.type == FleetBoat::Jet || m_craft.type == FleetBoat::Spark;
                gear.add(Ignition, hasOutboards() || gear.rig ? Icon::Motor : jet ? Icon::Jet : Icon::Engine,
                         name, !m_keyOff);
            }
            if (hasTilt()) {
                const auto t = tiltReadout();
                const auto angle = glm::degrees(t.tilt->angle + t.lower);
                gear.add(SheetIn, Icon::Tilt, hasSternDrives() ? "Trim" : "Tilt", false,
                         !hasSternDrives()        ? std::format("{:.1f}", t.gauge())
                         : std::abs(angle) < .05f ? "0.0°"
                                                  : std::format("{:+.1f}°", angle));
            }
            if (gear.rig) gear.add(Canvas, Icon::Mainsail, "Sails", m_craft.control.canvas > 0);
            if (hasRoofPanel()) gear.add(Hatch, m_roof.open ? Icon::RoofClose : Icon::Roof, "Sliding roof", m_roof.open);
            if (hasWheelhouse()) gear.add(Hatch, Icon::Hatch, "Roof hatch", m_craft.hatch.open);
            if (hasFoldingTop())
                gear.add(Hatch, m_craft.bimini.open ? Icon::BiminiFold : Icon::Bimini, "Bimini top", m_craft.bimini.open);
            if (hasScreenGate())
                gear.add(hasFoldingTop() ? ScreenPad : Hatch, Icon::Door, "Windscreen gate", screenGate().open);
            if (hasWipers())
                gear.add(WiperPad, Icon::Wiper, "Wipers", wipers().pace != ScreenWipers::Off, ScreenWipers::names[wipers().pace]);
            if (hasSearchlight()) gear.add(LampPad, Icon::Beam, "Searchlight", m_craft.lamps.search);
            if (hasAnchor()) gear.add(AnchorPad, Icon::Anchor, "Anchor", m_craft.anchor.down);
            if (madeFast() || berthAlongside())
                gear.add(MoorPad, Icon::Cleat, "Mooring", madeFast(), madeFast() ? "Cast off" : "Make fast");
            if (MarineHorn::available(m_cruiseIndex))
                gear.add(Horn, Icon::Horn, "Horn", m_horn.held, m_horn.held ? "On" : "Sound");
        }
        return gear;
    }

    std::string helmNotice() const {
        if (capsized()) return "Capsized   /   Drive off";
        if (m_startInGear && m_keyOff) return "Release throttle to start";
        if (hasTilt()) {
            const auto trim = tiltReadout();
            if (trim.hot) return "No cooling water";
            if (trim.idleOnly) return "Idle only";
            if (!m_keyOff && trim.running < trim.engines)
                return std::format("{} of {} running", trim.running, trim.engines);
        }
        if (hasScreenGate() && (screenGate().moving() || screenGate().open)) {
            if (!screenGate().moving()) return "Windscreen gate open";
            return screenGate().open ? "Gate opening" : "Gate closing";
        }
        if (hasAnchor()) {
            if (m_anchorRefused > 0)
                return anchorNote() == AnchorNote::Deep ? "Too deep to anchor" : "Slow down to anchor";
            const auto& anchor = m_craft.anchor;
            if (!anchor.stowed()) return anchor.set ? "At anchor" : anchor.down ? "Lowering anchor" : "Raising anchor";
        }
        if (hasWheelhouse() && m_craft.hatch.moving()) return m_craft.hatch.open ? "Hatch opening" : "Hatch closing";
        if (hasRoofPanel() && m_roof.moving()) return m_roof.open ? "Roof opening" : "Roof closing";
        if (hasFoldingTop() && m_craft.bimini.moving()) return m_craft.bimini.open ? "Top unfolding" : "Top folding";
        if (madeFast()) return "Moored";
        return {};
    }

    void drawNavigation(Context& c, const helm::Paint& p, const helm::Console::Layout& l, float bearing) {
        using Kind = helm::Kind;
        const auto mode = m_helmConsole.overlay;
        const bool radar = mode == helm::Overlay::Radar, chart = mode == helm::Overlay::Map;
        const bool normal = mode == helm::Overlay::None;
        if (!normal && !radar && !chart) return;
        const auto own = m_boat.position;
        const auto project = [&](glm::vec2 at, float height) {
            return camera.project({at.x, m_desc.level + height, at.y}, p.c.window());
        };
        m_contacts.clear();
        auto& labels = m_helmConsole.labels;
        const bool showLabels = normal && m_helmConsole.showMarkers && m_helmConsole.density != helm::Density::Minimal;
        if (normal && !showLabels) labels = {};
        // Count the original berths, even the ones temporarily hidden or occupied by the player.
        unsigned slot = 0;
        const auto contact = [&](glm::vec2 at, float heading, Kind kind, std::string_view name, float height) {
            std::optional<glm::vec2> label;
            if (showLabels && kind != Kind::Light && kind != Kind::Aircraft && !name.empty() &&
                glm::distance(own, at) < (labels.find(slot) ? 800.f : 780.f))
                label = project(at, height);
            m_contacts.push_back({at, heading, label, kind, name, label ? slot : 0});
        };
        if (m_harbour && !solo()) {
            for (const auto& b : m_moorings) {
                ++slot;
                if (b.route == aboard()) continue;
                const auto type = b.route == CruiserMenu::sloop || b.route == CruiserMenu::tiki ? Kind::Sail
                                  : b.route == CruiserMenu::cay                                 ? Kind::Aircraft
                                                                                                : Kind::Boat;
                contact(b.at, -b.yaw, type, craftName(b.route), 2.f);
            }
        }
        for (const auto& a : m_fleet) {
            ++slot;
            if (a.rise > 0 || (a.route >= 0 && (m_harbour || solo()))) continue;
            const auto name = a.type == HarbourBoat::Angler  ? "Angler 28"
                              : a.type == HarbourBoat::Pilot ? "Gale 38"
                                                             : "Motor Yacht";
            contact(a.boat.position, -glm::degrees(a.boat.yaw), Kind::Boat, name, 2.f);
        }
        for (const auto& pier : m_yardSport) {
            ++slot;
            if (pier.rise == 0)
                contact(pier.boat.position, -glm::degrees(pier.boat.yaw), Kind::Boat, "Sport Cruiser", 2.f);
        }
        for (const auto& ship : m_ships.all()) {
            ++slot;
            if (!ship.present) continue;
            // From close by her name hangs over her side, from across the bay over her funnel.
            contact(ship.at, -glm::degrees(ship.yaw), Kind::Ship, ship.name(), std::min(.2f * ship.hull->length, 4.f + .05f * glm::distance(own, ship.at)));
            m_contacts.back().half = .5f * glm::vec2(ship.hull->beam, ship.hull->length);
        }
        if (m_survey || !m_isles)
            contact({m_lightBase.x, m_lightBase.z}, 0, Kind::Light, "Lighthouse",
                    m_lightBase.y - m_desc.level + LightStation::focus);
        for (std::size_t i = 0; i < m_buoys.size(); i++) {
            const auto lamp = std::ranges::find(m_markLamps, i, &MarkLamp::buoy);
            const bool red = lamp == m_markLamps.end() || lamp->colour.r > lamp->colour.g;
            contact(m_buoys[i].position, 0, red ? Kind::RedBuoy : Kind::Buoy, {}, 0);
        }
        // A new boat needs to be appreciably closer to displace a visible label.
        // The plot and radar still use the true positions and ranges.
        if (showLabels)
            std::ranges::sort(m_contacts, {}, [&](const auto& a) {
                if (!a.screen) return 1000.f;
                return glm::distance(a.at, own) * (labels.find(a.slot) ? .9f : 1.f);
            });
        auto& map = m_helmConsole.chart;
        map.device = &c.app.device();
        map.locate(own, bool(m_survey), l.chips && !radar);
        const auto depth = [&](glm::vec2 at) { return m_desc.level - bottomAt(at); };
        const auto target = m_helmConsole.waypoint;
        const helm::Navigation nav{.at = own,
                                   .heading = bearing,
                                   .contacts = m_contacts,
                                   .waypoint = target,
                                   .waypointScreen =
                                       target && m_helmConsole.showWaypoint ? project(*target, 1.f) : std::nullopt,
                                   .range = 300,
                                   .chart = &map,
                                   .seconds = float(m_clock)};
        if (chart) {
            const auto mouse = l.phone ? glm::vec2(-1) : c.app.input().mousePosition();
            if (m_helmConsole.page.ready(m_helmConsole.scene)) m_menu->helmMap = &m_helmConsole.page;
            m_helmConsole.mapControls(p, l, nav, craftName(m_cruiseIndex), mouse);
            return;
        }
        const auto density = l.chips ? helm::Density::Minimal : m_helmConsole.density;
        if (normal && (m_helmConsole.showMarkers || (target && m_helmConsole.showWaypoint))) {
            auto field = l.safe.grown(8 * -p.u);
            field.min.y = l.header.bottom + (l.phone ? 54 : 0) * p.u;
            if (l.phone && l.pads[Map].size().x > 0) field.min.y = l.pads[Map].max.y + 6 * p.u;
            if (l.panel.size().x > 0 && m_helmConsole.expanded) field.max.x = l.panel.min.x - 6 * p.u;
            field.max.y -= (l.phone ? l.tall ? 208 : 114 : 122) * p.u;
            labels.draw(p, field, nav, m_helmConsole.density, l.phone);
        }
        if (normal && l.pads[Map].size().x > 0) map.draw(p, l.pads[Map], nav, depth, density);
        if (radar || (normal && l.pads[Radar].size().x > 0)) {
            const auto box = radar ? l.plot : l.pads[Radar];
            if (radar || (!l.chips && !m_helmConsole.showMap)) map.survey(box, depth);
            helm::radar(p, box, nav, radar ? helm::Density::Full : density);
        }
    }

    void drawConsole(Context& c) {
        const auto gear = equipment();
        const helm::Console::Layout l(c.app, m_helmConsole, gear);
        auto canvas = ui::Canvas::screen(c.app);
        m_menu->helmGlass = true;
        if (!m_menu->glass.prepare(c.app.device(), canvas.window(), l.u)) m_menu->glass.clear();
        const helm::Paint paint{canvas, m_menu->hudFont(), l.u, m_menu->glass};
        const auto mouse = l.phone ? glm::vec2(-1) : c.app.input().mousePosition();
        const auto pos = gear.aircraft ? m_plane.pos : m_boat.position;
        const auto wind = m_car
                              ? glm::vec3{}
                              : windAt({pos.x, m_desc.level + 10.f + (gear.aircraft ? m_plane.altitude : 0.f), pos.y});
        const float bearing = gear.aircraft ? m_plane.heading() : -glm::degrees(m_boat.yaw);
        const auto type = gear.aircraft ? helm::Vehicle::Air
                          : m_car       ? helm::Vehicle::Road
                          : gear.rig    ? helm::Vehicle::Sail
                                        : helm::Vehicle::Power;
        const auto windSpeed = glm::length(glm::vec2(wind.x, wind.z));
        const helm::HeaderData data{craftName(m_cruiseIndex),
                                    kSkies[std::size_t(m_sky)].name,
                                    type,
                                    bearing,
                                    windSpeed,
                                    glm::degrees(std::atan2(wind.x, -wind.z)),
                                    timeOfDay(),
                                    m_night || m_elevation < 0,
                                    gear.fleet};
        if (!m_helmConsole.modal()) {
            auto& blur = m_menu->glass.helmHeader(c.app.device(), canvas, l.header.bottom + 20 * l.u, l.u);
            l.header.draw(paint, data, blur, mouse);
        }
        if (m_helmConsole.modal()) {
            if (m_helmConsole.overlay != helm::Overlay::Map) m_helmConsole.dialog(paint, l, gear, mouse);
            if (gear.boat) drawNavigation(c, paint, l, bearing);
            return;
        }
        helm::Meters meters{.phone = l.phone,
                            .portrait = l.tall,
                            .plane = gear.aircraft ? &m_plane : nullptr,
                            .ready = m_planeReady,
                            .car = m_car ? &m_car->read() : nullptr};
        meters.throttle = gear.throttle;
        if (gear.boat) {
            drawNavigation(c, paint, l, bearing);
            const auto& pose = m_boat.transform;
            meters.speed = m_boatSpeed;
            meters.roll = glm::degrees(std::atan2(pose[0].y, pose[1].y));
            meters.helm = m_rudder;
            meters.depth = m_desc.level + waterAt(m_boat.position) - bottomAt(m_boat.position);
            meters.wind = windSpeed;
            meters.engines = int(engineCount(m_model));
            for (int i = 0; i < meters.engines; i++) meters.rpm[i] = m_revs.figure[i];
            if (meters.engines) meters.maxRpm = engineDemand(*this, m_model, 0).rated;
            if (gear.turbo) meters.boost = m_craft.boost;
            if (gear.rig && !m_craft.dynamics.sails.empty()) {
                meters.sail = true;
                meters.raised = m_craft.control.canvas > 0;
                const auto& sail = m_craft.dynamics.sails.front();
                meters.sheet = glm::degrees(std::abs(sail.sheet));
                meters.limit = glm::degrees(sail.maxSheet);
            }
        }
        m_helmConsole.readings = helm::drawMeters(paint, l.meters, m_helmConsole.density, meters, m_detailHud);
        const auto message = gear.boat ? helmNotice() : std::string{};
        if (!message.empty()) {
            const glm::vec2 at(l.meters.center().x, m_helmConsole.readings.primary.min.y - 23 * l.u);
            const auto bounds = ui::Rect::around(at, {paint.width(14, message) + 28 * l.u, 32 * l.u});
            paint.panel(bounds, 10);
            paint.text(at, 14, helm::gold, message, .5f);
        }
        if (m_detailHud && !c.app.deterministic() && c.app.stats().fps > 0) {
            const auto label =
                std::format("{:.0f} FPS{}{}", c.app.stats().fps,
                            c.renderer.effects().sunShadows == render::SunShadows::RayTraced ? "  RT" : "",
                            waterRaysActive(m_stats) ? "  RT water" : "");
            hud::text(canvas, paint.font, {l.safe.center().x, l.header.bottom + 18 * l.u}, 16 * l.u, hud::paper, label);
        }
        m_helmConsole.controls(paint, l, gear, m_pressedPads, mouse);
    }

    EngineMenu m_engineMenu;
    bool showEngineMenu() const {
        return m_helmHud && atIgnition() && !m_surveyCamera && !m_freeFlight && !m_transfer.active() &&
               !m_logbook.opened && !m_menu->open && !m_harbourMenu.open;
    }
    EngineMenu::Layout engineLayout(const app::App& app) const {
        return {app, m_engineMenu.open, hasTilt(), manualStrategy(), m_rescue.has_value()};
    }
    bool controlTouch(const app::App& app) const override {
        if (!m_helm && !manualStrategy()) return m_strategy.has_value();
        if (showingDispatch() || atFinder() || m_transfer.active() ||
            (m_harbour && !m_rescue && m_harbourMenu.hit(app, m_menu->pointer, !freeHelm() && !app.scripted())))
            return true;
        if (m_menu->open) return true;
        if (freeHelm() && m_helmHud)
            return m_helmConsole.covers(app, m_menu->pointer, {app, m_helmConsole, equipment()});
        if (showEngineMenu() && m_engineMenu.hit(app, engineLayout(app))) return true;
        const auto pads = helmPads(app);
        const auto press = m_menu->pointer.press(app);
        if ((press && pads.hit(*press) == Pause) || pads.hit(app.input().mousePosition()) == Pause) return true;
        for (const auto& finger : app.input().fingers())
            if (pads.hit(finger.position) != Count) return true;
        return false;
    }
    void playControls(Context& c) override {
#ifdef CRUISER_STUDIO
        if (c.app.scripted()) return;
#endif
        if (m_spit) {
            if (m_chart.open) m_chart.draw(c.app, m_menu->hudFont(), camera);
            return;
        }
        if (m_surveyCamera || (!m_helm && !m_strategy) || m_transfer.active()) return;
        if (m_freeFlight && !m_menu->open) return;
        if (m_harbour && !m_rescue && !m_menu->open) {
            m_harbourMenu.draw(c.app, m_menu->glass, m_menu->hudFont(), m_cruiseIndex,
                               !freeHelm() && !c.app.scripted() && !c.panelsVisible);
            if (m_harbourMenu.open) {
                m_menu->helmGlass = true;
                return;
            }
        }
        const bool rayActive = c.renderer.effects().sunShadows == render::SunShadows::RayTraced;
        if (m_menu->open) {
            m_menu->draw(c.app, m_cruiseIndex,
                         m_car      ? m_car->read().speed
                         : flying() ? m_plane.speed
                                    : m_boatSpeed,
                         timeOfDay(), kSkies[std::size_t(m_sky)].name, rayActive, waterRaysActive(m_stats),
                         c.renderer.effects().indirectLight, m_current,
                         manualStrategy(), m_strategy && flying());
            return;
        }
        if (m_strategy && !manualStrategy()) {
            if (!c.panelsVisible) m_strategy->draw(c, m_clock);
            return;
        }
        if (m_rescue) {
            if (m_logbook.opened) {
                m_logbook.draw(c.app, m_menu->hudFont(), *m_rescue, m_sounder.piers, m_desc.level, seaFloor);
                return;
            }
            const auto target = m_rescue->objective();
            const auto marker = camera.project({target.x, m_desc.level + (m_rescue->inbound() ? 2.f : 5.2f), target.y},
                                               {float(c.app.windowWidth()), float(c.app.windowHeight())});
            if (atFinder()) {
                rescue::surveyDisplay(c.app, m_menu->hudFont(), *m_rescue, m_plane.altitude, m_plane.heading(),
                                      pilotLight(c.app));
            } else if (m_rescue->running()) {
                m_sounder.survey(m_rescue->player.at, seaFloor);
                m_sounder.waterline = m_desc.level;
                m_sounder.speed = m_boatSpeed;
                m_sounder.throttle = m_throttle;
                m_sounder.helm = m_rudder;
                m_sounder.atWheel = m_riderView != 0;
                m_sounder.contacts.clear();
                for (const auto& b : m_moorings)
                    if (b.route != 0 && b.route != CruiserMenu::pilot && !(b.route == 7 && m_rescue->patrol()))
                        m_sounder.contacts.push_back(b.at);
                for (const auto& a : m_fleet)
                    if (a.route < 0) m_sounder.contacts.push_back(a.boat.position);
            }
            if (!atFinder())
                rescue::draw(c.app, m_menu->hudFont(), *m_rescue, m_radio.best[m_rescue->index],
                             m_sounder, marker, float(m_clock));
            if (showingDispatch()) return;
        }
        // Paired script captures can isolate the instrument ink without
        // changing simulation time, camera tracking or control input.
        if (!m_helmHud && c.app.scripted()) return;
        if (freeHelm()) return drawConsole(c);
        const auto pads = helmPads(c.app);
        auto* draw = ImGui::GetForegroundDrawList();

        auto overlay = ui::Canvas::screen(c.app);
        const auto font = m_menu->hudFont();
        const auto area = c.app.safeArea();
        const bool mobile = c.app.mobile();
        const float u = hud::instrumentScale(area.height);
        const float margin = 24 * u;
        const float centreX = area.x + area.width * .5f;
        const float right = area.x + area.width - margin, bottom = area.y + area.height - margin;
        const bool panel = showEngineMenu();
        const bool expanded = panel && m_engineMenu.open;
        if (pads.lines && !mobile && !expanded) {
            const bool pad = c.app.input().gamepadConnected();
            hud::text(overlay, font, {centreX, pads.centres[Pause].y + 27 * u}, 16.f * u, hud::paper,
                      madeFast() ? (pad ? "K / A   Cast off" : "K   Cast off")
                                 : (pad ? "K / A   Make fast" : "K   Make fast"));
        }
        if (atIgnition() && !expanded && (m_keyOff || (!mobile && !m_riderView && !m_rescue && std::abs(m_boatSpeed) < 1.f))) {
            const bool many = engineCount(m_model) > 1;
            const auto hint = !m_keyOff ? (many ? "I   Stop engines" : "I   Stop engine")
                            : m_startInGear ? "Release throttle to start"
                            : mobile ? (many ? "Engines off" : "Engine off")
                            : many ? "Engines off     I   Start" : "Engine off     I   Start";
            hud::text(overlay, font, {centreX, pads.centres[Pause].y}, 16.f * u,
                      m_keyOff ? hud::warm : hud::paper, hint);
        }
        // Keep projected rescue labels off the controls that are actually
        // visible, including the stacked flight instruments on tall phones.
        std::array<ui::Rect, Count + 3> reserved;
        std::size_t used = 0;
        const auto trim = hasTilt() ? tiltReadout() : TiltReadout{};
        if (panel) {
            const auto layout = engineLayout(c.app);
            std::string warning;
            if (m_keyOff && m_startInGear) warning = "Release throttle";
            else if (trim.hot) warning = "No cooling water";
            else if (!m_keyOff && trim.running < trim.engines)
                warning = std::format("{} of {} running", trim.running, trim.engines);
            else if (trim.idleOnly) warning = "Idle only";
            m_engineMenu.draw(c.app, overlay, font, layout, engineCount(m_model) > 1, !m_keyOff, trim, warning);
            reserved[used++] = layout.panel;
        }
        if (!m_rescue && m_detailHud && !c.app.deterministic() && c.app.stats().fps > 0.0) {
            const auto pause = pads.centres[Pause];
            auto p = pause + glm::vec2(pads.radius + 10, 0);
            auto label = std::format("{:.0f} FPS", c.app.stats().fps);
            const auto modes =
                std::format("{}{}", rayActive ? "  RT" : "", waterRaysActive(m_stats) ? "  RT water" : "");
            const float size = 15.5f * u;
            const auto measure = [&](std::string_view s) { return overlay.measure({.font = font, .size = size}, s); };
            const bool overhead = flying() && m_cockpit;
            const float limit = overhead     ? centreX - 136.f * hud::flightScale(overlay.safe().size())
                                : m_strategy ? centreX - 100.f * u
                                             : right - 70.f;
            if (p.x + measure(label + modes).x < limit)
                label += modes;
            else if (p.x + measure(label).x >= limit) {
                // In portrait, the speed and heading sit almost under the
                // pause icon. Use the clear margin beside the power row.
                p.x = area.x + 8;
                p.y = overhead && p.x + measure(label).x >= limit
                          ? area.y + (hud::horizonY(m_strategy && m_strategy->mission) + 52.f) *
                                         hud::flightScale(overlay.safe().size())
                          : pause.y + pads.radius + 16.f;
            }
            hud::text(overlay, font, p, size, hud::paper, label, 0);
            const auto bounds = measure(label);
            reserved[used++] = ui::Rect::at({p.x, p.y - bounds.y * .5f}, bounds);
        }

        // Use the rendered pads' extents, including the second column on
        // the left. If the centre gap is too narrow, lift the entire group
        // above the top row instead of clamping its scale into a button.
        auto instruments = [&](float width, float rightOffset, bool overhead = false) {
            const float edge = pads.centres[Right].x - area.x + pads.radius + 7.f;
            const float gap = area.width - 2.f * edge;
            const bool stack = mobile && !overhead && gap < .92f * width && area.height > 340;
            const float span = mobile && !stack && !overhead ? gap : area.width - 20.f;
            const float scale = overhead ? hud::flightScale(glm::vec2(area.width, area.height))
                                         : std::min(u, std::max(1.f, span) / width);
            const float x = mobile || overhead ? centreX : right - rightOffset * scale;
            float y = overhead ? area.y + hud::horizonY(m_strategy && m_strategy->mission) * scale : bottom;
            if (stack) {
                // On an outboard boat the tilt pads move POV one row up.
                // Follow the highest fitted control on either side, including
                // the separate gate switch on the Jet 190.
                y = pads.centres[pads.aircraft ? Flaps : Ahead].y;
                if (!pads.aircraft) {
                    for (auto pad : {ViewPad, Hatch, ScreenPad, LampPad, WiperPad, Canvas, Turbo})
                        if (pads.used(pad)) y = std::min(y, pads.centres[pad].y);
                }
                y -= pads.radius + 10.f;
            }
            return hud::Readout{overlay, font, {x, y}, scale};
        };
        if (m_car) driveDisplay(instruments(222, 110), mobile);
        if (flying()) {
            auto display = instruments(hud::flightWidth, hud::flightWidth * .5f, m_cockpit);
            if (!m_cockpit) display.anchor.y -= 34.f * display.u;
            flightDisplay(m_plane, display, mobile, m_cockpit, m_planeReady, m_detailHud);
            const float extra = (m_detailHud ? 101.f : 61.f) + (!m_plane.ignition || m_plane.cranking() ? 20.f : 0.f);
            reserved[used++] = {display.at(-132, m_cockpit ? -34 : -extra), display.at(132, m_cockpit ? extra : 37)};
        }
        const bool passenger = m_craft.type == FleetBoat::Thunder || m_craft.rigged(); // no instruments on board
        if (!m_rescue && !m_car && !flying() && (!m_riderView || passenger)) {
            const auto& pose = m_boat.transform;
            const float roll = glm::degrees(std::atan2(pose[0].y, pose[1].y));
            auto display = instruments(252, 112);
            helmDisplay(display, m_boatSpeed, m_boat.yaw, roll, m_rudder, engineDemand(), capsized(), m_craft,
                        hasRoofPanel() ? &m_roof : nullptr, hasScreenGate() ? &screenGate() : nullptr,
                        expanded ? TiltReadout{} : trim,
                        anchorNote() == AnchorNote::None || m_anchorRefused > 0 ? anchorNote() : AnchorNote::Quiet, mobile,
                        m_detailHud);
            reserved[used++] = {display.at(-126, -70), display.at(126, 5)};
        }
        if (m_strategy && !c.panelsVisible) {
            for (int i = 0; i < Count; ++i) {
                if (!pads.used(i) || (!mobile && i != Pause)) continue;
                reserved[used++] = ui::Rect::around(pads.centres[i], glm::vec2(2.2f * pads.radius));
            }
            m_strategy->draw(c, m_clock, std::span(reserved).first(used));
        }
        for (std::size_t i = 0; i < Count; ++i) {
            if (!pads.used(int(i))) continue;
            if ((!c.app.mobile() || atFinder()) && i != Pause) continue;
            const auto p = pads.centres[i];
            const float r = pads.radius * (i < Chase ? 1.f : 0.80f);
            const auto tint = m_pressedPads[i] ? hud::sea : ui::rgb(0xffffff, i == Pause ? .96f : 1.f);
            if (mobile) {
                if (m_pressedPads[i]) overlay.circle(p, r, ui::rgb(0x60efc5, .21f));
                overlay.ring(p, r, ui::rgb(0x07141b, .88f), 4.85f);
                overlay.ring(p, r, m_pressedPads[i] ? hud::sea : ui::rgb(0xffffff, .97f), 2.f);
            }
            auto label = [&](std::string_view text) {
                constexpr float size = 19.f;
                const float advance = overlay.measure({.font = font, .size = size}, text).x;
                const float fit = std::min(1.f, 1.57f * r / std::max(1.f, advance));
                hud::text(overlay, font, p, size * fit, tint, text);
            };
            const bool pedal = i == RudderLeft || i == RudderRight;
            if (i == MoorPad) {
                label(madeFast() ? "CAST" : "TIE");
            } else if (i == Ignition) {
                label((pads.aircraft ? m_plane.ignition : !m_keyOff) ? "STOP" : "START");
            } else if (i == Turbo) {
                label("TURBO");
            } else if (i == Hatch) {
                label(hasWheelhouse() ? "HATCH" : m_craft ? "TOP" : hasScreenGate() ? "GATE" : "ROOF");
            } else if (i == LampPad) {
                label("LIGHT");
            } else if (i == AnchorPad) {
                label("ANCHOR");
            } else if (i == WiperPad) {
                label("WIPE");
                if (wipers().pace != ScreenWipers::Off)
                    hud::text(overlay, font, p + glm::vec2(0, .62f * r), 13.f, tint, ScreenWipers::names[wipers().pace]);
            } else if (i == ScreenPad) {
                label("GATE");
            } else if (pads.tilt && i >= SheetIn) {
                label(i == SheetIn ? "DN" : "UP");
                if (i == SheetOut) {
                    const auto mid = (pads.centres[SheetIn] + p) * .5f;
                    hud::text(overlay, font, mid - glm::vec2(0, .88f * r), 16.f, tint, hasSternDrives() ? "TRIM" : "ENG");
                }
            } else if (i >= Canvas) {
                label(i == Canvas ? (m_craft.control.canvas > 0 ? "LOW" : "UP") : i == SheetIn ? "IN" : "OUT");
            } else if (pads.aircraft && (i == Ahead || i == Reverse)) {
                label(i == Ahead ? "T+" : "T-");
            } else if (i >= NoseUp && !pedal) {
                label(i == NoseUp ? "UP" : i == NoseDown ? "DN" : i == Flaps ? "FLP" : "POV");
            } else if (i < Chase || pedal) {
                if (i == RudderRight) {
                    const auto mid = (pads.centres[RudderLeft] + p) * .5f;
                    hud::text(overlay, font, mid - glm::vec2(0, .88f * r), 16.f, tint, "RUD");
                }
                const glm::vec2 d = i == Left || i == RudderLeft     ? glm::vec2(-1, 0)
                                    : i == Right || i == RudderRight ? glm::vec2(1, 0)
                                    : i == Ahead                     ? glm::vec2(0, -1)
                                                                     : glm::vec2(0, 1);
                const auto point = [&](float a, float b) {
                    auto v = p + r * (d * a + glm::vec2(-d.y, d.x) * b);
                    return v;
                };
                for (float side : {-1.f, 1.f})
                    hud::line(overlay, point(-0.15f, 0.31f * side), point(0.18f, 0), tint, 2.4f);
            } else {
                if (i == Pause) {
                    hud::pauseIcon(overlay, p, r / 26.f, tint);
                } else {
                    auto frame = ui::Rect::around(p + glm::vec2(0, .03f * r), {.86f * r, .60f * r});
                    overlay.frame(frame, hud::edge, 5.25f, 4);
                    overlay.frame(frame, tint, 2.f, 4);
                    overlay.ring(p, .16f * r, hud::edge, 5.25f);
                    overlay.ring(p, .16f * r, tint, 2.f);
                    hud::line(overlay, {p.x - .18f * r, p.y - .36f * r}, {p.x + .18f * r, p.y - .36f * r}, tint, 2.f);
                }
            }
        }
    }

    void updateAssets() {
        textures::follow(*m_scans, m_menu->textures());
        m_manager->update();
        m_scans->update();
        if (m_spit || openSea() || m_houseReady) return;
        const auto& house = m_scans->model(m_saltbay);
        if (!house.ready() || house->parts().empty()) return;
        // Only reveal the complete model. A failed map keeps its fallback instead
        // of hiding the building indefinitely on a delayed or missing web asset.
        for (const auto& map : house->textures())
            if (map.state() == assets::AssetState::Loading) return;
#if CRUISER_PAGES
        if (m_pages && (!m_pages->ready(CoastPages::House) || !m_pages->ready(CoastPages::Shore))) return;
#endif
        m_houseReady = true;
        applyHousePass();
    }

    // With older engine pins keep the original full mesh.
    template <class Model>
    void updateHouseDetail(Model& house) {
        if constexpr (requires { house.requestLod(0u); }) {
            if (!m_houseReady || house.reloading()) return;
            // Zooming in should recover the veranda. A dead band on each boundary
            // prevents waves from repeatedly triggering a reload.
            const auto centre = m_saltbayBase + 0.5f * (house.boundsMin() + house.boundsMax());
            const float span = glm::distance(camera.eye(), centre) * std::tan(0.5f * camera.fovY);
            const float middle = house.lod() == 0 ? 34.f : 29.f;
            const float far = house.lod() < 2 ? 71.f : 61.f;
            const int level = m_houseLod >= 0 ? m_houseLod : span < middle ? 0 : span < far ? 1 : 2;
            // On failure keep the current mesh until the next boundary crossing.
            if (level == m_requestedHouseLod) return;
            m_requestedHouseLod = level;
            house.requestLod(std::uint32_t(level));
        }
    }

    // Isolate draw cost without changing asset residency, collisions or the surrounding lot.
    void applyHousePass() {
#if CRUISER_PAGES
        if (m_pages) {
            m_pages->show(m_pageHouse, m_houseReady && m_housePass != HousePass::Hidden,
                          m_housePass == HousePass::Full);
            return;
        }
#endif
        m_scans->setCastsShadows(m_saltbay, m_housePass == HousePass::Full);
        m_scans->setVisible(m_saltbay, m_houseReady && m_housePass != HousePass::Hidden);
    }

    void updateQuayDetail([[maybe_unused]] Context& c) {
        if (openSea()) return;
#if CRUISER_PAGES
        if (m_pages) {
#if CRUISER_CLUSTER_FEEDBACK
            m_pages->update();
#else
            const float pixels = .5f * c.renderer.stats().renderHeight / std::tan(.5f * camera.fovY);
            m_pages->update(camera.eye(), pixels, settings.clusterLodErrorPixels);
#endif
            return;
        }
#endif
        updateHouseDetail(*m_scans->model(m_saltbay));
    }

    // Textures are as large as this view needs. The first frame has no size yet.
    void fitTextures(double frameDt) {
        const auto height = m_stats.renderHeight ? textureHeight(m_stats) : 1080u;
        textures::fit(*m_scans, camera.eye(), camera.fovY, height, float(frameDt));
        if (textures::coarse(*m_scans)) m_coarseTime += float(frameDt);
    }

    void fixedStep(Context&, double dt) override {
        if (!m_gulls || m_freeze || m_menu->open || m_logbook.opened) return;
        // Use the hull's travel over the ground, including drift. The
        // boat stays in place while the player flies the camera.
        glm::vec2 velocity(0);
        if (!m_freeFlight && !flying() && m_world && !m_hull.IsInvalid()) {
            const auto v = m_world->bodies().GetLinearVelocity(m_hull);
            velocity = {v.GetX(), v.GetZ()};
        }
        m_gulls->step(float(dt), *m_survey, m_boat.position, [this, velocity](glm::vec2 p) {
            const auto wind = windAt({p.x, m_desc.level + 6.f, p.y});
            gulls::Conditions conditions;
            conditions.breeze = {wind.x, wind.z};
            conditions.quiet = m_night || settings.stormSky;
            // Estimated sea state at which crests start to break over the metre-high piers.
            conditions.breakers = settings.stormSky || m_waves.spectrumHeight() * leeAt(p) > 1.75f;
            conditions.sun = m_elevation;
            conditions.rain = rainAt(p);
            if (!flying()) {
                conditions.boat = m_boat.position;
                conditions.velocity = velocity;
                conditions.engine = !m_keyOff;
            }
            return conditions;
        });
    }

    void update(Context& c, double frameDt) override {
        m_menu->helmGlass = false;
        m_menu->helmMap = nullptr;
        updateAssets();
        m_stats = c.renderer.stats();
        fitTextures(frameDt);
        if (m_spit) return updateSpit(c, frameDt);
        updateLee(c, frameDt);
#if CRUISER_CLUSTER_LOD
        if (m_rockStream) updateRocks();
#endif
#if CRUISER_GPU_PAGE_FEEDBACK
        if (m_pages) {
            m_pageGpu += m_stats.clusterPagesGpu;
            m_pageZ += m_stats.clusterPagesHiZ;
            m_pageRead += m_stats.clusterPagesRead;
            m_pageHidden += m_stats.clusterPagesHidden;
            m_pageCpu += !m_stats.clusterPagesGpu;
        }
#endif
#if CRUISER_CLUSTER_LOD
        if (m_readList) {
            m_readList = false;
            m_listTriangles = [](auto& renderer) -> std::uint64_t {
                if constexpr (requires { renderer.downloadListTriangles(); }) {
                    if (auto result = renderer.downloadListTriangles()) return *result;
                }
                return 0;
            }(c.renderer);
        }
#endif
        if ((m_helm || m_strategy) && !freeFlightInput(c, float(std::min(frameDt, .1)))) {
            const auto& input = c.app.input();
            const bool active = c.sceneInput && !m_freeze && !m_transfer.active();
            const bool wasPaused = m_menu->open;
            m_pressedPads.fill(false);
            const bool back = pauseRequested(c, active);
            const auto& pointer = m_menu->pointer;
            const bool console = freeHelm() && m_helmHud;
            if (console && !wasPaused && !m_harbourMenu.open && !m_logbook.opened &&
                (m_helmConsole.modal() || (active && !input.uiCapturesMouse()))) {
                const auto gear = equipment();
                const bool wasOpen = m_helmConsole.modal();
                auto& hud = m_helmConsole;
                const bool wasMap = hud.overlay == helm::Overlay::Map;
                if (!wasMap) hud.input(c.app, pointer, {c.app, hud, gear}, gear, m_pressedPads, back);
                if (hud.overlay == helm::Overlay::Map) {
                    if (!wasMap) {
                        hud.scene = m_survey ? 0 : m_isles ? 1 : 2;
                        hud.page.navigate(c.app, hud.scene, m_boat.position, -glm::degrees(m_boat.yaw), hud.waypoint);
                    }
                    hud.mapInput(c.app, pointer, {c.app, hud, gear}, back, float(frameDt));
                }
                if (hud.modal() || (wasOpen && !m_pressedPads[ViewPad] && !m_pressedPads[Pause])) {
                    if (!wasOpen) {
                        m_pauseView = camera;
                        stopAudio(c.app.audio());
                    }
                    camera = m_pauseView;
                    sectionTime = m_clock;
                    return;
                }
            } else {
                m_helmConsole.release();
            }
            if (!console && active && showEngineMenu() && (!m_strategy || !c.panelsVisible) &&
                !input.uiCapturesMouse() && !ImGui::GetIO().WantTextInput) {
                const auto action = m_engineMenu.input(c.app, engineLayout(c.app));
                if (action == EngineMenu::Key) m_pressedPads[Ignition] = true;
                if (action == EngineMenu::Lower) m_pressedPads[SheetIn] = true;
                if (action == EngineMenu::Raise) m_pressedPads[SheetOut] = true;
            } else {
                m_engineMenu.release();
            }
            if (m_logbook.opened) {
                if (active) m_logbook.update(c.app, float(frameDt));
                sectionTime = m_clock;
                return;
            }
            const bool chart = tacticalView();
            if (!console && !chart && active && c.app.mobile() && !input.uiCapturesMouse()) {
                const auto pads = helmPads(c.app);
                for (const auto& finger : input.fingers()) {
                    if (m_engineMenu.finger == finger.id) continue;
                    if ((m_riderView || (flying() && m_cockpit)) && m_deckLook.finger == finger.id) continue;
                    const Pad pad = pads.hit(finger.position);
                    if (pad != Count && !finger.released &&
                        (pad < Chase || (pad >= NoseUp && pad <= RudderRight) || pad == SheetIn || pad == SheetOut ||
                         pad == Turbo || finger.pressed))
                        m_pressedPads[pad] = true;
                }
            }
            if (m_harbourMenu.open) {
                camera = m_pauseView;
                const auto route = m_harbourMenu.input(c.app, pointer, back);
                m_pressedPads.fill(false);
                sectionTime = m_clock;
                if (route) switchHarbour(*route);
                return;
            }
            if (m_harbour && !m_rescue && !m_menu->open && active && !back &&
                (m_pressedPads[Fleet] ||
                 m_harbourMenu.requested(c.app, pointer, !console && !c.app.scripted() && !c.panelsVisible))) {
                m_harbourMenu.show(m_cruiseIndex);
                m_pauseView = camera;
                stopAudio(c.app.audio());
                sectionTime = m_clock;
                return;
            }
            const auto press = pointer.press(c.app);
            const bool pauseClick =
                !console && (chart ? !c.panelsVisible && m_strategy->menuPressed(c.app)
                                   : press && !input.uiCapturesMouse() && helmPads(c.app).hit(*press) == Pause);
            if (m_menu->open) {
                camera = m_pauseView;
                int minute = timeOfDay(), sky = m_sky;
                const bool distanceBefore = m_menu->distanceEnabled();
                const float treesBefore = m_menu->treeReach();
                const auto previousCurrent = m_current;
                m_menu->showers = int(m_showers);
                const auto action = m_menu->input(c.app, settings, back, minute, sky, int(kSkies.size()), m_current);
                if (previousCurrent != m_current) updateCurrent();
                const bool changed = minute != timeOfDay() || sky != m_sky || m_menu->showers != int(m_showers);
                m_showers = BayShowers::Frequency(m_menu->showers);
                if (minute != timeOfDay()) setTimeOfDay(float(minute));
                if (sky != m_sky) selectWeather(sky);
                if (action == CruiserMenu::Stay) {
                    sectionTime = m_clock;
                    // Preview the same graphics settings as at the helm without advancing the simulation.
                    const float scaleBefore = settings.renderScale;
                    const auto waterBefore = settings.water;
                    const auto cloudsBefore = settings.clouds;
                    if (!m_manualGraphics) m_menu->apply(settings);
                    settings.shadowDistance = m_menu->shadowRange(m_cruiseShadowDistance);
                    if (distanceBefore != m_menu->distanceEnabled()) applyDistantScenery();
                    if (!openSea() && (distanceBefore != m_menu->distanceEnabled() || treeStreamingBusy() ||
                                        scaleBefore != settings.renderScale)) {
                        // The normal update is suspended while comparing the same paused view.
                        updateTreeDetail();
                        updatePalmWind(0.f);
                    }
                    if (treesBefore != m_menu->treeReach()) {
                        lightLeaves();
                        growBay(c, 1e-4f); // next to no time: the trees around keep the bend they paused with
                    }
                    if (changed || waterBefore != settings.water || cloudsBefore != settings.clouds) {
                        applyConditions();
                        if (!openSea()) updateHardwoodWind();
                        m_scene->setWater(m_desc);
                        shadeBoats();
                        updateBeacon();
                    }
                    return;
                }
                m_menu->open = false;
                m_pressedPads.fill(false);
                if (m_menu->studio != CruiserMenu::Studio::None || (m_freeFlight && action == CruiserMenu::Resume)) {
                    sectionTime = m_clock;
                    return;
                }
                endFreeFlight();
                if (action == CruiserMenu::Elsewhere) {
                    changeLevel(c);
                    sectionTime = m_clock;
                    return;
                }
                if (action == CruiserMenu::SwitchMode) {
                    c.playSection = m_strategy ? "water" : "strategy";
                    sectionTime = m_clock;
                    return;
                }
                if (m_strategy) {
                    if (action == CruiserMenu::Restart) restartStrategy(m_strategy->mission.has_value());
                    if (action == CruiserMenu::ResetCamera) {
                        if (flying()) {
                            planeView(false);
                        } else if (m_strategy->driving()) {
                            chaseView();
                        } else {
                            m_strategy->resetView();
                            m_strategy->track(strategyPose());
                        }
                    }
                    sectionTime = m_clock;
                    return;
                }
                if (action == CruiserMenu::Rescue) takeHelm(0, 0);
                else if (action == CruiserMenu::FreeCruise) takeHelm(0);
                else if (action == CruiserMenu::Next) takeHelm(m_menu->nextRoute(m_cruiseIndex));
                else if (action != CruiserMenu::Resume) resetHelm();
            } else if (active && (back || (!showingDispatch() && (m_pressedPads[Pause] || pauseClick)))) {
                if (m_strategy) m_strategy->cancelDrag();
                m_menu->show();
                stopAudio(c.app.audio());
                m_pauseView = camera;
                sectionTime = m_clock;
                return;
            }
            if (active && !ImGui::GetIO().WantTextInput && input.keyPressed(SDL_SCANCODE_F3)) {
                m_detailHud = !m_detailHud;
                c.detailHud = m_detailHud;
            }
            if (active && input.keyPressed(SDL_SCANCODE_T)) m_menu->toggleRayShadows(c.app, settings);
            if (m_strategy) m_strategy->detail = m_detailHud;
            if (m_strategy && active && m_strategy->toggleRequested(c)) {
                m_strategy->switchView();
                if (archipelago().half && !m_manualGraphics) applyDistantScenery();
                if (flying()) {
                    if (m_plane.grounded) resetStrategyPlane();
                    planeView(false);
                    cameraCut = false;
                } else if (m_strategy->driving()) {
                    chaseView(false);
                } else {
                    m_cockpit = m_follow = false;
                }
            }
            if (!openSea() && active && !wasPaused && !m_rescue &&
                (input.keyPressed(SDL_SCANCODE_L) || input.gamepadPressed(app::GamepadButton::Back)) &&
                !ImGui::GetIO().WantTextInput)
                takeHelm(0, 0);
            if (showingDispatch()) {
                // Do not send the same click to the pause menu and the dispatch screen.
                if (active && !wasPaused) dispatchInput(c.app);
            } else if (!m_strategy || manualStrategy())
                driveInput(c, frameDt, active && !m_releaseFlightKeys && (!m_strategy || !c.panelsVisible));
            else if (!m_surveyCamera && !m_strategy->transitioning())
                m_strategy->handleInput(c, float(std::min(frameDt, .1)));
        }
        if (m_strategy && m_strategy->request != strategy::Controls::Request::None)
            restartStrategy(m_strategy->request == strategy::Controls::Request::Start);
        if (m_strategy && m_strategy->selected != m_model) {
            useVessel(m_strategy->selected);
            resetPropWash();
            (void)m_scene->setParticles(m_froth, frothDesc());
        }
        if (m_freeze || (m_strategy && m_strategy->paused)) {
            sectionTime = m_clock;
            ++m_stillFrames;
        } else {
            m_clock = sectionTime;
            m_stillFrames = 0;
            m_weather.update(std::min(frameDt, 0.1));
        }
        if (m_rescue) rescueWeather();
        applyConditions();
        const float heading = m_boat.yaw;
        if (m_strategy) {
            if (strategyFoam()) m_trails.advance(sectionTime, m_foamCurrent);
            else if (m_foamVisible || m_trails.time != 0) m_trails = {};
        }
        turnEngines(m_freeFlight || m_freeze || (m_strategy && m_strategy->paused) ? 0.f
                                                                                   : float(std::min(frameDt, .1)));
        floatThings();
        updateBeacon();
        camera.clearancePitch = OrbitCamera{}.clearancePitch;
        camera.clearanceReach = 1;
        if (m_riderView && capsized()) chaseView();
        if (m_transfer.active()) camera = m_lastView;
        if (m_harbour && !flying() && !solo()) {
#ifdef CRUISER_STUDIO
            updateFlight(m_director.advancePlane(m_plane, float(frameDt)));
#else
            updateFlight(0);
#endif
        }
        if (m_strategy) {
            const float dt = float(std::min(frameDt, .1));
            // Feed the active chase controller its own previous pose, never a blended orbit.
            if (manualStrategy() && m_strategy->transitioning()) camera = m_lastView;
            updateFlight(m_freeze || m_strategy->paused ? 0.f : dt);
            if (m_strategy->driving()) followCruiser(dt, heading);
            m_strategy->track(strategyPose(), dt);
            if (!m_freeze && !m_strategy->paused) {
                m_strategy->updateFleet(dt, c.app.scripted() || c.app.deterministic());
                if (m_strategy->mission && !m_strategy->mission->live()) {
                    m_cockpit = m_follow = false;
                    m_strategy->track(strategyPose());
                }
            }
            drawStrategyFoam();
            updateSectors(m_freeze || m_strategy->paused ? 0.f : dt);
        } else if (m_freeFlight) {
            if (flying()) updateFlight(0);
        } else if (m_car)
            updateDrive(m_freeze ? 0.f : float(frameDt));
        else if (flying())
            updateFlight(m_freeze ? 0.f : float(std::min(frameDt, 0.1)));
        else if (atFinder())
            viewFromCay();
        else if (m_riderView)
            updateRiderView();
        else if (showingDispatch())
            dispatchView(float(c.app.windowWidth()) / std::max(1, c.app.windowHeight()));
        else if (m_follow && m_helm)
            followCruiser(float(std::min(frameDt, 0.1)), heading);
        else if (m_follow)
            camera.target =
                glm::vec3(m_boat.position.x, m_desc.level + m_boat.height + helmHeight(), m_boat.position.y);
        if (m_isles && !m_survey) updateSectors(m_freeze ? 0.f : float(std::min(frameDt, .1)));
        if (m_transfer.active()) m_transfer.advance(camera, float(std::min(frameDt, .1)));
#ifdef CRUISER_STUDIO
        m_director.frame(*this, c.app.frame());
#endif
        if (m_stand) {
            OrbitCamera eye = camera;
            m_stand->body.apply(m_stand->mount, eye, m_boat.transform, {m_stand->heading, 0.f});
            eye.fovY = m_stand->field;
            eye.clearancePitch = OrbitCamera{}.clearancePitch;
            eye.clearanceReach = 1;
            m_drone = eye;
        }
        if (m_drone) camera = *m_drone;
        refitDryHull();
        breakWaves();
        if (m_survey) {
            openToShade(m_freeze || cameraCut ? 1.f : 1.f - std::exp(-float(std::min(frameDt, .1)) / .7f));
            meterView(); // The final eye after switching craft, drone or seat.
        }
        if (cameraCut) applyConditions(); // the light goes by the height of the new eye
        if (m_bay) {
            const auto view = bayView(c);
            m_bay->update(view);
            m_summits.update(*m_scans, view, m_lampsOn, sectionTime);
        }
        if (m_baySward) m_baySward->update(bayView(c));
        growBay(c, m_freeze || cameraCut ? 0.f : float(std::min(frameDt, .1)));
        // A vessel switch briefly sets the orbit to the default berth. Only
        // the eye sent to the renderer should trigger an expensive model reload.
        updateQuayDetail(c);
        const auto& sport = vessel(Vessel::Cruiser);
        m_sternDrives.update(*m_scene, sport.m_boat.transform, camera.eye(), sport.m_cruiser, sport.m_rudder,
                             {sport.m_propPhase, sport.m_otherPhases[0]}, sportTrim());
        updateVehicleAudio(c.app.audio(), float(std::min(frameDt, .1)));
        hearSurf(c);
        if (m_gulls) {
            const float enclosure = earEnclosure();
            auto birds = bayView(c);
            const float aspect = float(c.app.pixelWidth()) / float(std::max(1u, c.app.pixelHeight()));
            birds.sight = SimulationView(camera.view(), camera.fovFor(aspect), aspect, .012f);
            birds.pixelScale = .5f * float(c.app.pixelHeight()) / std::tan(.5f * camera.fovFor(aspect));
            m_gulls->update(c.app, *m_scene, *m_scans, *m_manager, birds, *m_survey, m_yard, m_quays, enclosure,
                            m_freeze || m_menu->open || m_logbook.opened, [this](glm::vec2 p) { return waterAt(p); });
        }
        if (m_rescue) {
            m_radio.update(c.app.audio(), *m_rescue, c.app.scripted() || c.app.deterministic(), m_desc.level);
            const auto fix = m_rescue->launch();
            const auto wind = m_rescue->flareLit() && !m_signal.glowing() ? windAt({fix.x, m_desc.level + 23.f, fix.y})
                                                                          : glm::vec3(0);
            const auto mount = Cruiser::searchLamp();
            m_signal.update(*m_scene, *m_rescue, m_desc.level, {wind.x, wind.z},
                            sport.m_boat.transform * glm::vec4(mount, 1));
        } else if (m_strategy && m_strategy->mission) {
            const auto& op = *m_strategy->mission;
            if (op.serial != m_operationMessage) {
                using Cue = rescue::Cue;
                constexpr std::array cues{Cue::None,  Cue::Call,    Cue::Fix,      Cue::Reply,
                                          Cue::Clear, Cue::Warning, Cue::Complete, Cue::Mayday};
                m_operationMessage = op.serial;
                m_radio.playCue(c.app.audio(), cues[std::size_t(op.signal)]);
            }
        } else
            m_radio.stop(c.app.audio());
        vesselSpray();
        wetBoats(float(frameDt));
        wetScreen(float(frameDt));
        updateReefDetail();
        if (!openSea()) updateStands();
#if CRUISER_SIM_LOD
        // Follow camera is now at its final pose, including abrupt turns.
        if (!m_strategy) updateSimulationView(c);
        if (m_simulationLod) {
            for (Floater& buoy : m_buoys)
                if (sampleMoored(buoy)) place(buoy);
            shadeBoats();
        }
#endif
        if (stormSky()) {
            const bool inAir = !m_lensWet;
            m_scene->setParticlesVisible(m_mist, inAir);
            if (inAir && m_mistDt > 0) spindrift(m_mistDt);
        }
        if (!openSea()) {
            updateTreeDetail(float(std::min(frameDt, 0.1)));
            updateBalconies();
            updatePalmWind(m_freeze ? 0.f : float(std::min(frameDt, 0.1)));
        }
#if CRUISER_VISIBILITY
        // Use the final eye and the filtered palm angles sent to the GPU.
        const float aspect = float(c.app.pixelWidth()) / float(std::max(1u, c.app.pixelHeight()));
        float margin = shoreShadowMargin(
            camera.eye().y, -camera.view()[1].z, camera.fovFor(aspect),
            camera.up == glm::vec3(0, 1, 0) && c.app.pixelHeight() >= 160,
            bool(m_island), m_night || m_elevation >= 0.f);
        if (!m_strategy && m_island) {
            const auto& weather = m_weather.settings();
            const auto& wind = weather.wind;
            const float speed = wind.speed * quench::shader::quenchWindProfile(m_canopyMotion.top, weather.cloudBase);
            margin += m_canopyMotion.metres(speed, wind.gusts, wind.turbulence) - plantMotion;
        }
        settings.shadowCasterPadding = margin;
        // How far the wind bends the tallest palms (quenchTreeBend), for hiding trees behind the houses.
        const float gale = m_desc.sea.windSpeed;
        settings.occlusionPadding =
            .4f + 13.f * std::min(.32f, (.006f + .022f * glm::smoothstep(9.f, 20.f, gale)) * gale * 1.3f);
#endif
    }

    VehicleAudio m_audio;
    InboardSound<Jet190Motor> m_jetSound;
    InboardSound<Spark90Motor> m_sparkSound;
    InboardSound<SportDiesels> m_sportSound;
    std::array<InboardSound<PilotMotor>, PilotDrive::count> m_pilotSounds;
    static_assert(PilotDrive::idle == PilotMotor::idle && PilotDrive::rated == PilotMotor::rated &&
                  PilotDrive::catchTime == PilotMotor::catchFrame / 48000.f);
    InboardSound<Cay172Motor> m_caySound;
    CayAirframeSound m_airframe;
    BowriderSound m_rivaroSound;
    std::array<AnglerSound, FleetBoat::outboards.size()> m_anglerSounds;
    std::array<SquallSound, Rib::sides.size()> m_squallSounds;

    void silenceMotors(audio::AudioSystem& mix, bool parked = false) {
        m_jetSound.silence(mix, parked);
        m_sparkSound.silence(mix, parked);
        m_sportSound.silence(mix, parked);
        for (auto& engine : m_pilotSounds) engine.silence(mix, parked);
        m_caySound.silence(mix);
        m_airframe.silence(mix);
        m_rivaroSound.silence(mix, parked);
        for (auto& engine : m_anglerSounds) engine.silence(mix, parked);
        for (auto& engine : m_squallSounds) engine.silence(mix, parked);
    }

    RoofPanel m_roof;
    RoofSound m_roofSound;
    RoofHatchSound m_hatchSound;
    WindlassSound m_windlassSound;
    WiperSound m_wiperSound;
    int m_heardWipers = -1;
    float m_wiperWater = 0;
    BiminiSound m_topSound;
    ScreenGateSound m_gateSound;
    const ScreenGate* m_heardGate = nullptr;
    OutboardSound m_tiltSound;
    rescue::Radio m_radio;
    void stopAudio(audio::AudioSystem& mix) {
        m_horn.silence(mix);
        m_hornPressed = false;
        m_helmConsole.release();
        if (m_gulls) m_gulls->silence(mix);
        m_surfSound.silence(mix);
        m_audio.stop(mix);
        silenceMotors(mix, !m_strategy && m_keyOff);
        m_roofSound.silence(mix);
        m_hatchSound.silence(mix);
        m_wiperSound.silence(mix);
        m_windlassSound.silence(mix);
        m_topSound.silence(mix);
        m_gateSound.silence(mix);
        m_tiltSound.silence(mix);
        m_radio.stop(mix);
    }

    std::array<CayFlight::Contact, 4> m_soundContacts{};
    bool m_resetWaterAudio = false;
    float m_berthSettle = 0;

    // The outboards of a craft of the fleet: three on the Angler, two on the Squall 33.
    unsigned craftOutboards(Vessel id) const { return id == Vessel::Bowrider ? m_craft.outboardCount() : 0u; }
    unsigned engineCount(Vessel id) const {
        if (id == Vessel::Bowrider && m_craft.type == FleetBoat::Pilot) return PilotDrive::count;
        const unsigned bank = craftOutboards(id);
        return bank ? bank : id == Vessel::Bowrider ? 1u : 2u;
    }
    // Where one engine's propeller turns. The sound and the revs read the water there.
    glm::mat4 driveHub(const VesselMotion& ship, Vessel id, unsigned i) const {
        const auto& hull = ship.m_boat.transform;
        if (craftOutboards(id)) return hull * m_craft.outboardHub(i);
        if (id == Vessel::Bowrider && m_craft.type == FleetBoat::Pilot)
            return glm::rotate(glm::translate(hull, PilotDrive::hub(i)), -PilotDrive::shaftAngle(), glm::vec3(1, 0, 0));
        if (id == Vessel::Bowrider) return m_craft ? m_propPose : Bowrider::hubFrame(hull, m_launchTilt.angle, ship.m_rudder);
        return TwinDrive::hub(hull, id == Vessel::Yacht, i == 0 ? -1.f : 1.f, ship.m_rudder, sportTrim());
    }
    float wetPropeller(Vessel id, glm::vec3 hub) const {
        const bool pilot = id == Vessel::Bowrider && m_craft.type == FleetBoat::Pilot;
        const float radius = craftOutboards(id)       ? m_craft.screwDiameter() * .5f
                             : pilot                  ? PilotDrive::diameter * .5f
                             : id == Vessel::Bowrider ? Bowrider::propRadius
                             : id == Vessel::Cruiser  ? .232f
                                                      : .77f;
        const float depth = m_desc.level + waterAt({hub.x, hub.z}) - hub.y;
        return glm::smoothstep(-radius, radius, depth);
    }
    // Wetted part of the propeller, or of the intake that feeds a pump.
    float driveImmersion(const VesselMotion& ship, Vessel id, unsigned i) const {
        const auto depth = [&](glm::vec3 p) { return m_desc.level + waterAt({p.x, p.z}) - p.y; };
        if (id == Vessel::Bowrider && m_craft) {
            const auto& d = m_craft.dynamics.drives[i];
            if (d.type == FleetBoat::Dynamics::Propulsion::Waterjet)
                return glm::smoothstep(0.f, .14f, depth(ship.m_boat.transform *
                                                        glm::vec4(d.intake + glm::vec3(0, kHullCentre, 0), 1)));
        }
        return wetPropeller(id, driveHub(ship, id, i)[3]);
    }
    float driveLoad(const VesselMotion& ship, unsigned i) const {
        const float command = m_craft.dynamics.drives[i].command;
        if (m_craft.type != FleetBoat::Squall) return std::abs(command);
        // Squall's propellers limit how far the engines can turn at this speed.
        const float most = Rib::revs(command < 0 ? -ship.m_boatSpeed : ship.m_boatSpeed);
        return std::min(1.f, std::abs(command) / std::max(most, .05f));
    }
    // The speed that the throttle and the load ask of one engine.
    EngineRevs::Engine engineDemand(const VesselMotion& ship, Vessel id, unsigned i) const {
        const float lever = engineDemand(ship, id), load = std::abs(lever), speed = std::abs(ship.m_boatSpeed);
        EngineRevs::Engine e{.load = load, .immersion = driveImmersion(ship, id, i)};
        if (id == Vessel::Bowrider && m_craft) {
            const auto type = m_craft.type;
            const float turns = std::abs(m_craft.dynamics.drives[i].rpm);
            e.load = driveLoad(ship, i);
            if (type == FleetBoat::Pilot) {
                e.idle = PilotDrive::idle;
                e.rated = PilotDrive::rated;
                e.nominal = m_craft.pilotDrive.crank(i, turns);
                return e;
            }
            if (type == FleetBoat::Squall) {
                e.idle = Rib::idle;
                e.rated = Rib::rated;
                e.nominal = std::max(e.idle, e.rated * turns);
                return e;
            }
            e.idle = m_craft.rigged()             ? 800.f
                     : type == FleetBoat::Thunder ? 740.f
                     : m_craft.harbourHull()      ? FleetBoat::harbourIdle
                                                  : 1300.f;
            e.rated = m_craft.rigged()             ? 5500.f
                      : type == FleetBoat::Thunder ? 5250.f + 1550.f * m_craft.boost
                      : type == FleetBoat::Angler  ? FleetBoat::anglerRated
                      : type == FleetBoat::Spark   ? 7900.f
                                                   : 7400.f;
            e.nominal = glm::mix(e.idle, e.rated, turns);
        } else if (id == Vessel::Bowrider) {
            e.idle = 760.f;
            e.rated = 5500.f;
            // Estimated full-throttle curve. At 14 s in calm water water_planing
            // measures 9.275 m/s. Aim for the middle of the F200's 5000–6000 rpm range there.
            constexpr float launchRpm = 2850.f, planingSpeed = 9.275f;
            const float slope = lever > 0 ? (e.rated - launchRpm) / planingSpeed : 205.f;
            e.nominal = glm::mix(e.idle, glm::min(e.rated, launchRpm + slope * speed), load);
        } else if (id == Vessel::Cruiser) {
            e.idle = VehicleAudio::sportRpm(0.f, 0.f);
            e.rated = 3500.f;
            e.nominal = VehicleAudio::sportRpm(load, speed);
        } else {
            e.idle = VehicleAudio::yachtRpm(0.f);
            e.rated = VehicleAudio::yachtRpm(1.f);
            e.nominal = VehicleAudio::yachtRpm(load);
        }
        return e;
    }

    // The grilles of the cooling water are in the sides of the gearcase, above and ahead of the propeller. Their place is an
    // estimate. In the trim range the way of the boat feeds them, also on the plane.
    bool intakeSubmerged(const VesselMotion& ship, Vessel id, unsigned i) const {
        if ((m_craft ? m_craft.tilt : m_launchTilt).angle <= OutboardTilt::trimRange) return true;
        // The Saltwind 400 has hers on her model.
        const auto grille = craftOutboards(id) == 2 ? Rib::intake - Rib::hub : glm::vec3(0, .10f, -.30f);
        const glm::vec3 p(driveHub(ship, id, i) * glm::vec4(grille, 1));
        return m_desc.level + waterAt({p.x, p.z}) > p.y;
    }

    // The lever as the tilt feels it. Only the thrust of a propeller in the water pushes a raised engine down.
    float tiltLever(const VesselMotion& ship, Vessel id) const {
        if (ship.m_keyOff) return 0.f;
        if ((m_craft ? m_craft.tilt : m_launchTilt).angle <= OutboardTilt::trimRange) return ship.m_throttle;
        for (unsigned i = 0; i < engineCount(id); ++i)
            if (!ship.m_starters.pending(i) && !(m_craft ? m_craft.cooling[i] : m_launchCooling).stopped &&
                driveImmersion(ship, id, i) > .5f)
                return ship.m_throttle;
        return 0.f;
    }

    void turnEngines(float dt) {
        // Whoever leaves a boat switches her engines off.
        const bool ashore = m_car || flying();
        if (!m_strategy && (m_craft || m_model != Vessel::Bowrider || ashore)) m_launchCooling.rest(dt);
        if (!m_strategy && ashore)
            for (auto& engine : m_craft.cooling) engine.rest(dt);
        for (auto& dock : m_parked)
            for (auto& engine : dock.model.cooling) engine.rest(dt);
        for (const auto id : {Vessel::Bowrider, Vessel::Cruiser, Vessel::Yacht}) {
            if (!m_strategy && id != m_model) continue;
            auto& ship = id == m_model ? static_cast<VesselMotion&>(*this) : m_berths[int(id)];
            std::array<EngineRevs::Engine, EngineRevs::most> engines;
            unsigned count = 0;
            if (!ship.capsized() && (m_strategy || (!m_car && !flying())))
                for (; count < engineCount(id); ++count) {
                    // Raised so far that its intake is in the air, an outboard runs hot and stops in the end.
                    auto* cooling = craftOutboards(id)                   ? &m_craft.cooling[count]
                                    : id == Vessel::Bowrider && !m_craft ? &m_launchCooling
                                                                         : nullptr;
                    if (ship.m_starters.pending(count)) {
                        if (cooling) cooling->start();
                        continue;
                    }
                    if (cooling) {
                        if (ship.m_keyOff) cooling->leave();
                        cooling->update(intakeSubmerged(ship, id, count), dt);
                    }
                    engines[count] = engineDemand(ship, id, count);
                    if (ship.m_keyOff || (cooling && cooling->stopped)) {
                        engines[count].nominal = engines[count].load = 0.f;
                        engines[count].idle = 1.f;
                    }
                }
            ship.m_revs.seed = 1u + unsigned(id) + 4u * unsigned(id == Vessel::Bowrider && m_craft ? m_craft.type : 0);
            const float trim = std::asin(glm::clamp(-ship.m_boat.transform[2].y, -1.f, 1.f));
            ship.m_revs.update(std::span(engines).first(count), trim, dt);
        }
    }

    // A single recording follows the middle of the moving set. The Sport Cruiser's arms mirror
    // one another on the curved glass. Use the same poses even with water rendering switched off.
    glm::vec3 wiperPosition() const {
        const float share = wipers().share();
        const auto middle = [share](const auto& units) {
            glm::vec3 p(0);
            for (const auto& u : units) p += WiperSound::centre(u, share);
            return p / float(units.size());
        };
        if (m_craft.type == FleetBoat::Squall) return middle(ScreenWipers::squall);
        if (m_craft.type == FleetBoat::Angler) return middle(ScreenWipers::angler);
        if (m_craft.type == FleetBoat::Pilot) return middle(ScreenWipers::pilot);
        const auto& rig = ExpressWipers::get();
        const auto p = wipers().parked() ? rig.rest()[ExpressWipers::Middle].o : rig.pose(share)[ExpressWipers::Middle].o;
        return {0.f, p.y, p.z};
    }

    // Estimate the opening from the panel's travel, excluding release and latch motion.
    float helmEnclosure(Vessel id) const {
        if (id == Vessel::Cruiser) return glm::mix(1.f, .35f, m_roof.slid);
        if (id == Vessel::Yacht || pilotLowerHelm()) return 1.f;
        if (m_craft.type == FleetBoat::Squall)
            return glm::mix(1.f, .57f, RoofHatch::way(m_craft.hatch.share) / RoofHatch::travel);
        return 0.f;
    }

    // Of the eye that looks now: 0 in the open .. 1 in a closed cabin.
    float earEnclosure() const {
        if (m_drone || m_freeFlight || m_transfer.active()) return 0;
        if (flying()) return m_cockpit ? 1.f : 0.f;
        return m_riderView ? helmEnclosure(m_model) : 0.f;
    }

    hornfield::Space hornSpace() const {
        const auto mount = MarineHorn::mount(m_cruiseIndex);
        const auto eye = camera.eye();
        hornfield::Space s;
        s.boat = m_boat.transform;
        s.bell = s.boat * glm::vec4(mount.at, 1);
        s.axis = glm::normalize(glm::mat3(s.boat) * glm::vec3(0, 0, -1));
        s.aboard = m_riderView && !m_drone;
        s.cabin = s.aboard ? helmEnclosure(m_model) : 0.f;
        // The eyes are some 1.4 m over the sole, seated or standing (an estimate).
        s.sole = (glm::inverse(s.boat) * glm::vec4(eye, 1)).y - 1.4f;
        s.beam = mount.beam;
        s.level = m_desc.level;
        s.water.fill(s.level);
        if (!s.aboard && eye.y > s.level && s.bell.y > s.level)
            for (const int side : {0, -1, 1}) {
                const auto p = hornfield::glint(s.bell, eye, s.level, side);
                s.water[side < 0 ? 1 : 2 * side] = waterAt({p.x, p.z});
            }
        s.waves = seaHeightAt({s.bell.x, s.bell.z});
        const auto wind = windAt({s.bell.x, s.level + 10.f, s.bell.z});
        s.wind = glm::length(glm::vec2(wind.x, wind.z));
        s.time = float(std::fmod(sectionTime, 3600.));
        if (m_survey) {
            // There are voices for eight. Keep the nearest ones in the order of the list, so that an echo holds its voice.
            constexpr std::size_t most = hornfield::Shore - hornfield::Walls;
            auto walls = m_soundWalls;
            m_ships.walls(walls);
            const auto away = [&](std::size_t k) { return glm::distance(s.bell, walls[k].centre); };
            std::vector<std::size_t> nearest(walls.size());
            std::iota(nearest.begin(), nearest.end(), std::size_t(0));
            if (nearest.size() > most) {
                std::ranges::nth_element(nearest, nearest.begin() + most, {}, away);
                nearest.resize(most);
                std::ranges::sort(nearest);
            }
            m_heardWalls.clear();
            for (const auto k : nearest) m_heardWalls.push_back(walls[k]);
            s.walls = m_heardWalls;
        }
        return s;
    }

    // The land for the echo of a horn. Shares thrown back are estimates: rock most, a wood and grass little. Out among
    // the keys ask their outlines, since the sea floor would survey each sector that a ray crosses.
    hornfield::Ground hornGround(glm::vec2 p) const {
        if (m_survey) {
            const float h = m_survey->height(p) - m_desc.level;
            if (h < .3f) return {h, 0};
            const auto plants = m_survey->plantsAt(p);
            const float canopy = plants.x * m_survey->natureAt(p).y * bay::Survey::tallest;
            return {h + canopy, glm::mix(glm::mix(.25f, .30f, plants.x), .8f, plants.z)};
        }
        if (!openSea()) {
            const float h = groundAt(p).height - m_desc.level;
            return {h > 1.5f ? h + 4.f : h, .25f};
        }
        const auto on = [&](const strategy::Cay& cay) {
            const glm::vec2 d = p - cay.centre;
            const float c = std::cos(cay.angle), s = std::sin(cay.angle);
            return cay.inland({c * d.x + s * d.y, c * d.y - s * d.x});
        };
        float inland = -100.f;
        const auto& islands = archipelago().islands;
        if (std::max(std::abs(p.x), std::abs(p.y)) < sectorSize) {
            for (std::size_t i = 0; i < strategy::keys.size(); ++i) inland = std::max(inland, on(islands[i]));
        } else {
            const auto [x, z] = sectorAt(p);
            if (const int id = archipelago().islandAt(x, z); id >= 0) inland = on(islands[id]);
        }
        // Palms of seven to nine metres stand behind the beach.
        return {.135f * inland + 7.f * glm::smoothstep(3.f, 9.f, inland), .25f};
    }

    void updateVehicleAudio(audio::AudioSystem& mix, float dt) {
        if (m_resetWaterAudio) {
            // Different hulls can use the same voice slot and even the same profile.
            for (auto* boat : {&m_audio.launch, &m_audio.cruiser, &m_audio.yacht})
                for (auto& side : boat->bow) side.stop(mix);
            for (auto& side : m_audio.floats) side.stop(mix);
            m_airframe.silence(mix);
            m_wiperSound.reset(mix);
            m_resetWaterAudio = false;
        }
        if (m_coldBoarding) {
            m_horn.silence(mix);
            // Drop the previous bank even on a same-boat reset. Remember the cold
            // crank so a start on the very first frame still plays the starter.
            silenceMotors(mix, true);
            m_coldBoarding = false;
        }
        if (m_freeFlight || m_freeze || (m_strategy && m_strategy->paused)) {
            m_horn.silence(mix);
            m_hornPressed = false;
            if (m_freeFlight && m_gulls)
                mix.setListener({.position = camera.eye(), .forward = glm::normalize(camera.target - camera.eye()),
                                 .up = camera.up});
            m_audio.stop(mix);
            silenceMotors(mix, !m_strategy && m_keyOff);
            m_roofSound.silence(mix);
            m_hatchSound.silence(mix);
            m_windlassSound.pause(mix);
            m_wiperSound.silence(mix);
            m_topSound.silence(mix);
            m_gateSound.silence(mix);
            m_tiltSound.silence(mix);
            return;
        }
        m_audio.bank.load(mix);
        m_berthSettle = std::max(0.f, m_berthSettle - dt);
        const auto touch = m_roof.advance(dt);
        m_craft.bimini.advance(dt);
        m_craft.gate.advance(dt);
        const float previousLid = m_craft.hatch.share;
        m_craft.hatch.advance(dt);
        const float previousWiper = wipers().phase;
        m_craft.wipers.advance(dt);
        if (!hasWipers() || m_craft) m_sportWipers.pace = ScreenWipers::Off; // left behind, they run on to their park
        m_sportWipers.advance(dt);
        m_craft.tilt.advance(dt, m_craft.tiltLimit(), craftOutboards(m_model) ? tiltLever(*this, m_model) : 0.f);
        // Whoever steers by the chart lets the engine down first.
        if (m_strategy && m_launchTilt.angle > 0 && !(m_strategy->driving() && m_strategy->selected == Vessel::Bowrider))
            m_launchTilt.run = -1;
        const bool launched = m_strategy || (!m_craft && m_model == Vessel::Bowrider);
        m_sportTrim.advance(dt, TwinDrive::stroke);
        m_launchTilt.advance(dt, OutboardTilt::rivaro.limit,
                             launched ? tiltLever(vessel(Vessel::Bowrider), Vessel::Bowrider) : 0.f);
        m_launchGate.advance(dt);
        // A top or a gate left on its way finishes at the mooring. So do engines on their way to a stop.
        for (auto& dock : m_parked) {
            dock.model.bimini.advance(dt);
            dock.model.gate.advance(dt);
            dock.model.hatch.advance(dt);
            dock.model.wipers.pace = ScreenWipers::Off; // the blades run on to their park
            dock.model.wipers.advance(dt);
            dock.model.tilt.advance(dt, dock.model.tiltLimit());
        }
        const bool hearPlane = m_strategy || flying() || onPatrol() || filmingPlane();
        const bool atHelm = !m_car && !flying() && m_sail;
        const auto eye = camera.eye();
        const bool aboardPlane = flying() || atFinder();
        const bool aboardBoat = (m_strategy ? m_strategy->driving() : m_helm) && !aboardPlane && !m_car;
        const auto boatVelocity = [](const VesselMotion& ship) {
            const float yaw = ship.m_boat.yaw;
            return glm::vec3(-std::sin(yaw), 0.f, -std::cos(yaw)) * ship.m_boatSpeed;
        };
        mix.setListener({.position = eye,
                         .forward = glm::normalize(camera.target - eye),
                         .up = camera.up,
                         .velocity = aboardPlane  ? m_plane.velocity
                                     : aboardBoat ? boatVelocity(*this)
                                                  : glm::vec3(0)});
        if (freeHelm() && atHelm && MarineHorn::available(m_cruiseIndex)) {
            m_horn.update(mix, m_cruiseIndex, m_hornPressed, [&] { return hornSpace(); },
                          [&](glm::vec2 p) { return hornGround(p); });
        } else {
            m_horn.silence(mix);
        }
        const bool atStation = aboardBoat && m_riderView && !m_drone && !m_transfer.active();
        const int wiped = hasWipers() && !capsized() ? aboard() : -1;
        if (wiped != std::exchange(m_heardWipers, wiped)) m_wiperSound.reset(mix);
        if (wiped >= 0) {
            const bool inside = atStation && (m_craft.type != FleetBoat::Pilot || pilotLowerHelm());
            const glm::vec3 at = m_boat.transform * glm::vec4(wiperPosition(), 1);
            const float wet = settings.water == Water::Off ? screenRain()
                              : m_glassRoute == wiped       ? m_wiperWater
                                                            : 0.f;
            m_wiperSound.update(mix, wipers(), previousWiper, at, inside, wet);
        }
        if (hearPlane && !m_plane.grounded) {
            // Cay_Propeller_blades in all four flight rigs. The nose points along +Z.
            const glm::vec3 hub = m_plane.pose(m_desc.level) * glm::vec4(0.f, 1.574f, 2.312f, 1.f);
            const float speed = glm::length(glm::vec2(m_plane.velocity.x, m_plane.velocity.z));
            const float distance = glm::distance(eye, hub);
            const float gain = .81f * (1.f - glm::smoothstep(320.f, 600.f, distance));
            const audio::Emitter emitter{.position = hub, .velocity = m_plane.velocity, .minDistance = 23.f,
                                         .maxDistance = 650.f, .rolloff = .75f, .doppler = aboardPlane ? 0.f : 1.f};
            // A windmilling shaft turns the tachometer without firing the engine.
            const audio::EngineInput input{
                .rpm = m_plane.drivingRpm(),
                .load = m_plane.throttle,
                .propRpm = m_plane.rpm,
                .cabin = aboardPlane && m_cockpit ? 1.f : 0.f};
            m_caySound.update(mix, {InboardSource{input, emitter, gain, distance}},
                              m_plane.cranking() ? m_plane.startTime : -1.f);
            const float enclosure = flying() && m_cockpit && !m_drone ? 1.f : 0.f;
            m_airframe.update(mix, m_plane, m_desc.level, enclosure > 0, dt);
            for (unsigned i = 0; i < 2; ++i) {
                auto& water = m_audio.floats[i];
                const auto& keel = m_soundContacts[i];
                const auto& tip = m_soundContacts[i + 2];
                const auto& hit = tip.depth > keel.depth ? tip : keel;
                // Prime the dry floats on approach, so the first wet substep
                // registers as an impact even after a long flight.
                if (!m_planeReady || (hit.depth <= 0 && m_plane.altitude > 6.f)) {
                    water.stop(mix);
                    continue;
                }
                const auto point = hit.depth > 0 ? hit.point : m_plane.pos;
                const glm::vec3 at(point.x, m_desc.level, point.y);
                water.update(mix, i, VehicleAudio::Hull::Float, at, hit.depth, speed,
                             glm::smoothstep(0.f, .115f, hit.depth), dt, glm::distance(eye, at), enclosure,
                             m_audio.bank, hit.sink, {}, HullVoice::Pontoon);
            }
        } else {
            m_caySound.silence(mix);
            m_airframe.silence(mix);
            for (auto& water : m_audio.floats) water.stop(mix);
        }

        const auto updateBoat = [&](Vessel id, VehicleAudio::Boat& audioBoat) {
            const auto& ship = m_strategy ? vessel(id) : static_cast<const VesselMotion&>(*this);
            const bool silent = ship.capsized() || (!m_strategy && (!atHelm || m_model != id));
            const bool sport = id == Vessel::Cruiser;
            const bool launch = id == Vessel::Bowrider;
            const bool jet = launch && m_craft.type == FleetBoat::Jet;
            const bool spark = launch && m_craft.type == FleetBoat::Spark;
            const bool pilot = launch && m_craft.type == FleetBoat::Pilot;
            // The launch slot is shared. Release the old bank even during a shutdown.
            if (launch) {
                if (silent || !jet) m_jetSound.silence(mix);
                if (silent || !spark) m_sparkSound.silence(mix);
                if (silent || !pilot)
                    for (auto& engine : m_pilotSounds) engine.silence(mix);
                if (silent || m_craft) m_rivaroSound.silence(mix);
                if (silent || m_craft.type != FleetBoat::Angler)
                    for (auto& engine : m_anglerSounds) engine.silence(mix);
                if (silent || m_craft.type != FleetBoat::Squall)
                    for (auto& engine : m_squallSounds) engine.silence(mix);
            }
            if (silent) {
                if (sport) m_sportSound.silence(mix);
                audioBoat.stop(mix);
                return;
            }
            const auto& hull = ship.m_boat;
            const auto velocity = boatVelocity(ship);
            using HullSound = VehicleAudio::Hull;
            const auto kind = sport || pilot ? HullSound::Sport : launch ? HullSound::Outboard : HullSound::Yacht;
            const float pilotStation = pilot ? 3.85f * cockpit::pilotSprayScale.z - pilotSprayRetreat() : 0.f;
            constexpr float pilotChine = 1.35f * cockpit::pilotSprayScale.x;
            const bool aboard = aboardBoat && m_model == id;
            const float demand = engineDemand(ship, id), load = std::abs(demand);
            // A hull sliding sideways also leaves the slow lap behind.
            float speed = std::abs(ship.m_boatSpeed);
            if (ship.m_sail && !ship.m_hull.IsInvalid()) {
                const auto v = m_world->bodies().GetLinearVelocity(ship.m_hull);
                speed = std::hypot(v.GetX() - m_bodyCurrent.x, v.GetZ() - m_bodyCurrent.z);
                // Let an early departure bring back the full stream. A current
                // passing a stationary hull is no evidence of departure.
                if (m_berthSettle > 0 && !m_transfer.active() && speed >= 1.f && std::hypot(v.GetX(), v.GetZ()) >= 1.f)
                    m_berthSettle = 0;
            }
            // Let the sea come through gradually, independently of when the camera lands.
            const float settled = 1.f - glm::smoothstep(0.f, 1.25f, m_berthSettle);
            const bool heavy = !launch || pilot || m_craft.type == FleetBoat::Thunder;
            const auto hullVoice = heavy                     ? HullVoice::Heavy
                                   : spark                   ? HullVoice::Hollow
                                   : jet || m_craft.rigged() ? HullVoice::Light
                                                             : HullVoice::Standard;
            const float enclosure = aboard && m_riderView && !m_strategy && !m_drone && !m_transfer.active()
                                        ? helmEnclosure(id) : 0.f;
            const float shaftMax = (launch  ? outboardPropSpeed
                                    : sport ? cruiserPropSpeed
                                            : yachtPropSpeed) *
                                   60.f / glm::two_pi<float>();
            const auto immersion = [&](glm::vec3 p) { return m_desc.level + waterAt({p.x, p.z}) - p.y; };
            const auto local = [&](float x, float height, float station) {
                return glm::vec3(hull.transform * glm::vec4(x, height, -station, 1.f));
            };
            for (unsigned i = 0; i < 2; ++i) {
                const float side = i == 0 ? -1.f : 1.f;
                const auto point = [&](float beam, float height, float station) {
                    return local(side * beam, height, station);
                };
                // Sample the same chines as the spray fans, even if graphics disable spray.
                const float line = launch || sport ? 0.f : kHullCentre + demo::yacht::draft - demo::yacht::half.y;
                const float depth = immersion(pilot   ? point(pilotChine, line, pilotStation)
                                              : m_craft ? point(m_craft.half.x * .73f, line, m_craft.half.z * .7f)
                                              : launch ? point(.84f, line, 2.1f)
                                              : sport  ? point(1.35f, line, 3.85f)
                                                       : point(2.2f, line, 15.f));
                const float flank = immersion(m_craft  ? point(m_craft.half.x * .9f, line, m_craft.half.z * .16f)
                                              : launch ? point(.99f, line, .48f)
                                              : sport  ? point(1.65f, line, .8f)
                                                       : point(demo::yacht::half.x, line, 3.f));
                const float contact =
                    sport || pilot ? .55f * glm::smoothstep(-.77f, -.30f, depth) + .45f * glm::smoothstep(-.65f, .02f, flank)
                    : launch ? .55f * glm::smoothstep(-.49f, -.12f, depth) + .45f * glm::smoothstep(-.34f, .08f, flank)
                            : .38f * glm::smoothstep(-.65f, .05f, depth) + .62f * glm::smoothstep(-.65f, .1f, flank);
                const auto atSide = pilot  ? point(pilotChine, line, pilotStation)
                                    : m_craft ? point(m_craft.half.x * .83f, line, m_craft.half.z * .6f)
                                    : launch ? point(.92f, line, 1.8f)
                                    : sport  ? point(1.55f, line, 3.f)
                                             : point(3.6f, line, 9.f);
                audioBoat.bow[i].update(mix, i, kind, atSide, depth, speed, contact, dt, glm::distance(eye, atSide),
                                        enclosure, m_audio.bank, 0.f, ship.m_slam.sides()[i], hullVoice, settled);
            }

            // The launch slot covers singles, Pilot's two shafts and Angler's three outboards.
            const auto count = engineCount(id);
            // Share the single outboard's sound power between the independent voices of a bank.
            const float motorGain = (craftOutboards(id) || pilot) ? .72f / std::sqrt(float(count))
                                    : m_craft.rigged() ? .36f
                                    : launch           ? .72f
                                    : sport            ? .806f + .151f * load
                                                       : .57f;
            const bool outboards = launch && (!m_craft || craftOutboards(id));
            const bool recorded = outboards || jet || spark || sport || pilot;
            std::array<InboardSource, SportDiesels::count> diesels{};
            for (unsigned i = 0; i < audioBoat.engines.size(); ++i) {
                if (i >= count || (m_craft.rigged() && load < .015f) || (!recorded && ship.m_revs.crank[i] <= 0.f)) {
                    audioBoat.engines[i].stop(mix);
                    continue;
                }
                const float side = i == 0 ? -1.f : 1.f;
                const auto hub = driveHub(ship, id, i);
                // Estimated positions under the jet seat or aft of Pilot's wheelhouse.
                const auto at = (jet || spark) ? local(0.f, kHullCentre + .14f, .32f - m_craft.dynamics.drives[i].intake.z)
                                : pilot ? local(PilotDrive::hub(i).x, .24f, -2.35f) // estimated V-drive engine beds
                                : launch ? glm::vec3(hub[3]) + glm::vec3(hub[1]) * .94f
                                : sport ? local(side * TwinDrive::sternPivot.x, .36f, -TwinDrive::sternPivot.z + 1.4f)
                                        : local(side * 1.65f, 1.f, -8.f);
                // The gauges show the same cranks.
                audio::EngineInput input{.rpm = ship.m_revs.crank[i],
                                         .load = load,
                                         .propRpm = demand * shaftMax,
                                         .waterSpeed = -glm::dot(velocity, glm::vec3(hub[2])),
                                         .propImmersion = driveImmersion(ship, id, i)};
                if (recorded) {
                    // Let the recorded stop play even after the crank reaches zero.
                    audioBoat.engines[i].stop(mix);
                    const float distance = glm::distance(eye, at);
                    const audio::Emitter emitter{.position = at, .velocity = velocity, .minDistance = sport ? 14.f : 11.f,
                                                 .maxDistance = 650.f, .rolloff = .75f, .doppler = aboard ? 0.f : 1.f};
                    const float gain = motorGain * (1.f - glm::smoothstep(320.f, 600.f, distance));
                    if (pilot) {
                        input.load = driveLoad(ship, i);
                        input.propRpm = pilotShaftRpm(i);
                        // The recorded starter already includes the flare heard in neutral.
                        // The bench shows it on the needle without fading in the running layer.
                        if (input.load == 0.f && m_craft.pilotDrive.starters.sinceStart(i) < PilotDrive::catchTime + 1.1f)
                            input.rpm = std::min(input.rpm, PilotDrive::idle);
                        input.cabin = enclosure;
                        const bool bridge = aboard && m_riderView && !m_drone && !m_transfer.active() &&
                                            !m_strategy && !pilotLowerHelm();
                        m_pilotSounds[i].update(mix, {InboardSource{input, emitter, gain, distance, i, bridge}});
                        continue;
                    }
                    if (jet || spark) {
                        input.load = driveLoad(ship, i);
                        input.propRpm = input.rpm;
                        const InboardSource source{input, emitter, gain, distance};
                        if (jet) m_jetSound.update(mix, {source});
                        else m_sparkSound.update(mix, {source});
                        continue;
                    }
                    if (sport) {
                        input.propRpm *= ship.m_revs.ratio(i);
                        input.cabin = aboard && m_riderView ? 1.f : 0.f;
                        diesels[i] = {input, emitter, gain, distance};
                        diesels[i].startMs = ship.m_starters.startMs[i];
                        continue;
                    }
                    if (m_craft) {
                        const auto& drive = m_craft.dynamics.drives[i];
                        const bool twin = m_craft.type == FleetBoat::Squall;
                        input.propRpm = drive.rpm * (twin ? Squall400::propRated : Angler115::propRated);
                        input.load = driveLoad(ship, i);
                    }
                    input.propRpm *= ship.m_revs.ratio(i);
                    if (!m_craft) m_rivaroSound.update(mix, input, emitter, gain, distance, i);
                    else if (m_craft.type == FleetBoat::Angler) m_anglerSounds[i].update(mix, input, emitter, gain, distance, i);
                    else {
                        // Her wheelhouse stands between the crew and the outboards. How much it takes is an estimate by ear.
                        m_squallSounds[i].update(mix, input, emitter, gain * glm::mix(1.f, .71f, enclosure), distance, i);
                    }
                    continue;
                }
                auto profile = VehicleAudio::profile(kind, i, shaftMax);
                if (m_craft) {
                    const auto& d = m_craft.dynamics.drives[i];
                    const bool aux = m_craft.rigged();
                    profile.seed = 4100u + unsigned(m_craft.type) + i * 336u;
                    profile.cylinders = aux ? 2u : 4u;
                    profile.ratedRpm = aux ? 5500.f : 7400.f;
                    profile.ratedPropRpm = aux ? 1767.f : profile.ratedRpm;
                    profile.propPitch = aux ? .25f : .185f;
                    profile.hullResonance = aux ? .12f : .34f;
                    profile.washGain = aux ? .19f : .27f;
                    input.propRpm = d.rpm * profile.ratedPropRpm;
                    input.load = std::abs(d.command);
                    if (m_craft.type == FleetBoat::Thunder) {
                        profile.cylinders = 8;
                        profile.ratedRpm = 5250.f;
                        profile.ratedPropRpm = 3100.f;
                        profile.propPitch = .71f;
                        input.propRpm = d.rpm * (3100.f + 915.f * m_craft.boost);
                    }
                }
                input.propRpm *= ship.m_revs.ratio(i);
                audioBoat.engines[i].update(mix, profile, input, at, velocity, motorGain,
                                            launch ? 11.f : 42.f,
                                            glm::distance(eye, at), aboard);
            }
            if (sport) m_sportSound.update(mix, diesels);
        };
        updateBoat(Vessel::Bowrider, m_audio.launch);
        updateBoat(Vessel::Cruiser, m_audio.cruiser);
        updateBoat(Vessel::Yacht, m_audio.yacht);
        // The electric lift still works with a stopped crank. Mount the pump at the fixed pin of each ram.
        if (hasOutboards() && (m_strategy || atHelm) && !capsized()) {
            const auto pin = OutboardTilt::rivaro.hinge + OutboardTilt::rivaro.foot;
            std::array<OutboardSound::Drive, FleetBoat::outboards.size()> drives;
            const auto count = engineCount(Vessel::Bowrider);
            for (unsigned i = 0; i < count; ++i) {
                const glm::vec3 pump = m_craft ? m_craft.outboardPump(i) : glm::vec3(0, pin.x, pin.y);
                drives[i] = {m_boat.transform * glm::vec4(pump, 1),
                             driveHub(*this, Vessel::Bowrider, i)[3],
                             engineTilt().moving() ? driveImmersion(*this, Vessel::Bowrider, i) : 0.f};
            }
            m_tiltSound.update(mix, engineTilt(), std::span(drives).first(count), dt, tiltLimit(), m_boatSpeed);
        } else if (hasSternDrives() && (m_strategy || atHelm) && !capsized()) {
            // Both pumps are under the aft deck. Neither screw leaves the water in running trim.
            std::array<OutboardSound::Drive, 2> drives;
            for (unsigned i = 0; i < drives.size(); ++i)
                drives[i] = {m_boat.transform * glm::vec4(TwinDrive::trimPump(i), 1), {}, 1.f};
            m_tiltSound.update(mix, m_sportTrim, drives, dt, TwinDrive::stroke, m_boatSpeed,
                               atStation ? OutboardSound::Mount::SternHelm : OutboardSound::Mount::SternOutside);
        } else {
            m_tiltSound.silence(mix);
        }
        const auto& cruiser = m_strategy ? vessel(Vessel::Cruiser) : static_cast<const VesselMotion&>(*this);
        if (cruiser.m_cruiser && !m_craft && !cruiser.capsized())
            m_roofSound.update(mix, m_roof, touch, cruiser.m_boat.transform, std::abs(cruiser.m_throttle), dt);
        else
            m_roofSound.silence(mix);
        if (hasWheelhouse() && !capsized()) {
            m_hatchSound.update(mix, m_craft.hatch, previousLid, m_boat.transform);
            m_windlassSound.update(mix, m_craft.anchor, m_boat.transform, dt);
        } else {
            m_hatchSound.silence(mix);
            m_windlassSound.silence(mix);
        }
        if (m_craft.type == FleetBoat::Jet && !capsized())
            m_topSound.update(mix, m_craft.bimini, m_boat.transform);
        else
            m_topSound.silence(mix);
        const auto& launch = vessel(Vessel::Bowrider);
        // One boat's gate at a time: the one on board, in Strategy the Bowrider's. Another boat starts in silence.
        const bool jet = m_craft.type == FleetBoat::Jet;
        const auto& host = jet ? static_cast<const VesselMotion&>(*this) : launch;
        const bool heard = (jet || m_strategy || (!m_craft && m_model == Vessel::Bowrider)) && !m_car && !flying() && !host.capsized();
        const auto* gate = heard ? &screenGate() : nullptr;
        if (gate != std::exchange(m_heardGate, gate)) m_gateSound.silence(mix);
        if (gate) m_gateSound.update(mix, *gate, jet ? ScreenGate::jet : ScreenGate::bowrider, host.m_boat.transform);
    }

    bool m_startInGear = false;

    // One key for the whole bank. With a single lever, releasing it selects neutral. Raised outboards start too:
    // the tilt then limits their throttle, and OutboardCooling stops the ones that get no water.
    void ignition(bool press, float thrust) {
        m_startInGear = thrust != 0.f;
        if (!press || (m_keyOff && m_startInGear)) return;
        m_keyOff = !m_keyOff;
        m_throttle = 0;
        if (!m_keyOff) {
            const auto& interval = m_craft.type == FleetBoat::Pilot ? m_intervals.pilot
                                 : m_craft.type == FleetBoat::Squall ? m_intervals.squall
                                 : m_craft.type == FleetBoat::Angler ? m_intervals.angler
                                 : isYacht() ? m_intervals.yacht : m_intervals.cruiser;
            auto& clock = m_craft.type == FleetBoat::Pilot ? m_craft.pilotDrive.starters : m_starters;
            clock = interval.schedule(engineCount(m_model), m_starterRandom);
            if (m_craft)
                for (auto& engine : m_craft.cooling) engine.start();
            else
                m_launchCooling.start();
        } else {
            m_starters = {};
            if (m_craft.type == FleetBoat::Pilot) m_craft.pilotDrive.starters = {};
            for (auto& d : m_craft.dynamics.drives) d.rpm = d.command = d.load = d.massFlow = d.exitSpeed = 0;
        }
    }

    void setHelmInput(float thrust, float turn, float dt) {
#ifdef CRUISER_STUDIO
        m_director.helm(sectionTime, thrust, turn);
#endif
        if (capsized()) return;
        m_throttle = m_keyOff ? 0.f : glm::mix(m_throttle, std::max(m_craft ? -1.f : -.4f, thrust), 1.f - std::exp(-5.f * dt));
        m_rudder = glm::mix(m_rudder, turn, 1.f - std::exp(-(m_cruiser ? 10.f : 7.f) * dt));
    }

    void driveInput(Context& c, double frameDt, bool active) {
        const auto& input = c.app.input();
        using Button = app::GamepadButton;
        using Axis = app::GamepadAxis;
        const bool pad = active && ownsGamepad() && !ImGui::GetIO().WantTextInput;
        const auto press = [&](Button button) { return pad && input.gamepadPressed(button); };
        const auto hold = [&](Button button) { return pad && input.gamepadDown(button); };
        // Use physical driving and flight keys regardless of keyboard layout or stale ImGui navigation focus.
        const auto routeKey = [&](int code) {
            return (flying() || m_car) && active && !ImGui::GetIO().WantTextInput && input.keyPressed(code);
        };
        if (!m_strategy && active && (input.pressed(m_nextCruise) || routeKey(SDL_SCANCODE_F)))
            takeHelm(m_rescue ? 0 : m_menu->nextRoute(m_cruiseIndex));
        else if (!m_strategy && active && (input.pressed(m_relaunch) || routeKey(SDL_SCANCODE_R)))
            resetHelm();
        else if (atFinder()) {
            surveyControls(c.app, active && !ImGui::GetIO().WantTextInput);
            return;
        } else if (active && m_rescue && m_rescue->canUseReceiver() && !ImGui::GetIO().WantTextInput &&
                 rescue::callForSignal(c.app))
            m_rescue->requestSignal();
        if (active && (!m_strategy || !m_strategy->transitioning()) &&
            (input.pressed(m_chase) || routeKey(SDL_SCANCODE_C) || m_pressedPads[Chase] ||
             ((!freeHelm() || !m_helmHud) && press(Button::RightStick)))) {
            if (m_car)
                driveView(false);
            else if (flying())
                planeView(false);
            else
                chaseView();
        }
        const auto held = [&](int code) { return active && !ImGui::GetIO().WantTextInput && input.keyDown(code); };
        // Release the zoom chord in either order without sounding a short blast.
        const bool zoomPad = usesVerticalPad() && hold(Button::RightStick);
        m_zoomingOut = hold(Button::DpadDown) && (zoomPad || m_zoomingOut);
        m_hornPressed = active && usesVerticalPad() &&
                        (held(SDL_SCANCODE_J) || (hold(Button::DpadDown) && !m_zoomingOut) || m_pressedPads[Horn]);
        // Quench already applies a stick dead zone. Digital keys and touch keep priority even with a pad attached.
        const auto throttle = [&](float digital) {
            return !pad || digital != 0.f ? digital : input.gamepadAxis(Axis::RightTrigger) - input.gamepadAxis(Axis::LeftTrigger);
        };
        const auto stick = [&](float digital, Axis axis) {
            return !pad || digital != 0.f ? digital : input.gamepadAxis(axis);
        };
        const auto horizontal = [&] {
            return stick(float(held(SDL_SCANCODE_D) || held(SDL_SCANCODE_RIGHT) || m_pressedPads[Right]) -
                             float(held(SDL_SCANCODE_A) || held(SDL_SCANCODE_LEFT) || m_pressedPads[Left]),
                         Axis::LeftX);
        };
        const auto glance = [&](float yawLimit) {
            const auto pads = helmPads(c.app);
            m_deckLook.update(
                c.app, float(std::min(frameDt, .1)),
                [&](glm::vec2 point) {
                    if (freeHelm() && m_helmHud) {
                        const helm::Console::Layout layout(c.app, m_helmConsole, equipment());
                        return layout.hit(point) == Count && !layout.panel.contains(point);
                    }
                    if (c.app.mobile() && pads.hit(point) != Count) return false;
                    if (showEngineMenu() &&
                        (m_engineMenu.mouse || m_engineMenu.finger || engineLayout(c.app).panel.contains(point)))
                        return false;
                    return !m_rescue || point.y > c.app.safeArea().y + 90;
                },
                yawLimit);
        };
        if (m_car) {
            if (routeKey(SDL_SCANCODE_V) || press(Button::North) || m_pressedPads[ViewPad]) driveView(!m_hood);
            m_driveInput = {throttle(float(held(SDL_SCANCODE_W) || held(SDL_SCANCODE_UP) || m_pressedPads[Ahead]) -
                                     float(held(SDL_SCANCODE_S) || held(SDL_SCANCODE_DOWN) || m_pressedPads[Reverse])),
                            horizontal(), held(SDL_SCANCODE_SPACE) || hold(Button::West) ||
                                              (m_pressedPads[Ahead] && m_pressedPads[Reverse])};
        } else if (flying()) {
            if (m_strategy && routeKey(SDL_SCANCODE_R)) {
                resetStrategyPlane();
                planeView(false);
            }
            if (routeKey(SDL_SCANCODE_I) || press(Button::LeftStick) || m_pressedPads[Ignition])
                m_plane.toggleEngine();
            m_plane.input = {throttle(float(held(SDL_SCANCODE_W) || m_pressedPads[Ahead]) -
                                      float(held(SDL_SCANCODE_S) || m_pressedPads[Reverse])),
                             horizontal(),
                             stick(float(held(SDL_SCANCODE_DOWN) || m_pressedPads[NoseUp]) -
                                       float(held(SDL_SCANCODE_UP) || m_pressedPads[NoseDown]),
                                   Axis::LeftY),
                             float(held(SDL_SCANCODE_E) || hold(Button::RightShoulder) || m_pressedPads[RudderRight]) -
                                 float(held(SDL_SCANCODE_Q) || hold(Button::LeftShoulder) || m_pressedPads[RudderLeft])};
            if (active && m_helmConsole.lever)
                m_plane.input.power = std::clamp((*m_helmConsole.lever - m_plane.throttle) * 15.f, -1.f, 1.f);
            if (active && m_helmConsole.stick != glm::vec2{}) {
                m_plane.input.roll = m_helmConsole.stick.x;
                m_plane.input.pitch = m_helmConsole.stick.y;
            }
            if (routeKey(SDL_SCANCODE_SPACE) && !m_plane.grounded)
                m_plane.throttle = m_plane.throttle >= .99f ? 0.f : 1.f;
            if ((!m_strategy || !m_strategy->transitioning()) &&
                (routeKey(SDL_SCANCODE_V) || press(Button::North) || m_pressedPads[ViewPad]))
                nextPlaneView();
            if (m_cockpit && active) glance(165.f);
            if (routeKey(SDL_SCANCODE_X)) m_plane.flapStep = std::min(3, m_plane.flapStep + 1);
            if (routeKey(SDL_SCANCODE_Z)) m_plane.flapStep = std::max(0, m_plane.flapStep - 1);
            if (m_pressedPads[Flaps] || press(Button::West)) m_plane.flapStep = (m_plane.flapStep + 1) % 4;
        } else {
            if (riderViews() && active && !capsized() && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_V) || press(Button::North) || m_pressedPads[ViewPad]))
                riderView((m_riderView + 1) % (1 + riderViews()));
            if (m_riderView && active) glance(105.f);
            const bool turboPad = m_craft.type == FleetBoat::Thunder && active && (m_pressedPads[Turbo] || hold(Button::West));
            m_craft.boostHeld = m_craft.type == FleetBoat::Thunder && !capsized() &&
                                (turboPad || held(SDL_SCANCODE_LSHIFT) || held(SDL_SCANCODE_RSHIFT));
            const float thrust = turboPad || m_pressedPads[Ahead] || m_pressedPads[Reverse]
                                     ? float(turboPad || m_pressedPads[Ahead]) - float(m_pressedPads[Reverse])
                                 : active ? m_helmConsole.lever.value_or(throttle(input.axis(m_astern, m_ahead)))
                                          : 0.f;
            const float turn = m_pressedPads[Right] || m_pressedPads[Left]
                                   ? float(m_pressedPads[Right]) - float(m_pressedPads[Left])
                               : active && m_helmConsole.stick.x != 0 ? m_helmConsole.stick.x
                               : active ? stick(input.axis(m_port, m_starboard), Axis::LeftX)
                                        : 0.f;
            const float dt = float(std::min(frameDt, 0.1));
            if (active && atIgnition() && !ImGui::GetIO().WantTextInput)
                ignition(input.keyPressed(SDL_SCANCODE_I) || press(Button::LeftStick) || m_pressedPads[Ignition], thrust);
            if (active && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_K) || press(Button::South) || m_pressedPads[MoorPad]))
                toggleMooring();
            // Gameplay aid while tied up. Leave the ignition and idle wash alone.
            if (madeFast())
                m_throttle = m_rudder = 0.f;
            else
                setHelmInput(m_craft.anchor.stowed() ? thrust : std::clamp(thrust, -kAtAnchor, kAtAnchor), turn, dt);
            // On a rescue the pad's button works the receiver and the searchlight.
            if (hasHatch() && active && !capsized() && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_G) || (!m_rescue && press(Button::West)) || m_pressedPads[Hatch])) {
                auto& open = hasWheelhouse()   ? m_craft.hatch.open
                             : m_craft         ? m_craft.bimini.open
                             : hasScreenGate() ? m_launchGate.open
                                               : m_roof.open;
                open = !open;
            }
            if (hasSearchlight() && !m_rescue && active && !capsized() && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_N) || (!hold(Button::RightStick) && press(Button::DpadRight)) ||
                 m_pressedPads[LampPad]))
                m_craft.lamps.search = !m_craft.lamps.search;
            if (hasWipers() && active && !capsized() && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_O) || (!zoomPad && press(Button::DpadUp)) || m_pressedPads[WiperPad]))
                wipers().next();
            if (hasAnchor() && active && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_X) || (!hold(Button::RightStick) && press(Button::DpadLeft)) ||
                 m_pressedPads[AnchorPad]))
                switchAnchor(!m_craft.anchor.down);
            // On the Jet 190 that is the top, so her gate has H and the right bumper, which no trim needs there.
            if (hasFoldingTop() && hasScreenGate() && active && !capsized() && !ImGui::GetIO().WantTextInput &&
                (input.keyPressed(SDL_SCANCODE_H) || (!m_rescue && press(Button::RightShoulder)) || m_pressedPads[ScreenPad]))
                m_craft.gate.open = !m_craft.gate.open;
            if (hasTilt() && active && !capsized() && !ImGui::GetIO().WantTextInput)
                engineTilt().press(int(held(SDL_SCANCODE_E) || hold(Button::RightShoulder) || m_pressedPads[SheetOut]) -
                                   int(held(SDL_SCANCODE_Q) || hold(Button::LeftShoulder) || m_pressedPads[SheetIn]));
            if (m_craft.rigged() && active && !capsized() && !ImGui::GetIO().WantTextInput) {
                auto& rig = m_craft.control;
                if (input.keyPressed(SDL_SCANCODE_G) || press(Button::West) || m_pressedPads[Canvas])
                    rig.canvas = 1.f - rig.canvas;
                const float ease = float(held(SDL_SCANCODE_E) || hold(Button::RightShoulder) || m_pressedPads[SheetOut]) -
                                   float(held(SDL_SCANCODE_Q) || hold(Button::LeftShoulder) || m_pressedPads[SheetIn]);
                rig.sheetLimit = std::clamp(rig.sheetLimit + ease * dt, 0.f, glm::half_pi<float>());
            }
        }
    }

    bool tacticalView() const { return m_strategy && !manualStrategy(); }

    // Quench draws the clouds as one sheet where the device has no room for their volumes.
    bool flatClouds() const { return m_stats.clouds == render::Clouds::Layer; }

    template <class Settings>
    void weatherVisibility(Settings& view, bool snow) const {
        // The storm bank draws its own curtains. In chart view keep clouds in reflections
        // and lighting, leaving the sightline to vessels clear even above cloud base.
        view.rainShafts = !tacticalView() && !(view.stormSky && marchedClouds(view.clouds) && !flatClouds());
        if constexpr (requires {
                          view.cloudsOverScene;
                          view.rainShaftDensity;
                      }) {
            view.cloudsOverScene = !tacticalView();
            // The snow shader uses four times the optical density of rain.
            view.rainShaftDensity = snow                             ? .014f
                                    : m_spit && m_spitWeather.shower ? 1.65f
                                    : m_showering                    ? showerVeil()
                                                                     : .056f;
        } else if (m_strategy || m_helm) {
            // Older Quench builds have only the full-strength veil or local precipitation alone.
            view.rainShafts = false;
        }
    }

    // How dense the rain of a shower hangs, against the engine's own. From afar a curtain that hides the horizon behind
    // it in its middle and lets it through at its edges; within it the sight is about a kilometre, as in heavy rain of
    // some 40 mm an hour. The dense veil comes with the rain at the camera: from afar it would be a wall.
    static constexpr float kShowerVeil = 1.3f, kShowerThick = 2.7f, kShowerDusk = .45f;
    float showerVeil() const {
        // Around sunset the clouds still glow, but Quench lights the rain by the darker air at the camera. A dense curtain
        // would stand under its cloud as a black block. The last light shines through a thin one, as in photographs.
        const float dusk = glm::smoothstep(3.5f, -.2f, m_elevation) * glm::smoothstep(-13.f, -7.f, m_elevation);
        return glm::mix(glm::mix(kShowerVeil, kShowerDusk, dusk), kShowerThick, m_weather.precipitation(camera.eye()));
    }

    // The showers of the great bay pass in the weathers that have both a sun and heaps of cloud.
    bool showery() const {
        if (!m_isles || !m_survey || m_showers == BayShowers::Frequency::Never || m_strategy || tacticalView())
            return false;
        const auto id = kSkies[std::size_t(m_sky)].id;
        return id == "fair" || id == "cloudy" || id == "trades";
    }

    // Puts the showers of this moment into the engine's weather. The wind freshens with them around the camera, for the
    // plants and the water in sight. What reads the wind on the CPU goes by its own place (windAt).
    void passShowers() {
        const bool now = showery();
        if (now != m_showering) {
            m_weather.clearCells();
            m_shower = {};
            m_showering = now;
            for (auto& coat : m_coats) coat.soaked = now ? 0.f : -1.f;
            m_ashore.soaked = now ? 0.f : -1.f;
        }
        if (!now) return;
        auto air = m_weather.settings();
        m_passing.place(kShowersCross, air.wind.direction * air.wind.speed, marineSky(), m_showers);
        m_passing.at(m_weather.time(), m_weather.airOffset());
        for (int i = 0; i < BayShowers::slots; ++i) {
            auto& id = m_shower[std::size_t(i)];
            const auto cell = m_passing.cell(i);
            if (!id || !m_weather.setCell(id, cell)) id = m_weather.addCell(cell);
        }
        const auto eye = camera.eye();
        const float fresh = (m_passing.freshens({eye.x, eye.z}) - 1.f) / BayShowers::freshest;
        const float gusts = std::max(kSkies[std::size_t(m_sky)].gusts, .45f * fresh);
        if (std::abs(gusts - air.wind.gusts) > .004f) {
            air.wind.gusts = gusts;
            m_weather.setSettings(air);
        }
    }

    // The wind at a point, with what a shower adds to it there.
    glm::vec3 windAt(glm::vec3 at) const {
        const auto wind = m_weather.windAt(at);
        return m_showering ? wind * m_passing.freshens({at.x, at.z}) : wind;
    }

    // How deep the camera is in a shower, for the light: under its cloud the sky closes, and in its rain the horizon is
    // lost in a pale grey, not a dark one, since the sun stands on the water all around (photographs in README.md,
    // "Passing showers").
    float inShower() const {
        if (!m_showering) return 0.f;
        const auto eye = camera.eye();
        return std::max(.35f * m_passing.shade({eye.x, eye.z}), .92f * m_weather.precipitation(eye));
    }

    // Quench closes the sky by the mean cover within 6 km, which a single cloud hardly moves. So the grey of a closed
    // sky comes from here.
    static Daylight inTheRain(Daylight day) {
        auto& e = day.environment;
        const auto grey = [](glm::vec3& c, float bright) {
            c = glm::vec3(.94f, 1.f, 1.07f) * (bright * glm::dot(c, glm::vec3(.2126f, .7152f, .0722f)));
        };
        grey(e.skyAmbient, 1.3f);
        grey(e.fogColor, 1.f);
        grey(e.skyHorizon, 1.f);
        grey(e.skyZenith, 1.6f);
        grey(e.hazeColor, 1.f);
        // The sea mirrors the sky without the veil of the rain before it.
        e.atmosphere = 0.f;
        // A low sun shines in under the cloud, and little of it comes through a kilometre of rain.
        day.sunColor *= .4f;
        return day;
    }

    // 1 under a storm's clouds, 0 over them and in any other weather.
    float inStorm() const { return settings.stormSky ? 1.f - aboveWeather() : 0.f; }

    void meterView() {
        const float room = m_survey ? m_yard.shelter(camera.eye(), m_desc.level) : 0.f;
        const float daylight = m_night ? 0.f : glm::smoothstep(-7.f, 9.f, m_elevation);
        const float outside = m_night ? 0.f : .5f * (1.f - inStorm());
        // Let details in the shed set the exposure even when the sea fills much of the doorway.
        // At night the work lights supply the contrast. Leave the darkness outside the doors intact.
        const float inside = glm::mix(.19f, settings.stormSky ? .49f : .84f, daylight);
        settings.eyeAdaptation = m_eyeAdaptation.value_or(glm::mix(outside, inside, room));
        settings.eyeHighlightWeight = m_eyeHighlights.value_or(1.f - .83f * daylight * room);
    }

    void applyConditions() {
        settings.clouds = m_clouds ? Clouds::Volumetric : Clouds::Off;
        if ((m_helm || m_strategy) && !m_manualGraphics) {
            m_menu->apply(settings);
            // The exterior grid must cover both tips of the 11 m wing and the tail.
            // Keep the smaller cockpit cells inside, without adding probes or rays.
            if (flying() && !m_cockpit &&
                (settings.indirectLight == IndirectLight::Hybrid || settings.indirectLight == IndirectLight::Gather))
                settings.probeSpacing = CayRig::exteriorProbeSpacing;
        }
        settings.ambientOcclusion = (m_cruiser || coastalView()) && settings.water != Water::Low
                                        ? AmbientOcclusion::ScreenSpace
                                        : AmbientOcclusion::None;
        settings.stormSky = stormSky();
        // The palette lights the storm bank itself. Over its base the clouds have their own light (applySun).
        settings.cloudAdaptation = glm::mix(.35f, .12f, inStorm());
        meterView();
        // The sun dazzles the lens: one small pass, skipped while it is out of the picture.
        settings.sunGlare = m_sunGlare;
        // Louvres, railings and stairs whose spacing nears a pixel would flash as a whole.
        settings.flickerFilter = m_flickerFilter;
        settings.marineClouds = marineSky();
        // The deck drifts slowly relative to a cube texel. Lightning is evaluated every frame on the water.
        const bool high = settings.water == Water::High;
        const bool low = settings.water == Water::Low;
        const bool detailed = high && settings.marineClouds && (coastalView() || m_cruiser);
        settings.occlusionRays = detailed ? 4 : 2;
        settings.occlusionRadius = coastalView() ? 1.72f : detailed ? 0.54f : 1.f;
        // Hulls, glass and chrome mirror the sea, the sky and each other. Rays see what is off the screen;
        // the screen's own image stands in on a device without them, the sky alone at the lowest level.
        const bool mirrors = !m_menu || m_menu->mirrors() > 0;
        settings.reflections = !mirrors                                          ? Reflections::Sky
                               : m_hullRays && m_menu && m_menu->canTraceWater() ? Reflections::RayTraced
                               : !low && settings.marineClouds && (coastalView() || m_cruiser)
                                   ? Reflections::ScreenSpace
                                   : Reflections::Sky;
        // Lacquer, glass and polished steel are far below this. Brushed parts keep the sky's image.
        settings.reflectionRoughness = settings.reflections == Reflections::RayTraced ? .28f : .5f;
        // From here on a hull is small and mirrors little but the sky. Seen from the map's height nothing is traced.
        settings.reflectionRange = 112.f;
        // Keep nearby hulls and shoreline in screen reflections and occlusion while at the helm.
        // Coastal showcases and views outside the helm session retain the full depth range.
        settings.screenSpaceRange = m_cruiser && !coastalView() && m_helm ? 64.f : 0.f;
        // The clouds build up over the frames at twice the march's size, so half the pixels each way fill the screen.
        settings.cloudResolution = stormSky() && low ? 0.36f : high && settings.marineClouds ? 0.56f : 0.5f;
        settings.cloudSteps = stormSky() && !high ? (low ? 32 : 52) : 64;
        // The custom bank has visible gaps even when the precipitation map is fully closed. Among the clouds and over them
        // the sun is back, and what lies deeper has their shade: from where the camera is so far in the clouds that it
        // sees nothing of the change.
        settings.cloudShadows = !(inStorm() > .9f && marchedClouds(settings.clouds) && !flatClouds());
        // Glass and lacquer show the clouds in it: under half a degree to a texel.
        settings.skyCubeSize = low ? 64 : 256;
        // Clouds redraw all six faces on camera cuts and changes of sky mode.
        settings.skyCubeFacesPerFrame = 1;
        holdRays(settings, false);
        if (m_spit) {
            auto air = m_spitWeather;
            air.gather &= m_menu && m_menu->canTraceWater();
            // The camera's height switches the gathered light, so its rays keep their data for the way down.
            holdRays(settings, air.gather);
            air.configure(settings, camera.eye().y - m_desc.level, settings.marineClouds);
        }
        const SkyPreset& sky = kSkies[std::size_t(m_sky)];
        const int level = std::max(int(settings.water), 1);
        passShowers();
        const bool falls = sky.precipitation > 0.0f || (m_spit && m_spitWeather.shower) || m_showering;
        const bool snows = sky.temperature <= 0.0f;
        weatherVisibility(settings, snows);
        settings.rain = falls && !snows ? Rain(level) : Rain::Off;
        settings.snow = falls && snows ? Snow(level) : Snow::Off;
        settings.lightning = sky.lightning > 0.0f;
        settings.rainbow = m_showering;
        const auto focus = m_spit && m_spitWeather.shower ? camera.eye() : camera.target;
        m_weather.setWetnessFocus({focus.x, focus.z});
        m_scene->setWeather(m_weather);
        applyWaterColour(m_desc);
        applySun();
    }

    void controls(Context& c) override {
        (void)c;
        if (m_spit) {
            if (ImGui::Button("Chart (M)")) m_chart.open = !m_chart.open;
            if (ImGui::Button("Next view (C)")) spitView(m_spitCamera + 1);
            if (ImGui::Button("Overview (R)")) spitView(0);
            ImGui::Checkbox("Screen-space bounce", &m_spitWeather.bounce);
            if (ImGui::Button("Weather (F)")) nextSpitWeather();
            ImGui::SameLine();
            ImGui::TextUnformatted(m_spitWeather.shower ? "Passing shower" : kSkies[std::size_t(m_sky)].name);
            int minute = timeOfDay();
            if (ImGui::SliderInt("Time (T)", &minute, 0, 1439)) setTimeOfDay(float(minute));
            ImGui::Checkbox("Pause waves", &m_freeze);
            return;
        }
        ImGui::PushItemWidth(itemWidth());
        if (!m_strategy) {
            if (ImGui::Button(m_helm ? "Release helm" : "Drive selected boat")) {
                if (m_helm)
                    releaseHelm();
                else
                    takeHelm(m_craft ? m_cruiseIndex : isYacht() ? 6 : m_cruiser ? 0 : 5);
            }
            if (m_helm) ImGui::TextWrapped("W/S ahead or reverse, A/D steer, C chase view, R reset, F next cruise, B fleet.");
            if (m_helm && m_craft.type == FleetBoat::Spark)
                ImGui::TextWrapped("V cycles chase, seated and tucked rider views.");
            if (m_helm && m_craft.type == FleetBoat::Jet)
                ImGui::TextWrapped("V switches between chase and deck views. G folds or unfolds the top.");
            if (m_helm && hasWheelhouse())
                ImGui::TextWrapped("V switches between chase and wheelhouse views. G slides the roof hatch, N is the searchlight, O the wipers, X the anchor.");
            if (m_helm && m_craft.type == FleetBoat::Angler)
                ImGui::TextWrapped("V switches between chase and helm views. O is the wiper.");
            if (m_helm && m_craft.type == FleetBoat::Pilot)
                ImGui::TextWrapped("V switches between chase, wheelhouse and flybridge views. N is for the searchlights, O for the wipers.");
            if (m_helm && hasScreenGate())
                ImGui::TextWrapped("%s opens or closes the walk-through gate in the windscreen.", hasFoldingTop() ? "H" : "G");
            if (ImGui::Button("Storm at sea")) storm(false);
            ImGui::SameLine();
            if (ImGui::Button("Storm cruise")) storm(true);
            if (ImGui::Button("Island town")) waterfront();
            ImGui::SameLine();
            if (ImGui::Button("Day cruise")) dayCruise();
            if (ImGui::Button("Morning cruise")) dayCruise(true);
            if (ImGui::Button("Bowrider at pier")) waterfront(true);
            ImGui::SameLine();
            if (ImGui::Button("Yacht at night")) nightCruise(false);
            ImGui::Separator();
        }
        int minute = timeOfDay();
        const auto time = std::format("{:02}:{:02}", minute / 60, minute % 60);
        if (ImGui::SliderInt("Time of day", &minute, 0, 1439, time.c_str(), ImGuiSliderFlags_NoInput))
            setTimeOfDay(float(minute));
        if (ImGui::BeginCombo("Weather", kSkies[std::size_t(m_sky)].name)) {
            for (std::size_t i = 0; i < kSkies.size(); ++i)
                if (ImGui::Selectable(kSkies[i].name, m_sky == int(i))) selectWeather(int(i));
            ImGui::EndCombo();
        }
#if CRUISER_SIM_LOD
        if (!m_strategy) ImGui::Checkbox("Simulation LOD", &m_simulationLod);
        if (m_simulationLod)
            ImGui::TextWrapped("Skipped wind samples %d, moorings %d, spray probes %d", m_heldWind, m_heldFloaters,
                               m_skippedMist);
#endif
#if CRUISER_VISIBILITY
        ImGui::Checkbox("Occlusion by walls", &settings.occlusionCulling);
#if CRUISER_CLUSTER_LOD
        if (m_clusterPilot) {
            ImGui::SliderFloat("Cluster LOD error (px)", &settings.clusterLodErrorPixels, 0.f, 8.f, "%.2f");
            ImGui::Checkbox("Select cluster LOD on GPU", &settings.gpuClusterLod);
            if (settings.gpuClusterLod) {
                ImGui::Checkbox("Estimate GPU triangles on CPU", &settings.clusterLodAudit);
                [](auto& cfg, const auto& stats) {
                    if constexpr (requires {
                                      cfg.gpuDrivenClusters;
                                      stats.clusterLodLists;
                                  }) {
                        ImGui::Checkbox("GPU command lists", &cfg.gpuDrivenClusters);
                        if (cfg.gpuDrivenClusters) {
                            if constexpr (requires {
                                              cfg.clusterVisibilityBuffer;
                                              stats.clusterWorkspaceBytes;
                                          }) {
                                ImGui::Text("Cluster buffers %.1f / %.1f MiB%s", stats.clusterWorkspaceBytes / 1048576.,
                                            stats.clusterWorkspaceLimit / 1048576.,
                                            stats.clusterMemoryLimited ? " (limited)" : "");
                                ImGui::Checkbox("Instance visibility buffer", &cfg.clusterVisibilityBuffer);
                                if (cfg.clusterVisibilityBuffer) return;
                            }
                            ImGui::Checkbox("Scene Hi-Z", &cfg.clusterLodHiZ);
                            if constexpr (requires {
                                              cfg.clusterLodTemporalHiZ;
                                              stats.clusterDepthReused;
                                          }) {
                                if (cfg.clusterLodHiZ) {
                                    ImGui::Checkbox("Previous frame Hi-Z", &cfg.clusterLodTemporalHiZ);
                                    if constexpr (requires {
                                                      cfg.clusterLodAdaptiveHiZ;
                                                      stats.clusterDepthSavings;
                                                  }) {
                                        if (cfg.clusterLodTemporalHiZ) {
                                            ImGui::Checkbox("Adaptive Hi-Z", &cfg.clusterLodAdaptiveHiZ);
                                            if (stats.clusterDepthSavings >= 0)
                                                ImGui::Text("Sample: %.1f%% hidden%s",
                                                            stats.clusterDepthSavings * 100.f,
                                                            stats.clusterDepthBypassed ? " (Hi-Z paused)" : "");
                                        }
                                        ImGui::Text("Resident %.1f MiB, copied %u KiB%s",
                                                    stats.clusterResidentBytes / 1048576.f,
                                                    stats.clusterGeometryUploadBytes / 1024,
                                                    stats.clusterCutReused ? ", cached cut" : "");
                                    }
                                    if (stats.clusterDepthTemporal)
                                        ImGui::TextUnformatted(stats.clusterDepthReused ? "Reusing depth"
                                                                                        : "Building history");
                                }
                            }
                            ImGui::Text("%u lists, %u slots, %u depth levels", stats.clusterLodLists,
                                        stats.clusterLodCommands, stats.clusterDepthLevels);
                        }
                    }
                }(settings, m_stats);
            }
            ImGui::Text("LOD draws %u (%u GPU)", m_stats.clusterLodDraws, m_stats.clusterLodGpuDraws);
            if (!m_stats.clusterLodGpuDraws || settings.clusterLodAudit)
                ImGui::Text("LOD %llu / %llu triangles, %u proxies",
                            static_cast<unsigned long long>(m_stats.clusterLodDrawn),
                            static_cast<unsigned long long>(m_stats.clusterLodInput), m_stats.clusterLodProxies);
#if CRUISER_PAGES
            if (m_pages) {
                const auto& pages = m_pages->stats();
                ImGui::Text("Detail pages %u, pending %u, %.1f / %.0f MiB", pages.resident, pages.pending,
                            pages.bytes / 1048576., CoastPages::budget / 1048576.);
            }
#endif
            if (m_rockStream)
                ImGui::Text("Rock meshes %u, pending %u", m_rockStream->stats().resident,
                            m_rockStream->stats().pending);
        }
#endif
        ImGui::Checkbox("Cull triangle groups", &settings.clusterCulling);
        if (settings.clusterCulling) ImGui::Checkbox("Cull groups on GPU", &settings.gpuClusterCulling);
        ImGui::Checkbox("Distant shadow meshes", &settings.shadowLod);
        ImGui::Checkbox("Cache static sun shadows", &settings.cacheStaticShadows);
        bool share = settings.surfaceVertexBudget > 0;
        if (ImGui::Checkbox("Share plant animation", &share)) settings.surfaceVertexBudget = share ? 524288 : 0;
#endif
        auto& detail = settings.distanceDetail;
        ImGui::Checkbox("Distant blur", &detail.blur);
        ImGui::Checkbox("Reduce distant trees", &m_reduceTrees);
        ImGui::Checkbox("Rest distant palms", &detail.stopMotion);
        if (detail.blur || m_reduceTrees || detail.stopMotion) {
            ImGui::SliderFloat("Sharp to", &detail.start, 0.f, detail.end - 1.f, "%.0f m",
                               ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Far at", &detail.end, detail.start + 1.f, 300.f, "%.0f m",
                               ImGuiSliderFlags_AlwaysClamp);
        }
        ImGui::SliderFloat("Coastal grade", &m_grade, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::Checkbox("Clouds", &m_clouds);
        ImGui::Separator();
        if (!m_strategy) {
            const int first = int(Vessel::Yacht) + 1;
            int model = m_craft ? first + int(m_craft.type) - int(FleetBoat::Jet) : int(m_model);
            if (ImGui::Combo("Boat model", &model, kModels.data(), int(kModels.size()))) {
                if (m_harbour) {
                    const int route = model >= first                   ? CruiserMenu::jet + model - first
                                      : model == int(Vessel::Bowrider) ? 5
                                      : model == int(Vessel::Yacht)    ? 6
                                                                       : 0;
                    switchHarbour(route);
                } else if (model >= first)
                    takeHelm(CruiserMenu::jet + model - first);
                else
                    selectBoat(Vessel(model));
            }
            int view = int(m_view);
            if (ImGui::Combo("View", &view, kViewNames.data(), int(kViewNames.size()))) setView(View(view));
        }
        if (ImGui::BeginCombo("Sea", m_sea.preset < 0 ? "Custom" : kSeas[std::size_t(m_sea.preset)].name)) {
            for (std::size_t i = 0; i < kSeas.size(); ++i)
                if (ImGui::Selectable(kSeas[i].name, m_sea.preset == int(i))) setSea(int(i));
            ImGui::EndCombo();
        }
        bool sea = false;
        sea |= ImGui::SliderFloat("Wind", &m_sea.wind, 0.0f, 30.0f, "%.1f m/s");
        sea |= ImGui::SliderFloat("Wind from", &m_sea.windFrom, 0.0f, 360.0f, "%.0f deg");
        sea |= ImGui::SliderFloat("Swell", &m_sea.swell, 0.0f, 6.0f, "%.2f m");
        sea |= ImGui::SliderFloat("Swell period", &m_sea.swellPeriod, 6.0f, 16.0f, "%.1f s");
        sea |= ImGui::SliderFloat("Swell from", &m_sea.swellFrom, 0.0f, 360.0f, "%.0f deg");
        sea |= ImGui::SliderFloat("Choppiness", &m_sea.choppiness, 0.0f, 1.4f, "%.2f");
        sea |= ImGui::SliderFloat("Alignment", &m_sea.alignment, 0.0f, 1.0f, "%.2f");
        if (sea) {
            m_sea.preset = -1;
            applySea();
        }
        ImGui::Checkbox("Hold the waves", &m_freeze);
        if constexpr (CurrentSettings::supported) {
            ImGui::SeparatorText("Current");
            bool changed = ImGui::SliderFloat("Speed##current", &m_current.speed, 0.f, 3.f, "%.2f m/s",
                                              ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::SliderFloat("Flow towards", &m_current.bearing, 0.f, 360.f, "%.0f deg",
                                          ImGuiSliderFlags_AlwaysClamp);
            changed |=
                ImGui::SliderFloat("Turbulence", &m_current.turbulence, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::Checkbox("Wake foam & waves", &m_current.wake);
            changed |= ImGui::Checkbox("Propeller wash", &m_current.wash);
            if (!m_strategy) changed |= ImGui::Checkbox("Boat drift", &m_current.boat);
            if (changed) updateCurrent();
        }
        ImGui::Separator();
        int quality = int(settings.water);
        if (ImGui::Combo("Quality", &quality, "Off\0Low\0Medium\0High\0")) settings.water = Water(quality);
        ImGui::Checkbox("Waves on the GPU", &settings.waterCompute);
        bool shores = m_shores;
        if (ImGui::Checkbox("Shores", &shores)) setShores(shores); // the island as the water's bed
        ImGui::Checkbox("Reflections of the scene", &settings.waterReflections);
        ImGui::Checkbox("Caustics", &settings.waterCaustics);
        ImGui::Checkbox("Wakes", &settings.waterWakes);
        bool look = false;
        if (ImGui::BeginCombo("Water", kLooks[std::size_t(m_sea.look)].name)) {
            for (std::size_t i = 0; i < kLooks.size(); ++i)
                if (ImGui::Selectable(kLooks[i].name, m_sea.look == int(i))) {
                    m_sea.look = int(i);
                    look = true;
                }
            ImGui::EndCombo();
        }
        look |= ImGui::SliderFloat("Murkiness", &m_sea.murk, 0.25f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        look |= ImGui::SliderFloat("Foam", &m_sea.foam, 0.0f, 2.0f, "%.2f");
        look |= ImGui::SliderFloat("Whitecaps", &m_sea.caps, 0.0f, 2.0f, "%.2f");
        if (look) applySea();
        ImGui::Separator();
        float elevation = m_elevation;
        if (ImGui::SliderFloat("Sun elevation", &elevation, -9.0f, 80.0f, "%.0f deg")) setElevation(elevation);
        if (ImGui::SliderFloat("Sun azimuth", &m_azimuth, 0.0f, 360.0f, "%.0f deg")) m_minute = -1;
        if (ImGui::Checkbox("Night", &m_night)) {
            m_minute = -1;
            setLamps(m_night || m_elevation < 9.f);
        }
        bool lamps = m_lampsOn;
        if (ImGui::Checkbox("Lamps", &lamps)) setLamps(lamps);
        if (!m_strategy) {
            bool follow = m_follow;
            if (ImGui::Checkbox("Follow the boat", &follow)) followBoat(follow);
            ImGui::SameLine();
            if (ImGui::Button("Stern view")) sternView();
            bool sail = m_sail;
            if (ImGui::Checkbox("Cast off", &sail)) setSail(sail); // the boat as a body in the water
            if (m_sail && !m_helm && !capsized()) {
                ImGui::SliderFloat("Throttle", &m_throttle, -0.4f, 1.0f, "%.2f");
                ImGui::SliderFloat("Rudder", &m_rudder, -1.0f, 1.0f, "%.2f");
            }
        }
        ImGui::PopItemWidth();
    }

    void stats(Context& c) override {
        if (m_spit) return;
        (void)c;
        ImGui::TextWrapped("Waves %.2f m high (significant), the wind sea's peak %.0f m long, %.1f s",
                           double(m_waves.significantHeight()), double(m_waves.peakLength()),
                           double(m_waves.peakPeriod()));
        if (m_stats.water == Water::Off) {
            ImGui::TextWrapped("No water drawn");
            return;
        }
        ImGui::TextWrapped("4 cascades of %u x %u modes on the %s; %u rings, %u triangles", m_stats.waterModes,
                           m_stats.waterModes, m_stats.waterCompute ? "GPU" : "CPU", m_stats.waterRings,
                           m_stats.waterTriangles);
        ImGui::TextWrapped("The boat rides %.2f m over the level", double(m_boat.height));
        if (m_sail)
            ImGui::TextWrapped("Under way: %.1f m/s, %.0f%% of the hull under water", double(m_boatSpeed),
                               double(m_buoyancy.submerged(m_hull)) * 100.0);
    }

    Scene& scene() override { return *m_scene; }

    std::optional<glm::vec2> point(const Context& c, std::string_view name) const override {
        if (m_menu->open)
            if (const auto p = m_menu->point(name)) return p;
        if (m_logbook.opened) return m_logbook.button(c.app, name);
        if (showingDispatch()) return rescue::button(c.app, name, m_rescue->done());
        if (atFinder()) {
            if (name == "rescue_light") return pilotLight(c.app);
            if (name == "rescue_zoom") return rescue::button(c.app, name);
        }
        if (freeHelm() && m_helmHud && !m_menu->open && !m_harbourMenu.open &&
            (name.starts_with("hud_") || name.starts_with("motor_") || name.starts_with("helm_"))) {
            const helm::Console::Layout l(c.app, m_helmConsole, equipment());
            static constexpr std::pair<std::string_view, Pad> targets[]{
                {"hud_quick", Quick},       {"helm_pause", Pause},
                {"helm_view", ViewPad},     {"helm_ignition", Ignition},
                {"motor_key", Ignition},    {"helm_lower", SheetIn},
                {"motor_lower", SheetIn},   {"helm_in", SheetIn},
                {"helm_raise", SheetOut},   {"motor_raise", SheetOut},
                {"helm_out", SheetOut},     {"helm_canvas", Canvas},
                {"helm_turbo", Turbo},      {"helm_roof", Hatch},
                {"helm_gate", ScreenPad},   {"helm_searchlight", LampPad},
                {"helm_anchor", AnchorPad}, {"helm_wipers", WiperPad},
                {"helm_moor", MoorPad},     {"motor_menu", Systems},
                {"hud_systems", Systems},   {"hud_horn", Horn},
                {"hud_view", Options},      {"hud_chart", Map},
                {"hud_radar", Radar},       {"hud_fleet", Fleet},
                {"hud_wheel", Wheel},       {"hud_lever", Lever}};
            for (const auto& [key, pad] : targets)
                if (name == key && l.pads[pad].size().x > 0) return l.pads[pad].center();
            if (name == "hud_grip" && l.handle.size().x > 0) return l.handle.center() + glm::vec2(13, 9) * l.u;
            if (name == "hud_flight_side" && flying())
                return l.pads[Options].min + l.pads[Options].size() * glm::vec2(.1f, .65f);
            if (name == "hud_close") return l.close.center();
            if (name == "hud_full") return l.modes[0].center();
            if (name == "hud_compact") return l.modes[1].center();
            if (name == "hud_minimal") return l.modes[2].center();
            if (name == "hud_toggle_markers") return l.toggles[0].center();
            if (name == "hud_toggle_waypoint") return l.toggles[1].center();
            if (name == "hud_toggle_radar") return l.toggles[2].center();
            if (name == "hud_toggle_chart") return l.toggles[3].center();
            if (name == "hud_toggle_touch") return l.toggles[4].center();
            if (name == "hud_waypoint") return l.plot.center() + l.plot.size() * glm::vec2(.17f, -.26f);
            if (name == "hud_zoom") return m_helmConsole.page.control(MenuChart::ZoomIn);
            if (name == "hud_layers") return m_helmConsole.page.control(MenuChart::Layers);
            if (name == "hud_relief") return m_helmConsole.page.control(MenuChart::View);
            if (name == "hud_depths") return m_helmConsole.page.layerControl(MenuChart::Depths);
            if (name == "hud_clear") return l.clear.center();
            return std::nullopt;
        }
        if (name.starts_with("motor_") && showEngineMenu()) {
            const auto l = engineLayout(c.app);
            if (name == "motor_menu") return l.header.center();
            if (m_engineMenu.open && name == "motor_key") return l.key.center();
            if (m_engineMenu.open && hasTilt() && name == "motor_lower") return l.lower.center();
            if (m_engineMenu.open && hasTilt() && name == "motor_raise") return l.raise.center();
        }
        if (m_helm && name.starts_with("helm_")) {
            const auto pads = helmPads(c.app);
            if (name == "helm_pause") return pads.centres[Pause];
            if (name == "helm_view" && pads.used(ViewPad)) return pads.centres[ViewPad];
            if (name == "helm_moor" && pads.lines) return pads.centres[MoorPad];
            if (name == "helm_ignition" && pads.used(Ignition)) return pads.centres[Ignition];
            if (name == "helm_in" && pads.rig) return pads.centres[SheetIn];
            if (name == "helm_out" && pads.rig) return pads.centres[SheetOut];
            if (name == "helm_lower" && pads.tilt) return pads.centres[SheetIn];
            if (name == "helm_raise" && pads.tilt) return pads.centres[SheetOut];
            if (name == "helm_canvas" && pads.rig) return pads.centres[Canvas];
            if (name == "helm_turbo" && pads.thunder) return pads.centres[Turbo];
            if (name == "helm_roof" && pads.used(Hatch)) return pads.centres[Hatch];
            if (name == "helm_gate" && pads.used(ScreenPad)) return pads.centres[ScreenPad];
            if (name == "helm_searchlight" && pads.used(LampPad)) return pads.centres[LampPad];
            if (name == "helm_anchor" && pads.used(AnchorPad)) return pads.centres[AnchorPad];
            if (name == "helm_wipers" && pads.used(WiperPad)) return pads.centres[WiperPad];
        }
        if (m_rescue) {
            if (name == "rescue_signal" && m_rescue->canUseReceiver()) return rescue::button(c.app, name);
            const auto pads = helmPads(c.app);
            if (name == "rescue_view") return pads.centres[ViewPad];
            if (name == "rescue_ahead") return pads.centres[Ahead];
            if (name == "rescue_left") return pads.centres[Left];
            if (name == "rescue_pause") return pads.centres[Pause];
        }
        if (m_harbourMenu.open) {
            static constexpr std::array names{"fleet_cruiser", "fleet_bowrider", "fleet_yacht", "fleet_cay",
                                               "fleet_jet", "fleet_sloop", "fleet_tiki", "fleet_spark",
                                               "fleet_pilot", "fleet_angler", "fleet_thunder", "fleet_squall"};
            static_assert(names.size() == harbour::home.size());
            for (size_t i = 0; i < names.size(); ++i)
                if (name == names[i]) return m_harbourMenu.rowCenter(c.app, harbour::home[i].route);
        }
        if (!m_strategy) return std::nullopt;
        return m_strategy->point(c, name);
    }

    std::optional<double> value(std::string_view name) const override {
        if (name == "reflection_filter") return waterImageFiltered(settings) ? 1.0 : 0.0;
        if (name == "near_image") return nearInWaterImage(m_stats);
        if (name == "texture_size") return m_menu->textures();
        if (name == "textures_changing") return textures::changing(*m_scans);
        if (name == "textures_coarse") return textures::coarse(*m_scans);
        if (name == "textures_coarse_time") return m_coarseTime;
        if (name == "textures_fit_ms") return textures::fitCost(*m_scans);
        if (name == "texture_mib") {
            std::uint64_t bytes = 0;
            for (const auto& type : m_manager->stats().types)
                if (type.name == "texture") bytes += type.memory.gpu;
            return double(bytes) / double(1 << 20);
        }
        if (name == "water_reflection_steps") return double(m_stats.waterReflectionSteps);
        if (name == "coral_heads") return m_corals.visible;
        if (name == "coral_close") return m_corals.close;
        if (name == "coral_tubes") return m_corals.tubes;
        if (name == "coral_shelf_lod") return m_corals.shelfLevel();
        if (name == "reef_colonies") return m_corals.settled;
        if (name == "reef_nearby") return m_corals.nearby;
        if (name.starts_with("wood_")) {
            // Trees of the planted shores, and how many of them this view draws.
            const bool drawn = name.ends_with("_drawn");
            return double(std::ranges::count_if(m_homeKeys.props, [&](const CayPlant& plant) {
                using enum strategy::SpeciesGroup;
                if (plant.habit != CayPlant::Habit::Tree) return false;
                if (drawn && !plant.full.leaves && !plant.reduced.leaves) return false;
                if (name.starts_with("wood_mangroves")) return plant.group == Mangrove;
                if (name.starts_with("wood_palms")) return plant.group == Coconut || plant.group == Fan;
                if (name.starts_with("wood_screen")) return plant.inner;
                const bool low = plant.group == Broadleaf && plant.sway.x < 4.4f;
                return plant.group == Broadleaf && low == name.starts_with("wood_low");
            }));
        }
        if (name == "grove_foreground")
            return double(std::ranges::count_if(m_homeKeys.props, [](const auto& tree) { return tree.sharp > 0.f; }));
        if (m_spit) {
            if (name == "water_rays") return waterRaysActive(m_stats) ? 1.0 : 0.0;
            if (name == "rain_shafts") return m_stats.rainShafts;
            if (name == "rain") return double(int(m_stats.rain));
            if (name == "time_of_day") return double(timeOfDay()) / 60.;
            if (name == "fog_density") return m_scene->environment().fogDensity;
            if (name == "spit_stage") return m_spitWeather.stage;
            if (name == "spit_shower") return m_spitWeather.shower;
            if (name == "spit_west_rain") return m_weather.sample({-204, -15}).precipitation;
            if (name == "spit_east_rain") return m_weather.sample({190, -52}).precipitation;
            if (name == "spit_screen_range") return settings.screenSpaceRange;
            if (name == "spit_cloud_scale") return settings.cloudResolution;
            if (name == "spit_map") return m_chart.open;
            if (name == "spit_map_ready") return m_chart.ready();
            if (name == "spit_focus_height") return m_chart.sounding({camera.target.x, camera.target.z});
            if (name == "spit_view") return double(m_spitCamera);
            if (name == "spit_banks") return double(m_homeKeys.bed.size());
            if (name == "spit_plants") return double(m_homeKeys.props.size());
            if (name == "spit_blends")
                return double(std::ranges::count_if(m_strandStands, [](const auto& stand) { return bool(stand.blend); }));
            if (name == "spit_fades")
                return double(std::ranges::count_if(m_strandStands, [](const auto& stand) {
                    return stand.level == 3 && stand.alpha > 1.f;
                }));
            if (name == "spit_meadow" || name == "spit_flowers")
                return double(std::ranges::count_if(m_strandStands, [&](const StrandStand& stand) {
                    return stand.level < 4 && stand.flowers == (name == "spit_flowers");
                }));
            if (name == "spit_rocks") return double(m_reefRocks.size());
            if (name == "clock") return sectionTime;
            return std::nullopt;
        }
        if (name == "strand_height" && openSea()) return openSeaFloor(strategy::keys[strategy::strandIndex].centre);
        if (name == "bay_ready")
            return m_bay && m_yard.settled() && m_docks.settled() && m_ships.settled() && m_bay->settled() && (!m_bayWoods || m_bayWoods->settled()) &&
                   (!m_baySward || m_baySward->settled());
        if (name == "bay_grass") return m_baySward ? m_baySward->standing() : 0;
        if (name == "bay_plants") return m_bayWoods ? m_bayWoods->drawn() : 0;
        if (m_gulls && name.starts_with("gulls_")) return m_gulls->value(name);
        if (name == "yard_clearance") return m_yard.site().closest;
        if (name == "yard_lines") return m_yard.lines;
        if (name == "yard_moored") return madeFast();
        if (name == "yard_can_moor") return berthAlongside().has_value();
        if (name == "yard_min_depth") {
            // Both sides of the piers and the turning pool, at metre spacing. Without moles the pool runs on into the bay. With
            // them it ends before their stones, and the way in leads through the middle between the lights of the two heads and
            // round the outer one.
            float least = 1e6f;
            const auto sound = [&](glm::vec2 at) { least = std::min(least, m_desc.level - bottomAt(at)); };
            std::vector<glm::vec2> heads;
            if (const auto* harbour = m_docks.find("harbour"))
                for (const auto& mark : harbour->site().marks) heads.emplace_back(mark.at.x, mark.at.z);
            const bool moles = heads.size() == 2;
            for (int v = 7; v <= (moles ? 118 : 160); ++v)
                for (int u = -62; u <= 62; ++u) {
                    if (v < 34 && std::abs(u) < 34) continue;                // launch ways
                    if (v <= 85 && std::abs(std::abs(u) - 49) < 3) continue; // piles
                    sound(bay::Yard::quay + glm::vec2(v, u));
                }
            if (moles) {
                // From the pool to the middle of the mouth, then round the outer head until the bay lies open.
                if (heads[0].x < heads[1].x) std::swap(heads[0], heads[1]);
                const auto middle = .5f * (heads[0] + heads[1]), pool = bay::Yard::quay + glm::vec2(106, -5), gap = heads[1] - heads[0];
                const auto leg = [&](glm::vec2 from, glm::vec2 to) {
                    const auto way = to - from;
                    const float length = glm::length(way);
                    const auto across = glm::vec2(-way.y, way.x) / length;
                    for (float s = 0; s <= length; ++s)
                        for (int t = -8; t <= 8; ++t) sound(from + way * (s / length) + float(t) * across);
                };
                leg(pool, middle);
                const float side = gap.x * (pool.y - heads[0].y) - gap.y * (pool.x - heads[0].x) > 0 ? -1.f : 1.f; // away from the pool
                for (float turn = 0; turn < 160; turn += 5) {
                    const auto at = [&](float degrees) {
                        const float a = side * glm::radians(degrees), c = std::cos(a), s = std::sin(a);
                        return heads[0] + .5f * glm::vec2(c * gap.x - s * gap.y, s * gap.x + c * gap.y);
                    };
                    leg(at(turn), at(turn + 5));
                }
            }
            return least;
        }
        // The same readings for each place that comes as a plan: port_parts, harbour_parts.
        for (const auto& known : bay::SitePlan::places) {
            if (!name.starts_with(known.folder) || name.substr(known.folder.size(), 1) != "_") continue;
            const auto what = name.substr(known.folder.size() + 1);
            const auto* place = m_docks.find(known.folder);
            if (what == "built") return place != nullptr;
            if (!place) break;
            const auto& port = place->site();
            if (what == "parts") return port.parts.size();
            if (what == "bodies") return port.permanent;
            if (what == "lamps") return port.lamps.size();
            if (what == "visible") return port.visible;
            if (what == "staged") return port.staged;
            if (what == "waiting") return port.waiting;
            if (what == "grouped") return std::ranges::count_if(port.zones, &bay::Site::Zone::grouped);
            if (what == "pools") return port.pools;
            if (what == "shadow_pools") return port.shadowPools;
            if (what == "lit") return port.lit;
            if (what == "glints") return port.glints;
            if (what == "boats") return port.boats.size();
            if (what == "rocking") return std::ranges::count_if(port.boats, &bay::Site::Boat::stirred);
            if (what == "marks") return port.marks.size();
            if (what == "flashing") return std::ranges::count_if(port.marks, [](const auto& m) { return m.glow > 0; });
            if (what == "clearance") return port.closest;
            if (what == "lines") return place->lines;
            if (what == "berths") return place->berths();
            if (what == "near") return place->near(m_boat.position, 0);
        }
        if (name == "yard_visible") return m_yard.site().visible;
        if (name == "yard_staged") return m_yard.site().staged;
        if (name == "summit_lights") return m_summits.lights();
        if (const auto value = m_ships.value(name)) return *value;
        if (name == "yard_lit") return m_yard.site().lit;
        if (name == "yard_glints") return m_yard.site().glints;
        if (name == "yard_pools") return m_yard.site().pools;
        if (name == "yard_shadow_pools") return m_yard.site().shadowPools;
        if (name == "yard_worklights") return m_yard.site().workLights;
        if (name == "eye_adaptation") return settings.eyeAdaptation;
        if (name == "eye_highlight_weight") return settings.eyeHighlightWeight;
        if (name == "yard_grouped") return m_yard.grouped();
        if (name == "yard_floodlights") return m_yard.site().floodlights;
        if (name == "yard_hulls") return m_yard.hulls;
        if (name == "yard_boats") return m_yard.boats.size();
        if (name == "yard_wind_x") return m_yard.site().breeze.x;
        if (name == "yard_wind_z") return m_yard.site().breeze.y;
        if (name == "yard_flag_x") return m_yard.site().fly.x;
        if (name == "yard_flag_z") return m_yard.site().fly.y;
        if (name == "water_green_scatter") return waterMedium(m_boat.position).scattering.y;
        if (name == "water_blue_extinction") {
            const auto local = waterMedium(m_boat.position);
            return local.absorption.z + local.scattering.z;
        }
        if (name == "yard_depth") return m_desc.level - bottomAt(m_boat.position);
        if (name == "bay_bodies") return m_bayBodies ? m_bayBodies->count() : 0;
        if (name == "bay_models") return m_bayStands ? m_bayStands->standing() : 0;
        if (name == "bay_tiles") return m_bay ? m_bay->tiles() : 0;
        if (name == "strand_flotsam") return double(m_flotsam.size());
        if (name == "grove_close") return m_closeGroveTrees;
        if (name == "grove_wind") return m_groveWind;
        if (name == "grove_bend") return glm::degrees(m_groveBend);
        if (name == "grove_coconuts") return m_nearbyTrees[std::size_t(strategy::SpeciesGroup::Coconut)];
        if (name == "grove_fans") return m_nearbyTrees[std::size_t(strategy::SpeciesGroup::Fan)];
        if (name == "grove_dates") return m_nearbyTrees[std::size_t(strategy::SpeciesGroup::Date)];
        if (name == "grove_trees") return m_nearbyTrees[std::size_t(strategy::SpeciesGroup::Broadleaf)];
        if (name == "grove_tree_variants") return m_nearbyBroadleaf.count();
        if (name == "grove_mangroves") return m_nearbyTrees[std::size_t(strategy::SpeciesGroup::Mangrove)];
        if (name == "grove_ready")
            return !m_groveMaps.empty() && std::all_of(m_groveMaps.begin(), m_groveMaps.end(),
                                                       [](const auto& map) { return map.ready(); });
        if (m_strategy) {
            if (name == "nav_depth") return m_desc.level - openSeaFloor(m_boat.position);
            if (name == "nav_goal_depth" && m_strategy->pilot().destination())
                return m_desc.level - openSeaFloor(*m_strategy->pilot().destination());
            if (name == "nav_horizon")
                return m_horizon.empty() ? 0 : m_horizon.size() - strategy::keys.size() - m_detailedCays;
            if (name == "nav_foam") return m_foamVisible;
            if (name == "nav_foam_ship") return m_trails.tracks[int(m_model)].parcels.size();
            if (name == "nav_foam_air") return m_trails.tracks[3].parcels.size() + m_trails.tracks[4].parcels.size();
            if (name == "nav_close_palms") return m_closePalms;
            if (name == "nav_wind") return m_cayWind;
            if (name == "nav_nearest_detail") {
                float best = 0;
                for (const auto& [id, tile] : m_sectors) best = std::max(best, tile.detail);
                return best;
            }
            if (name == "nav_blending") return m_blendingCays;
            if (name == "nav_detailed") return m_detailedCays;
            if (name == "nav_sectors") return m_sectors.size();
            if (name == "nav_depth_tiles") return m_depths.size();
            if (name == "nav_anchors") return m_mooredBodies.size();
            if (name == "nav_draft") return m_strategy->pilots[int(m_model)].draft();
            if (name == "nav_legs") return m_strategy->pilots[int(m_model)].legs();
            if (name == "nav_clearance") return m_strategy->pilots[int(m_model)].clearance(m_boat.position);
            if (name == "nav_menu") return m_menu->open;
            if (name == "nav_paused") return m_menu->open || m_strategy->paused;
            if (name.starts_with("nav_")) return m_strategy->value(name);
            if (name.starts_with("house_") || name == "saltbay" || name == "saltmarsh") return std::nullopt;
        }
        if (name == "water") return double(int(m_stats.water));
        if (name == "water_compute") return m_stats.waterCompute ? 1.0 : 0.0;
        if (name == "water_modes") return double(m_stats.waterModes);
        if (name == "water_rings") return double(m_stats.waterRings);
        if (name == "water_triangles") return double(m_stats.waterTriangles);
        if (name == "wave_height") return double(m_stats.waterHeight);
        if (name == "significant_height") return double(m_waves.significantHeight());
        if (name == "lee") return double(leeAt(m_boat.position));
        if (name == "surf_places") return double(m_surf.places().size());
        if (name == "surf_blows") return double(m_surf.count());
        if (name == "surf_bursts") return double(m_stats.waterBursts);
        if (name.starts_with("surf_"))
            if (const auto heard = m_surfSound.value(name)) return heard;
        if (name == "surf_under_decks") // places that throw water and have a deck in front of them: none
            return double(std::ranges::count_if(m_surf.places(), [&](const water::SurfPlace& p) {
                const glm::vec2 before = glm::vec2(p.position.x, p.position.z) + 1.5f * p.out;
                return p.wave > .35f && std::ranges::any_of(m_wharves, [&](const bay::Wharf& deck) { return deck.covers(before); });
            }));
        if (name == "lee_changing") return m_lee.changing() ? 1.0 : 0.0;
        if (name == "lee_seas") return m_lee.seas();
        if (name == "lee_work") return m_lee.lastWork();
        if (name == "peak_period") return double(m_waves.peakPeriod());
        if (name == "current_speed") return m_current.speed;
        if (name == "current_to") return m_current.bearing;
        if (name == "current_turbulence") return m_current.turbulence;
        if (name == "current_wakes") return m_current.wake;
        if (name == "current_wash") return m_current.wash;
        if (name == "current_boat") return !m_strategy && m_current.boat;
        if (name == "wind") return double(m_sea.wind);
        if (name == "swell") return m_desc.sea.swellHeight;
        if (name == "swell_period") return m_desc.sea.swellPeriod;
        if (name == "rain_shafts") return m_stats.rainShafts;
        if (name == "cloud_base") return m_weather.settings().cloudBase;
        if (name == "fog_density") return m_scene->environment().fogDensity;
        if (name == "haze_density") return m_scene->environment().hazeDensity;
        if (name == "fog_falloff") return m_scene->environment().fogFalloff;
        if (name == "sky_blue") return m_scene->environment().skyZenith.b;
        if (name == "sun_radius") return m_scene->environment().sunAngularRadius;
        // How far the camera has come out of the weather, what of it is still over the camera, and whether the clouds
        // stand in front of the scene.
        if (name == "above_weather") return aboveWeather();
        if (name == "cloud_cover") return m_stats.cloudCover;
        if (name == "clouds_over_scene") return m_stats.cloudsOverScene;
        if (name == "clouds_in_relief") return m_stats.clouds == render::Clouds::Relief;
        if (name == "wind_error") {
            const auto v = m_weather.meanWindAt({0, 10, 0});
            return double(glm::length(glm::vec2(v.x, v.z) - m_desc.sea.windDirection * m_desc.sea.windSpeed));
        }
        if (name == "stem_load" || name == "leaf_load") {
            // The first palm in the island may be at rest. Sample a moving crown.
            for (const auto& palm : m_palmWind)
                if (!palm.resting) return double(palm.sway[name == "stem_load" ? 1 : 2]);
            return 0.0;
        }
#if CRUISER_SIM_LOD
        if (name == "simulation_lod") return m_simulationLod ? 1.0 : 0.0;
        if (name == "held_wind") return double(m_heldWind);
        if (name == "held_floaters") return double(m_heldFloaters);
        if (name == "skipped_mist") return double(m_skippedMist);
#endif
        if (name == "focus_scale") return focusScale();
        if (name == "far_blur") return settings.distanceDetail.blur ? 1.0 : 0.0;
#if CRUISER_VISIBILITY
#if CRUISER_CLUSTER_LOD
        if (name == "lod_workspace" || name == "lod_limit" || name == "lod_visibility" || name == "lod_limited")
            return [&](const auto& stats) -> double {
                if constexpr (requires { stats.clusterWorkspaceBytes; }) {
                    if (name == "lod_workspace") return double(stats.clusterWorkspaceBytes);
                    if (name == "lod_limit") return double(stats.clusterWorkspaceLimit);
                    if (name == "lod_limited") return double(stats.clusterMemoryLimited);
                    return double(stats.clusterVisibilityBytes);
                }
                return 0;
            }(m_stats);
        if (name == "lod_gpu_draws") return double(m_stats.clusterLodGpuDraws);
        if (name == "lod_draws") return double(m_stats.clusterLodDraws);
        if (name == "lod_gpu_input") return double(m_stats.clusterLodGpuInput);
        if (name == "lod_gpu_supported") return m_canCompact ? 1.0 : 0.0;
        if (m_rockStream) {
            const auto& stream = m_rockStream->stats();
            if (name == "rock_resident") return double(stream.resident);
            if (name == "rock_evictions") return double(stream.evictions);
            if (name == "rock_bytes") return double(stream.bytes);
            if (name == "rock_detail") return double(m_rockDetail);
            if (name == "rock_failures") return double(stream.failures);
        }
        if (name == "lod_input") return double(m_stats.clusterLodInput);
        if (name == "lod_drawn") return double(m_stats.clusterLodDrawn);
        if (name == "lod_saved")
            return double(m_stats.clusterLodInput - m_stats.clusterLodCulled - m_stats.clusterLodDrawn);
        if (name == "lod_proxies") return double(m_stats.clusterLodProxies);
#endif
        if (name == "culled_triangles") return double(m_stats.clusterTrianglesCulled);
        if (name == "sun_triangles") return double(m_stats.shadowTriangles);
        if (name == "shadow_margin") return settings.shadowCasterPadding.value_or(0.f);
#endif
#if CRUISER_TREE_STREAM
        if (m_treeStream) {
            const auto& stream = m_treeStream->stats();
            if (name == "tree_mb") return double(stream.bytes) / 1048576.;
            if (name == "tree_evictions") return double(stream.evictions);
            if (name == "tree_pending") return double(stream.pending);
            if (name == "tree_missing") return double(m_missingTrees);
            if (name == "tree_failures") return double(stream.failures);
        }
#endif
        if (name == "middle_trees") return double(m_middleTrees);
        if (name == "reduced_trees") return double(m_reducedTrees);
        if (name == "resting_palms") return double(m_restingPalms);
        if (name == "crown_wind") return double(glm::length(windAt({-46, 13, -105})));
        if (name == "radar_angle") return glm::degrees(radarAngle());
        if (name == "rescue") return m_rescue.has_value();
        if (name == "rescue_chart") return m_logbook.opened;
        if (name == "chart_time") return m_logbook.cursor;
        if (name == "chart_play") return m_logbook.playing;
        if (name == "chart_pickup") return m_logbook.track.pickup;
        if (name == "chart_samples") return double(m_logbook.track.points.size());
        if (name == "chart_peak") return m_logbook.track.peak;
        if (name == "signal_glow") return m_signal.glowing();
        if (name == "rescue_lamp") return m_signal.searching();
        if (name == "signal_motes") return m_scene ? m_signal.motes(*m_scene) : 0;
        if (m_rescue) {
            if (name == "signal_ready") return m_rescue->canSignal();
            if (name == "rescue_sweep") return m_rescue->sweep;
            if (name == "rescue_focus") return m_rescue->focus;
            if (name == "rescue_visual") return m_rescue->contact;
            if (name == "rescue_horns") return m_rescue->horns;
            if (name == "rescue_call") return m_rescue->index;
            if (name == "rescue_observer") return atFinder();
            if (name == "rescue_pulses") return m_rescue->lens.pulses;
            if (name == "rescue_zoom") return m_rescue->lens.zoom;
            if (name == "rescue_offset") return glm::distance(m_rescue->lens.aim, m_rescue->launch());
            if (name == "rescue_depth") return m_desc.level - seaFloor(m_rescue->player.at);
            if (name == "rescue_heading") return m_rescue->player.heading;
            if (name == "rescue_sun") return m_elevation;
            if (name == "rescue_hint") return m_rescue->turnHint();
            if (name == "rescue_phase") return int(m_rescue->phase);
            if (name == "rescue_elapsed") return m_rescue->elapsed;
            if (name == "rescue_signal") return m_rescue->reception;
            if (name == "rescue_range") return m_rescue->range();
            if (name == "rescue_error") return m_rescue->error();
            if (name == "rescue_hold") return m_rescue->transfer();
            if (name == "rescue_drift") return glm::distance(m_rescue->launch(), m_rescue->call().firstFix);
            if (name == "rescue_health") return m_rescue->condition;
            if (name == "rescue_score") return m_rescue->score();
            if (name == "rescue_best") return m_radio.best[m_rescue->index];
        }
        if (name == "fleet_menu") return m_harbourMenu.open;
        if (name == "free_flight") return m_freeFlight.has_value();
        if (name == "free_fov") return glm::degrees(camera.fovY);
        if (name == "sun_elevation") return m_elevation;
        if (name == "sun_azimuth") return m_azimuth;
        if (name == "eye_height") return camera.eye().y - m_desc.level;
        if (name == "pause_menu") return m_menu->open;
        if (name == "pause_page") return m_menu->open ? m_menu->pausePage() : -1;
        if (name == "fleet_transfer") return m_transfer.active();
        if (name == "assets_loading") {
            const auto stats = m_manager ? m_manager->stats() : assets::AssetManager::Stats{};
            return stats.loading + stats.queued;
        }
        if (name == "fleet_anchors") return m_mooredBodies.size();
        if (name.starts_with("left_") && m_harbour) { // the boat that was left at anchor last
            const auto* left = m_lastLeft >= 0 && m_left[m_lastLeft] ? &*m_left[m_lastLeft] : nullptr;
            if (name == "left_route") return left ? m_lastLeft : -1;
            if (!left) return {};
            if (name == "left_x") return left->at.x;
            if (name == "left_z") return left->at.y;
            if (name == "left_yaw") return glm::degrees(left->yaw);
            if (name == "left_pull")
                return left->rode > 0 ? glm::length(left->strain())
                                      : m_parked[m_lastLeft - CruiserMenu::jet].model.anchor.pull;
        }
        if (name == "departure_x") return flying() ? m_plane.pos.x : m_boat.position.x;
        if (name == "departure_z") return flying() ? m_plane.pos.y : m_boat.position.y;
        if (name == "fleet_route") return m_harbour ? aboard() : -1;
        if (name == "fleet_ready") {
            if (!m_harbour || ((!solo() || flying()) && !m_planeReady) || (m_craft && m_craft.lod < 0)) return 0;
            for (const auto& a : m_fleet)
                if (a.type == HarbourBoat::Angler && a.rotorLod < 0 &&
                    !(solo() && a.route == CruiserMenu::angler && aboard() != a.route)) return 0;
            for (const auto& dock : m_parked)
                if (dock.model && dock.model.lod < 0) return 0;
            return 1;
        }
        if (name == "craft_lod") return m_craft.lod;
        if (name == "auxiliary_lod") {
            if (!m_craft.rigged() || m_craft.lod < 0) return -1;
            for (auto part : {FleetBoat::AuxiliaryMount, FleetBoat::AuxiliaryDrive, FleetBoat::Propeller}) {
                const auto id = m_craft.models[m_craft.lod][part];
                if (!id) return -1;
                const auto& model = m_scans->model(id);
                if (!model.ready() || model->parts().empty() || model->textures().empty()) return -1;
                for (const auto& map : model->textures())
                    if (!map.ready()) return -1;
            }
            return m_craft.lod;
        }
        if (name == "auxiliary_spin") return m_craft.rigged() ? m_craft.spin : 0.f;
        if (name == "rider_view") return m_riderView;
        if (name == "rider_station") return riderSeat().station;
        if (name == "rider_driver") return riderSeat().driver;
        if (name == "rider_sway") return m_riderView ? glm::length(m_deckCamera.sway.value) : 0.f;
        if (name == "rider_x" || name == "rider_y" || name == "rider_z") {
            const auto eye = glm::transpose(glm::mat3(m_boat.transform)) *
                             (camera.eye() - glm::vec3(m_boat.transform[3]));
            return name == "rider_x" ? eye.x : name == "rider_y" ? eye.y : eye.z;
        }
        if (name == "rider_glance") return m_riderView ? glm::degrees(m_deckLook.angle.x) : 0.f;
        if (name == "turbo") return m_craft.boost;
        if (name == "turbo_view") return m_boostView;
        if (name == "reverse_bucket" && m_craft.type == FleetBoat::Jet) return m_craft.dynamics.drives.front().bucket;
        if (name == "reverse_bucket" && m_craft.type == FleetBoat::Thunder) {
            const auto& jets = m_craft.dynamics.drives;
            return std::abs(jets[0].bucket - jets[1].bucket) < .00001f ? jets[0].bucket : -1.f;
        }
        if (name == "spark_kmh") return m_craft.display.kmh;
        if (name == "spark_rpm") return m_craft.display.rpm;
        if (name == "spark_gear") return m_craft.display.gear;
        if (name == "jet_lever_deg") return glm::degrees(m_craft.jetPanel.x);
        if (name == "jet_speed_deg") return glm::degrees(m_craft.jetPanel.y);
        if (name == "jet_drive_deg") return glm::degrees(m_craft.jetPanel.z);
        if (name == "sloop_instruments") return m_craft.bulkheadLive;
        if (name == "sloop_card") return glm::degrees(m_craft.compass);
        if (name == "sloop_vane") return glm::degrees(m_craft.windFrom);
        if (name == "sloop_apparent_kn") return m_craft.windKnots;
        if (name == "canvas") return m_craft.rigged() ? m_craft.control.canvas : 0;
        if (name == "roof_hatch") return m_roof.slid;
        if (name == "roof_raised") return m_roof.raised;
        if (name == "roof_motor") return m_roof.motor;
        if (name == "bimini") return m_craft.bimini.share;
        if (name == "lid") return m_craft.hatch.share;
        if (name == "wipers") return wipers().pace;
        if (name == "wiper_way") return wipers().share();
        if (name == "wiper_ready") return m_wiperSound.ready();
        if (name == "wiper_voice") return m_wiperSound.playing();
        if (name == "wiper_inside") return m_wiperSound.inside;
        if (name == "wiper_gain") return m_wiperSound.gain;
        if (name == "wiper_wet") return m_wiperSound.wet;
        if (name == "wiper_starts") return m_wiperSound.starts;
        if (name == "wiper_stops") return m_wiperSound.stops;
        if (name.starts_with("glass_")) m_glassWork.wait();
        if (name == "glass_surge") return int(m_glassSurge);
        if (name == "glass_bare")
            return m_glass.ready() && std::ranges::all_of(m_glass.pane, [](const auto& pane) {
                       return !pane.there() || pane.water.bare();
                   });
        if (name == "glass_drops") return double(m_glass.pane[mainPane()].water.drops().size());
        if (name == "glass_spread") return m_glass.pane[mainPane()].water.thins(); // how far the wind flattens the drops
        // mm on the pane before the driver, all of its water spread evenly.
        if (name == "glass_water") {
            const auto& water = m_glass.pane[mainPane()].water;
            return m_glass.ready() ? 1e-6 * water.water() / water.area() : 0;
        }
        if (name == "glass_cover" || name == "glass_sides" || name == "glass_port" || name == "glass_starboard" ||
            name == "glass_gate") {
            if (m_glassRoute < 0 || !m_glass.ready()) return 0;
            const bool sides = name != "glass_cover" && name != "glass_gate";
            glm::vec2 areas(0);
            for (std::size_t i = 0; i < m_panes.panes.size(); ++i) {
                const auto& pane = m_panes.panes[i];
                if (name == "glass_cover" && i != mainPane()) continue;
                if (name == "glass_gate" && (!m_panes.gate || i != 0)) continue;
                if (sides && !pane.flank()) continue;
                if (name == "glass_port" && pane.side > 0.f) continue;
                if (name == "glass_starboard" && pane.side < 0.f) continue;
                areas += pane.areas(m_glass.pane[i].water, sides);
            }
            return areas.y > 0.f ? areas.x / areas.y : 0.f;
        }
        if (name == "searchlight") return m_craft.lamps.burns(boatlamps::Search);
        if (name == "anchor") return m_craft.anchor.set ? 2 : !m_craft.anchor.stowed();
        if (name == "anchor_chain") return m_craft.anchor.paid();
        if (name == "anchor_pull") return m_craft.anchor.pull;
        if (name == "anchor_lies") return m_craft.anchor.laid;
        if (name == "anchor_away") return anchorAway();
        if (name == "anchor_dug") return m_craft.anchor.dug;
        if (name == "anchor_splashes") return m_anchorWater.bursts;
        if (name == "anchor_sand") return m_sand.live();
        // The harder of the two sides of the last blow: its number, m/s, m3. What it throws, and how high it stands (m).
        if (name == "slam_count") return hardest().count;
        if (name == "slam_speed") return hardest().speed;
        if (name == "slam_volume") return hardest().volume;
        if (name == "slam_bursts") return m_burst.live();
        if (name == "slam_height") return m_burst.height();
        if (name == "bow_blows") return m_bowWater.blow().count;
        if (name == "bow_met") return m_bowWater.blow().speed;
        if (name == "bow_litres") return 1e3 * m_bowWater.blow().volume;
        if (name == "bow_drops") return m_bowWater.drops();
        // The Jet 190's at her helm, the Bowrider's everywhere else.
        if (name == "gate") return screenGate().share;
        if (name == "gate_deg") return glm::degrees(ScreenGate::angles(screenGate().share).x);
        if (name == "gate_moving") return screenGate().moving();
        if (name == "engine_tilt") return hasSternDrives() ? glm::degrees(sportTrim()) : engineTilt().degrees();
        if (name == "trim_lift") return m_trimLoads.lift;
        if (name == "trim_drag") return m_trimLoads.drag;
        if (name == "engine_tilting") return engineTilt().moving();
        if (name == "motor_menu" || name == "motor_trim")
            return showEngineMenu() && (freeHelm() ? m_helmConsole.expanded : m_engineMenu.open) &&
                   (name == "motor_menu" || hasTilt());
        if (name == "hud_mode") return int(m_helmConsole.density);
        if (name == "hud_overlay") return int(m_helmConsole.overlay);
        if (name == "hud_waypoint") return m_helmConsole.waypoint.has_value();
        if (name == "hud_span") return m_helmConsole.page.widthMetres();
        if (name == "hud_local_span") return m_helmConsole.chart.span;
        if (name == "hud_local_coast") return m_helmConsole.chart.visibleCoast();
        if (name == "hud_chart_ready") return m_helmConsole.page.ready(m_helmConsole.scene);
        if (name == "hud_depths") return m_helmConsole.page.enabled(MenuChart::Depths);
        if (name == "hud_layers") return m_helmConsole.page.layersOpen();
        if (name == "hud_nautical") return m_helmConsole.page.chart;
        if (name == "hud_show_waypoint") return m_helmConsole.showWaypoint;
        if (name == "hud_contacts") return m_contacts.size();
        if (name == "hud_label_side") return m_helmConsole.labels.shown.front().side.x;
        if (name == "hud_label_slot") return m_helmConsole.labels.shown.front().slot;
        if (name == "hud_systems_open") return m_helmConsole.expanded;
        if (name == "hud_radar") return m_helmConsole.showRadar;
        if (name == "hud_chart") return m_helmConsole.showMap;
        if (name == "hud_markers") return m_helmConsole.showMarkers;
        if (name == "hud_touch") return m_helmConsole.touch;
        if (name == "hud_stick") return m_helmConsole.stick.x;
        if (name == "hud_throttle") return m_helmConsole.lever.value_or(0.f);
        if (name == "horn") return usesVerticalPad();
        if (name == "horn_held") return m_horn.held;
        if (name == "horn_starts") return m_horn.starts;
        if (name == "horn_gain") return m_horn.gain;
        if (name == "horn_sounding") return m_horn.playing(); // with its last echoes
        if (name == "horn_distance") return m_horn.arrivals[hornfield::Direct].path;
        if (name == "horn_water") return m_horn.level(hornfield::Surface, hornfield::Sole);
        if (name == "horn_walls") return m_horn.level(hornfield::Walls, hornfield::Shore);
        if (name == "horn_shores") return m_horn.level(hornfield::Shore, hornfield::Count);
        if (name == "horn_stage") return m_horn.stage();
        if (name == "ignition") return !m_keyOff;
        if (name == "engines_running")
            return double(std::ranges::count_if(m_revs.crank, [](float rpm) { return rpm > 0.f; }));
        if (name == "engines_hot") return m_craft ? double(std::ranges::count_if(craftCooling(), &OutboardCooling::hot))
                                                  : double(m_launchCooling.hot());
        if (name == "engine_heat") return m_craft ? m_craft.cooling[1].heat : m_launchCooling.heat;
        if (name == "engine_rpm") return m_revs.crank[m_craft && m_revs.count() > 1 ? 1 : 0];
        if (name == "engine_start_gap_ms")
            return double((m_craft.type == FleetBoat::Pilot ? m_craft.pilotDrive.starters : m_starters).startMs[1]);
        if (name == "engine_third_gap_ms") return double(m_starters.startMs[2] - m_starters.startMs[1]);
        if (name == "pilot_rpm_port") return m_revs.crank[0];
        if (name == "pilot_rpm_stbd") return m_revs.crank[1];
        if (name == "pilot_shaft_port") return m_craft.type == FleetBoat::Pilot ? pilotShaftRpm(0) : 0.f;
        if (name == "pilot_shaft_stbd") return m_craft.type == FleetBoat::Pilot ? pilotShaftRpm(1) : 0.f;
        if (name == "bimini_moving") return m_craft.bimini.moving();
        if (name == "sail_force") return glm::length(m_craft.loads.air);
        if (name == "drive_force") return glm::length(m_craft.loads.propulsion);
        if (name == "drive_angle" && m_craft)
            return glm::degrees(m_craft.control.helm * m_craft.dynamics.drives.front().helm);
        if (name == "sheet_limit") return glm::degrees(m_craft.control.sheetLimit);
        if (name == "main_sheet") return m_craft.rigged() ? glm::degrees(m_craft.dynamics.sails[0].sheet) : 0;
        if (name == "jib_sheet") return m_craft.rigged() ? glm::degrees(m_craft.dynamics.sails[1].sheet) : 0;
        if (name == "main_limit") return m_craft.rigged() ? glm::degrees(m_craft.dynamics.sails[0].maxSheet) : 0;
        if (name == "jib_limit") return m_craft.rigged() ? glm::degrees(m_craft.dynamics.sails[1].maxSheet) : 0;
        if (name == "cloth_ready") return m_craft.rigged() && m_craft.canvasMaterial[0] && m_craft.canvasMaterial[1];
        if (name == "boat_height") return double(m_boat.height);
        if (name == "keel_clearance" && m_craft) return keelClearance();
        if (name == "ride_depth") return rideDepth();
        if (name == "wake_port") return m_wakeLoads.x;
        if (name == "wake_starboard") return m_wakeLoads.y;
        if (name == "boat_pitch") return glm::degrees(std::asin(std::clamp(-m_boat.transform[2].y, -1.f, 1.f)));
        if (name == "boat_roll") return glm::degrees(std::asin(std::clamp(m_boat.transform[0].y, -1.f, 1.f)));
        if (name == "shaft_offset") return m_shaftOffset;
        if (name == "yacht_clearance") {
            for (const auto& a : m_fleet) {
                if (a.type != HarbourBoat::Yacht) continue;
                const glm::vec3 step(a.boat.transform * glm::vec4(0, 0.365f, 19.5f, 1));
                return step.y - m_desc.level - waterAt({step.x, step.z});
            }
            return std::nullopt;
        }
        if (name == "stern_clearance") {
            if (!m_cruiser) return std::nullopt;
            const glm::vec3 step(m_boat.transform * glm::vec4(0, Cruiser::platformHeight, Cruiser::platformEnd, 1));
            return step.y - m_desc.level - waterAt({step.x, step.z});
        }
        if (name == "boat_tilt") return double(m_boat.tilt);
        if (name == "collar_sea") return collarSea();
        if (name == "cockpit_cut") {
            const auto& hull = m_desc.dryHull;
            float bow = -hull.halfLength, stern = hull.halfLength;
            for (const auto& shelf : hull.shelves) {
                if (shelf.outer <= 0.f) continue;
                bow = std::min(bow, shelf.bow);
                stern = std::max(stern, shelf.stern);
            }
            return stern - bow;
        }
        // The forecabin extends past the screen. Its fixed length must
        // not hide a failure of the main cut to follow a boarding sea.
        if (name == "cockpit_core_length") return 2. * m_desc.dryHull.halfLength;
        if (name == "cockpit_cut_height") return 2. * m_desc.dryHull.halfHeight;
        if (name == "cockpit_shelves") {
            const auto& shelves = m_desc.dryHull.shelves;
            return double(std::count_if(shelves.begin(), shelves.end(), [](const auto& s) { return s.outer > 0.f; }));
        }
        if (name == "boat_capsized") return double(capsized());
        if (name == "boat_throttle") return double(m_throttle);
        if (name == "boat_rudder") return double(m_rudder);
        if (name == "buoy_height") return m_buoys.empty() ? 0.0 : double(m_buoys.front().height);
        if (name == "clock") return sectionTime;
        if (name == "still_frames") return double(m_stillFrames);
        if (name == "dune_stands") return double(m_strandStands.size());
        if (name == "mangroves") return double(m_mangroves);
        if (name == "sound_depth") return -seaFloor({488, -280});
        if (name == "key_height") return seaFloor(island::banks[1].centre);
        if (name == "bank_rocks") return double(m_bankRocks);
        if (name == "waterfront_specimens") return double(m_specimens);
        if (name == "rock_maps")
            return double(
                std::count_if(m_rockMaps.begin(), m_rockMaps.end(), [](const auto& map) { return map.ready(); }));
        if (name == "console_ready")
            return m_console.ready() && m_pilotChart.ready() &&
                   (!m_pilotTach || (m_pilotTach.ready() && m_pilotMaps[pilotfinish::Print][0].ready()));
        if (name == "outboard_ready") return m_outboardArt.ready();
        if (name == "rivaro_ready") return m_rivaroArt.ready();
        if (name == "bridge_reflections") return m_bridge.reflecting;
        if (name == "express_reflections") return m_express.reflecting;
        if (name == "bridge_live") return m_bridge.live;
        if (name == "bridge_trim") return m_wheelhouse.ready();
        if (name == "bridge_spill") return m_bridge.spill;
        if (name == "bridge_charts") return m_bridge.uploads;
        if (name == "bridge_knots") return m_bridge.panel.params[0].y;
        if (name == "bridge_depth") return m_bridge.panel.params[0].z;
        if (name == "bridge_helm") return m_bridge.panel.params[0].w;
        if (name == "bridge_rpm") return BridgeDisplay::figure(m_bridge.panel.params[1].z);
        if (name == "angler_charts") return m_anglerBridge.uploads;
        if (name == "angler_rpm_port") return m_anglerBridge.panel.params[1].x;
        if (name == "angler_rpm_centre") return m_anglerBridge.panel.params[1].y;
        if (name == "angler_rpm_starboard") return m_anglerBridge.panel.params[1].z;
        if (name == "pilot_cabin_cut")
            return m_craft.type == FleetBoat::Pilot &&
                   std::abs(2.f * m_desc.dryHull.halfHeight - (cockpit::pilotCabin.top - cockpit::pilotCabin.bottom)) < .001f;
        if (name == "pilot_finishes_ready") {
            for (std::size_t i = 0; i < pilotfinish::charts.size(); ++i)
                for (std::size_t j = 0; j < pilotfinish::charts[i].size(); ++j)
                    if (!pilotfinish::charts[i][j].empty() && !m_pilotMaps[i][j].ready()) return false;
            return m_pilotDash.ready() && m_pilotSole[0].ready() && m_pilotSole[1].ready() &&
                   m_pilotBelting[0].ready() && m_pilotBelting[1].ready() &&
                   m_pilotUpholstery[0].ready() && m_pilotUpholstery[1].ready() &&
                   m_pilotBoarding[0].ready() && m_pilotBoarding[1].ready();
        }
        if (name == "pilot_chart_live") return m_pilotPlotter.live;
        if (name == "pilot_charts") return m_pilotPlotter.uploads;
        if (name == "pilot_chart_echoes") return m_pilotPlotter.echoes;
        if (name == "console_live") return m_anglerBridge.live || m_pilotPlotter.live;
        const auto& console = m_anglerBridge.live ? m_anglerBridge : m_pilotPlotter;
        if (name == "console_knots") return console.live ? console.panel.params[0].y : 0.f;
        if (name == "console_hdg") return console.live ? console.panel.params[0].x : 0.f;
        if (name == "console_depth") return console.live ? console.panel.params[0].z : 0.f;
        if (name == "console_card" || name == "console_gear") {
            for (const auto& a : m_fleet) {
                if (a.route != aboard() || a.stations.empty()) continue;
                const auto& station = a.stations.front();
                if (station.compass.lod < 0 || station.selector.lod < 0) break;
                if (name == "console_gear") return station.engaged;
                return glm::mod(glm::degrees(station.cardAngle), 360.f);
            }
            return -999;
        }
        if (name == "marine_ready")
            return m_gelcoat.ready() && m_embossing.ready() && m_registrations.ready() && m_squallFaces.ready() &&
                   std::ranges::all_of(m_loungeMaps, [](const auto& map) { return map.ready(); }) &&
                   m_braid[0].ready() && m_braid[1].ready() &&
                   m_teakRelief[0].ready() && m_teakRelief[1].ready();
        if (name == "cruiser_maps")
            return double(
                std::count_if(m_cruiserMaps.begin(), m_cruiserMaps.end(), [](const auto& map) { return map.ready(); }));
        if (name == "plant_ready")
            return !m_maps.empty() && std::ranges::all_of(m_maps, [](const auto& map) { return map.ready(); }) &&
                   !m_groveMaps.empty() &&
                   std::ranges::all_of(m_groveMaps, [](const auto& map) { return map.ready(); });
        if (name == "plant_maps")
            return double(std::count_if(m_maps.begin(), m_maps.end(), [](const auto& map) { return map.ready(); }));
        if (name == "fan_palms") return double(m_fanPalms);
        if (name == "date_palms") return double(m_datePalms);
        if (name == "turnarounds") return double(m_turnarounds);
        if (name == "street_run") return m_streetRun;
        if (name == "reef_patches")
            return double(std::ranges::count_if(m_reefRocks, [](const auto& r) { return r.level < 4; }) +
                          m_eelgrass.visible);
        if (name == "grass_visible") return m_eelgrass.visible;
        if (name == "grass_tufts") return m_eelgrass.tufts;
        if (name == "grass_mb") return double(m_eelgrass.bytes) / 1048576.;
        if (name == "town_batches") return double(m_district.size());
        if (name == "inland_buildings") return double(m_blocks);
        if (name == "beacon_x") return m_beaconAxis.x;
        if (name == "spit_height") return strandHeight({138, -121});
        if (name == "passage_depth") return -groundAt({island::axisAt(340) - 219, 340}).height;
        if (name == "coral_colonies") return double(m_colonies);
        if (name == "reef_cover") {
            float sum = 0;
            for (int i = 0; i < 16; ++i)
                for (int j = 0; j < 16; ++j) sum += groundAt({-168.f + 4 * i, 322.f + 4 * j}).coral;
            return sum / 256.f;
        }
        if (name == "flat_depth") return -groundAt({island::axisAt(340) + 219, 340}).height;
        if (name == "inlet_depth") return -strandHeight({122, -109});
        if (name == "shore_lamps") return double(m_sconceCount + m_jettyLights);
        if (name == "cruise_shadow_distance") return settings.shadowDistance;
        if (name == "driving") return double(bool(m_car));
        if (m_car) {
            auto& car = m_car->read();
            if (name == "car_speed") return car.forward;
            if (name == "car_ready") return double(m_fastback.ready(*m_scans));
            if (name == "car_gear") return car.gear;
            if (name == "car_rpm") return car.rpm;
            if (name == "car_steer") return car.steer;
            if (name == "car_wheels") return car.contacts;
            if (name == "car_x") return car.pose[3].x;
            if (name == "car_z") return car.pose[3].z;
            if (name == "car_brake") return double(car.braking);
            if (name == "car_hood") return double(m_hood);
        }
        if (name == "flying") return double(flying());
        if (name == "sport_rpm") {
            const auto& sport = vessel(Vessel::Cruiser);
            return double(sport.m_revs.crank[0]);
        }
        if (name == "bow_splashes")
            return double(isYacht()   ? m_audio.yacht.impacts()
                          : m_cruiser ? m_audio.cruiser.impacts()
                                      : m_audio.launch.impacts());
        if (name == "float_splashes") return double(m_audio.floats[0].impacts + m_audio.floats[1].impacts);
        if (name.starts_with("wave_")) {
            const auto& sides = flying()    ? m_audio.floats
                                : isYacht() ? m_audio.yacht.bow
                                : m_cruiser ? m_audio.cruiser.bow
                                            : m_audio.launch.bow;
            if (name == "wave_chop") return std::max(sides[0].chop, sides[1].chop);
            if (name == "wave_lap") return std::max(sides[0].lap, sides[1].lap);
            if (name == "wave_enclosure") return std::max(sides[0].enclosure, sides[1].enclosure);
            if (name == "wave_knocks") return sides[0].knocks + sides[1].knocks;
            if (name == "wave_strikes") return sides[0].strikes + sides[1].strikes;
            if (name == "wave_returns") return sides[0].returns + sides[1].returns;
        }
        if (name == "plane_ready") return double(m_planeReady);
        if (name == "plane_lod") return m_planeReady ? m_planeLod : -1;
        if (name == "plane_triangles")
            return m_planeReady ? double(m_scans->model(m_aircraft[m_planeLod])->triangles()) : 0.;
        if (name == "plane_speed") return m_plane.speed;
        if (name == "plane_climb") return m_plane.climb;
        if (name == "plane_light_error") {
            const auto frame = indirectFrame();
            if (!flying() || !m_planeReady || !frame) return std::nullopt;
            return glm::length(glm::vec3(glm::inverse(*frame) * glm::vec4(probeCenter(), 1.f)));
        }
        if (name == "plane_altitude") return m_plane.altitude;
        if (name == "plane_afloat") return double(m_plane.afloat);
        if (name == "plane_heading") return m_plane.heading();
        if (name == "plane_pitch") return glm::degrees(m_plane.pitch);
        if (name == "plane_attack") return glm::degrees(m_plane.attack);
        if (name == "plane_float_contacts" || name == "plane_float_wakes") {
            const unsigned wet = (m_plane.contacts[0].depth > 0) + (m_plane.contacts[1].depth > 0);
            // Render statistics can lag the keel probes by one frame.
            if (name == "plane_float_wakes" && wet != m_stats.waterWakes) return -1.;
            return double(wet);
        }
        if (name == "plane_wing_contacts")
            return double((m_plane.contacts[2].depth > 0) + (m_plane.contacts[3].depth > 0));
        if (name == "plane_stall") return double(m_plane.stall);
        if (name == "plane_load") return m_plane.load;
        if (name == "plane_wing_left") return m_plane.wings.tip.x;
        if (name == "plane_wing_right") return m_plane.wings.tip.y;
        if (name == "plane_gust") return glm::length(m_plane.gust);
        if (name == "plane_rattle") return m_airframe.gain;
        if (name == "plane_rattle_playing") return m_airframe.playing();
        if (name == "plane_rattle_inside") return m_airframe.inside;
        if (name == "plane_vortices") return m_vapour.streams[0].emitting + m_vapour.streams[1].emitting;
        if (name == "plane_vapour") {
            double count = 0;
            for (const auto& s : m_vapour.streams)
                if (s.id) count += m_scene->trail(s.id)->points();
            return count;
        }
        if (name == "plane_inverted") return double(glm::mat3_cast(m_plane.attitude)[1].y < 0);
        if (name == "plane_grounded") return double(m_plane.grounded);
        if (name == "plane_bank") return glm::degrees(m_plane.bank);
        if (name == "plane_rpm") return m_plane.rpm;
        if (name == "plane_ignition") return m_plane.ignition;
        if (name == "plane_starter") return m_plane.cranking();
        if (name == "plane_flaps") return m_plane.flap;
        if (name == "plane_cockpit") return double(m_cockpit);
        if (name == "plane_overview") return double(m_cockpit && m_cabinOverview);
        if (name == "plane_sway") return m_cockpit && !m_cabinOverview ? glm::length(m_pilotHead.head.sway.value) : 0.f;
        if (name == "plane_head_tilt")
            return m_cockpit && !m_cabinOverview ? glm::degrees(glm::length(m_pilotHead.head.gaze.value)) : 0.f;
        if (name == "plane_glance") return m_cockpit ? glm::degrees(m_deckLook.angle.x) : 0.f;
        if (name == "plane_rudder") return m_plane.rudder;
        if (name == "plane_water_steer") return CayRig::throwDegrees * m_plane.rudder * m_plane.floatRudder;
        if (name == "plane_water_lift") return CayRig::liftDegrees * (1.f - m_plane.floatRudder);
        if (name == "plane_elevator") return m_plane.elevator;
        if (name == "plane_aileron") return m_plane.aileron;
#if CRUISER_CLUSTER_LOD
#if CRUISER_PAGES
        if (m_pages) {
            const auto& st = m_pages->stats();
#if CRUISER_GPU_PAGE_FEEDBACK
            if (name == "page_gpu") return double(m_pageGpu);
            if (name == "page_hiz") return double(m_pageZ);
            if (name == "page_read") return double(m_pageRead);
            if (name == "page_hidden") return double(m_pageHidden);
#endif
#if CRUISER_BRANCHES
            if (name == "page_splits") return double(st.splits);
            if (name == "page_refinements") return double(st.refinements);
            if (name == "page_source") return double(st.sourceBytes);
#endif
            if (name == "page_wanted") return double(st.wanted);
            if (name == "page_resident") return double(st.resident);
            if (name == "page_pending") return double(st.pending);
            if (name == "page_bytes") return double(st.bytes);
            if (name == "page_uploads") return double(st.uploads);
            if (name == "page_evictions") return double(st.evictions);
            if (name == "page_failures") return double(st.failures);
            if (name == "page_house") return double(m_pages->active(CoastPages::House));
            if (name == "page_shore") return double(m_pages->active(CoastPages::Shore));
            if (name == "page_peak") return double(m_pages->peakBytes());
            if (name == "page_dense") return double(m_pages->active(CoastPages::Dense));
            if (name == "page_dense_ready") return double(m_pages->ready(CoastPages::Dense));
        }
#endif
        if (name == "stress_span") {
            float nearest = 1e6f;
            for (const auto& cell : m_stress) nearest = std::min(nearest, glm::distance(camera.eye(), cell.centre));
            return m_stress.empty() ? 0.f : nearest * std::tan(0.5f * camera.fovY);
        }
#endif
        if (name == "house_lod") return m_houseReady ? int(m_scans->model(m_saltbay)->lod()) : -1;
        if (name == "house_version") return m_houseReady ? m_scans->model(m_saltbay)->version() : 0;
        if (name == "house_triangles") return m_scans->model(m_saltbay)->triangles();
        if (name == "house_pending") return double(m_scans->model(m_saltbay)->reloading());
        if (name == "saltbay_visible" || name == "saltmarsh_visible") return double(m_houseReady && m_housePass != HousePass::Hidden);
        if (name == "saltbay" || name == "saltmarsh") {
            const auto& house = m_scans->model(m_saltbay);
            return m_houseReady && house.ready() && !house->textures().empty() &&
                           std::ranges::all_of(house->textures(), [](const auto& map) { return map.ready(); })
                       ? 1.0
                       : 0.0;
        }
        if (name == "homes") return double(m_homes);
        if (name == "palms") return double(m_palms);
        if (name == "thickets") return double(m_thickets);
        if (name == "view") return double(int(m_view));
        if (name == "sky") return double(m_sky);
        if (name == "rain") return double(int(m_stats.rain));
        if (name == "snow") return double(int(m_stats.snow));
        if (name == "coverage") return double(m_weather.settings().coverage);
        if (name == "next_flash") return nextFlash();
        if (name == "coastal_grade") return m_grade;
        if (name == "time_of_day") return double(timeOfDay()) / 60.;
        if (name == "night") return m_night ? 1.0 : 0.0;
        if (name == "lamps") return m_lampsOn ? 1.0 : 0.0;
        if (name == "sport_lamps") return m_sportLit;
        // The switches of the boat at whose helm the player is (BoatLamps.h, the sum of the circuits).
        if (name == "boat_lamps") {
            if (m_craft.harbourHull() || isYacht()) {
                for (const auto& a : m_fleet)
                    if (a.route == aboard()) return double(a.lamps.on);
                return 0.;
            }
            return double(m_craft ? m_craft.lamps.on : (m_cruiser ? m_sportLamps : m_launchLamps).on);
        }
        if (name == "launch_lamps") return m_launchLit;
        if (name == "launch_side_lamps") return m_launchLamps.burns(boatlamps::Side);
        if (name == "launch_docking_lamps") return m_launchLamps.burns(boatlamps::Docking);
        if (name == "launch_transom_lamps") return m_launchLamps.burns(boatlamps::Underwater);
        // How deep the lower edge of the first hull's transom runs (m), and how far the sea has left it (0..1).
        if (name == "transom_depth") return m_transomDepth;
        if (name == "transom_dry") return m_transomDry;
        if (name == "water_lights") return double(m_stats.waterLights);
        if (name == "water_bed_instances") return double(m_stats.waterBedInstances);
        if (name == "water_bed_layers") return double(m_stats.waterBedLayers);
        if (name == "water_wash") return double(m_stats.waterWash);
        if (name == "water_bed_draws") return double(m_stats.waterBedDraws);
        if (name == "water_rays") return waterRaysActive(m_stats) ? 1.0 : 0.0;
        if (name == "water_caustics") return m_stats.waterCaustics ? 1.0 : 0.0;
        if (name == "shores") return m_shores ? 1.0 : 0.0;
        if (name == "lights") return double(m_stats.lights);
        if (name == "boat_x") return double(m_boat.position.x);
        if (name == "boat_z") return double(m_boat.position.y);
        if (name == "helm_hud") return m_helmHud;
        if (name == "instrument_detail") return m_detailHud;
        if (name == "helm") return m_helm || manualStrategy();
        if (name == "camera_reach") return camera.clearanceReach;
        if (name == "camera_lift") return double(glm::degrees(std::max(0.f, camera.clearancePitch - camera.pitch)));
        if (name == "boat_speed") return double(m_boatSpeed);
        if (name == "boat_wet") return double(coatOf(aboard()).wet);
        if (name == "boat_drops") return double(coatOf(aboard()).clock);
        if (name == "boat_rained") return double(coatOf(aboard()).soaked);
        if (name == "boat_rain") return double(rainAt(m_boat.position));
        if (name == "boat_wind")
            return double(glm::length(windAt({m_boat.position.x, m_desc.level + 10.f, m_boat.position.y})));
        if (name == "showering") return m_showering;
        if (name == "showers") return m_showering ? m_passing.alive() : 0;
        if (name == "shower_clouded") {
            const auto* near = m_showering ? m_passing.nearest(m_boat.position) : nullptr;
            return near ? double(m_passing.clouded(*near, m_weather.airOffset())) : 0.0;
        }
        if (name == "shower_often") return int(m_showers);
        if (name == "shower_wind") return double(m_showering ? m_passing.freshens(m_boat.position) : 1.f);
        if (name == "rainbow") return m_stats.rainbow ? 1. : 0.;
        if (name == "shower_distance") {
            const auto* near = m_showering ? m_passing.nearest(m_boat.position) : nullptr;
            return near ? double(glm::distance(m_boat.position, near->at)) : -1.0;
        }
        if (name == "turn_radius" && m_sail) {
            // Water-relative radius once the sideslip has settled.
            const auto& bodies = m_world->bodies();
            const auto v = bodies.GetLinearVelocity(m_hull);
            const float rate = std::abs(bodies.GetAngularVelocity(m_hull).GetY());
            return std::hypot(v.GetX() - m_bodyCurrent.x, v.GetZ() - m_bodyCurrent.z) / std::max(.001f, rate);
        }
        if (name == "boat_yaw") return double(glm::degrees(m_boat.yaw));
        if (name == "boat_submerged") return m_sail ? double(m_buoyancy.submerged(m_hull)) : 0.0;
        if (name == "sail") return m_sail ? 1.0 : 0.0;
        if (name == "water_wakes") return double(m_stats.waterWakes);
        if (name == "water_wake_steps") return double(m_stats.waterWakeSteps);
        if (name == "water_wake_map") return m_stats.waterWakeMap ? 1.0 : 0.0;
        if (name == "water_under") return m_stats.waterUnder ? 1.0 : 0.0;
        if (name == "spindrift") return m_scene ? double(m_scene->particlesAlive(m_mist)) : 0.0;
        if (name == "model") return int(m_model);
        if (name == "express_live") return m_express.live;
        if (name == "express_spill") return m_express.spill;
        if (name == "express_depth") return m_express.panel.params[0].z;
        if (name == "express_echoes") return m_express.echoes;
        if (name == "angler_echoes") return m_anglerBridge.echoes;
        if (name == "express_knots") return m_express.panel.params[0].y;
        if (name == "express_rpm") return BridgeDisplay::figure(m_express.panel.params[1].z);
        if (name == "express_lod") return m_sportHelm.station.lod;
        if (name == "express_wheel") return glm::degrees(m_sportHelm.rim);
        if (name == "express_gear") return m_sportHelm.gear;
        if (name == "express_power") return glm::degrees(m_sportHelm.throwAngle);
        if (name == "bridge_echoes") return m_bridge.echoes;
        if (name == "bridge_sweep") return glm::degrees(m_bridge.panel.params[2].w);
        if (name == "bridge_wheel" || name == "bridge_power" || name == "bridge_lod" || name == "bridge_gear") {
            for (const auto& a : m_fleet)
                if (a.helm && a.route == 6) {
                    if (name == "bridge_gear") return a.helm->gear;
                    if (name == "bridge_lod") return a.helm->station.lod;
                    return glm::degrees(name == "bridge_wheel" ? a.helm->rim : a.helm->throwAngle);
                }
            return 0.;
        }
        if (name == "locker_teak") return m_swimSheet.ready();
        if (name == "yacht_shaft_lod" || name == "yacht_spin" || name == "yacht_foil" || name == "yacht_weave_lod" ||
            name == "yacht_step_lod") {
            for (const auto& a : m_fleet) {
                if (a.route != 6 || !a.shafts) continue;
                if (name == "yacht_shaft_lod") return a.shafts->bed.lod;
                if (name == "yacht_weave_lod") return a.shafts->weave.lod;
                if (name == "yacht_step_lod") return a.shafts->steps.lod;
                if (name == "yacht_spin") return a.shafts->spin;
                return glm::degrees(a.shafts->angle);
            }
            return -1;
        }
        if (name == "angler_cord_mm" || name == "angler_cord_stretch") {
            for (const auto& a : m_fleet) {
                if (!a.angler || a.route != CruiserMenu::angler) continue;
                const auto& cord = a.angler->handset.lead;
                return name.ends_with("_mm") ? cord.swing() * 1000.f : cord.stretch();
            }
            return -1;
        }
        if (name == "pilot_cord_lower_mm" || name == "pilot_cord_upper_mm" ||
            name == "pilot_cord_lower_stretch" || name == "pilot_cord_upper_stretch") {
            for (const auto& a : m_fleet) {
                if (!a.pilot || a.route != CruiserMenu::pilot) continue;
                const auto& cord = a.pilot->radios[name.starts_with("pilot_cord_upper")].lead;
                return name.ends_with("_mm") ? cord.swing() * 1000.f : cord.stretch();
            }
            return -1;
        }
        if (name == "pilot_deck_lod" || name == "pilot_prop_lod" || name == "pilot_rudder_lod" ||
            name == "pilot_prop" || name == "pilot_prop_stbd" || name == "pilot_rudder") {
            for (const auto& a : m_fleet) {
                if (!a.pilot || a.route != CruiserMenu::pilot) continue;
                if (name == "pilot_deck_lod") return a.pilot->deck.lod;
                if (name == "pilot_prop_lod") return a.pilot->prop[0].lod == a.pilot->prop[1].lod ? a.pilot->prop[0].lod : -1;
                if (name == "pilot_rudder_lod") return a.pilot->rudder[0].lod == a.pilot->rudder[1].lod ? a.pilot->rudder[0].lod : -1;
                if (name == "pilot_prop") return a.pilot->phase[0];
                if (name == "pilot_prop_stbd") return -a.pilot->phase[1];
                return glm::degrees(a.pilot->helm);
            }
            return -1;
        }
        if (name == "squall_displays") return m_squallPanel.live;
        if (name == "squall_knots") return m_squallPanel.panel.params[0].y;
        if (name == "squall_depth") return m_squallPanel.panel.params[0].z;
        if (name == "squall_heading") return m_squallPanel.panel.params[0].x;
        if (name == "squall_rpm_port") return BridgeDisplay::figure(m_squallPanel.panel.params[1].x);
        if (name == "squall_rpm_stbd") return BridgeDisplay::figure(m_squallPanel.panel.params[1].y);
        if (name == "bow_chart_live") return m_launchPlotter.live;
        if (name == "bow_charts") return m_launchPlotter.uploads;
        if (name == "bow_chart_echoes") return m_launchPlotter.echoes;
        if (name == "bow_chart_depth") return m_launchPlotter.panel.params[0].z;
        if (name == "bow_chart_heading") return m_launchPlotter.panel.params[0].x;
        if (name == "bow_hull_lod") return m_launchGear.hull.lod;
        if (name == "bow_wheel_lod") return m_launchGear.wheel.lod;
        if (name == "bow_tilt_lod") return m_launchGear.tilt.lod;
        if (name == "bow_gate_lod") return m_launchGear.gate.lod;
        if (name == "bow_lanyard_lod") return m_launchGear.lanyard.lod;
        if (name == "aerial_mm") return m_aerials ? 1000 * m_aerials->swing() : 0;
        if (name == "aerial_aft_mm") return m_aerials ? 1000 * m_aerials->rods[0].bend().z : 0;
        if (name == "lanyard_lean") return m_lanyard.lean();
        if (name == "lanyard_mm") return 1000 * m_lanyard.length(Lanyard::bowrider);
        if (name == "bow_mount_lod") return m_launchGear.mount.lod;
        if (name == "bow_hose_lod") return m_launchGear.hose.lod;
        if (name == "bow_drive_lod") return m_launchGear.drive.lod;
        if (name == "bow_prop_lod") return m_launchGear.prop.lod;
        if (name == "express_shell_lod") return m_sportRig.shell.lod;
        if (name == "express_trim_lod") return m_sportRig.trim.lod;
        if (name == "express_drive_lod") return m_sternDrives.shield.lod;
        if (name == "express_steer") return glm::degrees(m_sternDrives.angle);
        if (name == "express_spin") return m_sternDrives.spin;
        if (name == "locker_lod") return m_locker.lod;
        if (name == "cruiser") return m_cruiser ? 1.0 : 0.0;
        if (name == "marine_clouds") return settings.marineClouds && marchedClouds(m_stats.clouds) ? 1.0 : 0.0;
        if (name == "storm_sky") return settings.stormSky && marchedClouds(m_stats.clouds) ? 1.0 : 0.0;
        if (name == "sea_mist") return m_sky == skyIndex("mist") ? 1.0 : 0.0;
        if (name == "bow_sheets") return double(bowSpray().sheets());
        if (name == "bow_pit") return std::max(bowPits().x, bowPits().y); // 0..1, of the water beside her after a blow
        if (name == "bow_press") return m_bowPress; // 0..1, of the wave the bow pushes up
        if (name == "bow_foot") return std::max(bowSpray().moved(0), bowSpray().moved(1)); // m, outside its place on the plane
        if (name == "prop_jet") return double(m_wash.live(0) + m_wash.live(1) + m_wash.live(2));
        if (name == "prop_centre") return double(m_wash.live(2));
        if (name == "prop_ribbon") return double(m_wash.seen());
        if (name == "rotor_lod") {
            for (const auto& a : m_fleet)
                if (a.route == CruiserMenu::angler) return a.rotorLod;
            return -1;
        }
        if (name == "wash_port") return m_craftWash.surface.thrust.x;
        if (name == "wash_starboard") return m_craftWash.surface.thrust.y;
        if (name == "wash_centre") return m_craftWash.streams[2].strength;
        if (name == "wash_aft") return glm::dot(m_craftWash.streams[0].axis, glm::vec3(m_boat.transform[2]));
        if (name == "prop_port") return double(m_wash.live(0));
        if (name == "prop_starboard") return double(m_wash.live(1));
        if (name == "prop_phase") return double(m_propPhase);
        // rad/s, the slowest and the fastest of the propellers that turn along with the gears in the air.
        if (name == "gear_drag" || name == "gear_drag_most") {
            const auto bank = std::span(m_gearDrag).first(engineCount(m_model));
            return name == "gear_drag" ? std::ranges::min(bank) : std::ranges::max(bank);
        }
        if (name == "idle_outlets") return m_idleWater.count;
        // The driest of the boat's propellers or intakes, 0 to 1, and the fastest engine over the speed asked of it.
        if (name == "prop_wet" || name == "engine_race") {
            float wet = 1.f, race = 0.f;
            for (unsigned i = 0; i < m_revs.count(); ++i) {
                wet = std::min(wet, driveImmersion(*this, m_model, i));
                race = std::max(race, m_revs.ratio(i));
            }
            return double(name == "prop_wet" ? wet : race);
        }
        if (name == "prop_bubbles") return m_scene ? double(m_scene->particlesAlive(m_bubbles)) : 0.0;
        if (name == "prop_foam") return m_scene ? double(m_scene->particlesAlive(m_froth)) : 0.0;
        if (name == "crest_spray") return m_scene ? double(m_scene->particlesAlive(m_crestSpray)) : 0.0;
        if (name == "spray") return m_scene ? double(bowSpray().drops(*m_scene)) : 0.0;
        return std::nullopt;
    }

    bool set(Context& c, std::string_view name, std::string_view value) override {
#ifdef CRUISER_STUDIO
        if (auto result = m_director.command(*this, name, value)) return *result;
#endif
        (void)c;
        const std::optional<float> number = parseFloat(value);
        const std::optional<bool> flag = parseBool(value);
        m_stillFrames = 0;
        if (name == "coral_detail" && flag && !openSea()) {
            m_corals.enabled = *flag;
            return true;
        }
        if (m_survey && name == "ships") {
            auto* port = m_docks.find("port");
            return port && m_ships.dock(*m_scans, *port, value, playersBoats());
        }
        if (m_survey && name.starts_with("ship_")) return m_ships.set(*m_scans, name, value);
        if (name == "lee" && flag) {
            m_leeOff = !*flag;
            return true;
        }
        if (name == "surf" && flag) {
            m_surfOff = !*flag;
            return true;
        }
        if (flag && name.starts_with("surf_") && m_surfSound.set(name, *flag)) return true;
        if (name == "lee_live" && flag) {
            m_leeLive = *flag;
            return true;
        }
        if (name == "lee_paint" && number) {
            m_lee.setPaint(int(*number));
            return true;
        }
        if (name == "helm_light" && m_menu) return m_menu->setLight(value);
        if (name == "helm_textures" && m_menu) return m_menu->setTextures(value);
        if (name == "helm_filter" && m_menu) return m_menu->setFilter(value);
        if (name == "helm_trees" && m_menu && number) {
            if (!m_menu->setTrees(int(*number))) return false;
            lightLeaves();
            return true;
        }
        if (name == "texture_fit" && flag) {
            m_coarseTime = 0;
            return textures::setFit(*m_scans, *flag);
        }
        // The choices of the graphics page as its file keeps them.
        if (name == "helm_graphics" && m_menu && (m_helm || m_strategy)) {
            m_menu->restore(value);
            startGraphics();
            return true;
        }
        if (name == "helm_hud" && flag) {
            m_helmHud = *flag;
            return true;
        }
        if (name == "eye_adaptation" && number && *number >= 0.f && *number <= 1.f) {
            m_eyeAdaptation = *number;
            return true;
        }
        if (name == "portrait_light" && c.app.scripted() && m_survey) {
            if (value == "off") m_portraitLight = PortraitLight::Off;
            else if (value == "sun") m_portraitLight = PortraitLight::Sun;
            else if (value == "sky") m_portraitLight = PortraitLight::Sky;
            else if (value == "both") m_portraitLight = PortraitLight::Both;
            else if (value == "dark") m_portraitLight = PortraitLight::Dark;
            else return false;
            cameraCut = true;
            return true;
        }
        if (name == "eye_highlight_weight" && number && *number >= 0.f && *number <= 1.f) {
            m_eyeHighlights = *number;
            return true;
        }
        if (name == "shade_exposure" && number && *number >= 1.f && *number <= 6.f) {
            m_shadeExposure = *number;
            return true;
        }
        if (name == "flicker_filter" && number && *number >= 0.f && *number <= 1.f) {
            m_flickerFilter = *number;
            return true;
        }
        if (name == "sun_glare" && number && *number >= 0.f && *number <= 4.f) {
            m_sunGlare = *number;
            return true;
        }
        if (m_spit && name == "spit_stage" && number && *number >= 0 && *number <= 4 && *number == std::floor(*number)) {
            m_spitWeather.stage = int(*number);
            cameraCut = true;
            return true;
        }
        if (m_spit && name == "spit_bounce" && flag) {
            m_spitWeather.bounce = *flag;
            return true;
        }
        if (m_spit && name == "clear_air" && flag) { // no haze or fog: comparisons with the path tracer, which has none
            m_clearAir = *flag;
            return true;
        }
        if (m_spit && name == "spit_reach" && number) {
            if (!(*number >= 0 && *number <= 400)) return false;
            m_spitWeather.reach = float(*number);
            return true;
        }
        if (m_spit && name == "spit_gather" && flag) {
            m_spitWeather.gather = *flag;
            return true;
        }
        if (m_spit && name == "spit_cover" && flag) {
            m_spitGroundCover = *flag;
            return true;
        }
        if (m_spit && name == "sky") {
            if (value == "shower") spitWeather(skyIndex("trades"), true);
            else if (const int sky = skyIndex(value); sky < int(kSkies.size())) spitWeather(sky);
            else return false;
            return true;
        }
        if (m_spit && name == "spit_map" && flag) {
            m_chart.open = *flag;
            return true;
        }
        if (m_spit && name == "spit_view" && number && *number >= 0 && *number < spitViews && *number == std::floor(*number)) {
            spitView(unsigned(*number));
            return true;
        }
        if (m_spit && name != "clock" && name != "water_rays" && name != "reflection_filter" && name != "hull_rays" &&
            name != "sea" && name != "look" && name != "quality" && name != "time_of_day" &&
            name != "freeze" && name != "clouds" && name != "shores" && name != "reflections" &&
            name != "caustics" && name != "sun_elevation" && name != "sun_azimuth") return false;
        if (name == "manual_graphics" && flag) {
            // Let scripted graphics settings survive the next helm update.
            m_manualGraphics = *flag;
        } else if (name == "departure" && !m_strategy && !m_rescue) {
            // Photograph the menu presets without moving the boat, landmarks or camera.
            const auto& names = DepartureWeather::presetNames;
            const auto it = std::ranges::find(names, value);
            if (it == names.end()) return false;
            const DepartureWeather weather{DepartureWeather::Preset(it - names.begin())};
            if (solo()) m_menu->weather = weather;
            cruiseConditions(weather);
            setLamps(m_night || m_elevation < 9.f);
        } else if (name == "sea") {
            const auto it = std::ranges::find(kSeas, value, &SeaPreset::id);
            if (it == kSeas.end()) return false;
            setSea(int(it - kSeas.begin()));
        } else if (name == "sky") {
            const int sky = skyIndex(value);
            if (sky == int(kSkies.size())) return false;
            selectWeather(sky);
        } else if (name == "look") {
            const auto it = std::ranges::find(kLooks, value, &LookPreset::id);
            if (it == kLooks.end()) return false;
            m_sea.look = int(it - kLooks.begin());
            applySea();
        } else if (name == "quality") {
            if (value == "off")
                settings.water = Water::Off;
            else if (value == "low")
                settings.water = Water::Low;
            else if (value == "medium")
                settings.water = Water::Medium;
            else if (value == "high")
                settings.water = Water::High;
            else
                return false;
        } else if (name == "compute" && flag) {
            settings.waterCompute = *flag;
        } else if (name == "shores" && flag) {
            setShores(*flag);
        } else if (name == "water_rays" && flag) {
            setWaterRays(settings, *flag && m_menu->canTraceWater());
        } else if (name == "reflection_filter" && flag) {
            filterWaterImage(settings, *flag);
        } else if (name == "near_image" && flag) {
            mirrorBehindNear(settings, *flag ? kNearReach : 0.f); // comparisons
        } else if (name == "roof_hatch" && flag) {
            m_roof.open = *flag;
        } else if (name == "roof_placed" && number) {
            m_roof.place(*number);
        } else if (name == "bimini" && flag) {
            m_craft.bimini.open = *flag;
        } else if (name == "bimini_placed" && number) {
            m_craft.bimini.place(*number);
        } else if (name == "lid" && flag) {
            m_craft.hatch.open = *flag;
        } else if (name == "lid_placed" && number) {
            m_craft.hatch.place(*number);
        } else if (name == "wipers" && number) {
            wipers().pace = ScreenWipers::Pace(std::clamp(int(*number), 0, int(ScreenWipers::Fast)));
            wipers().held = false;
        } else if (name == "wiper_placed" && number) { // share of the way to the outer end
            wipers().park();
            wipers().phase = std::acos(1.f - 2.f * std::clamp(float(*number), 0.f, 1.f)) / glm::two_pi<float>();
            wipers().held = true;
        } else if (name == "glass_surge" && number && c.app.scripted()) {
            if (!(*number >= 0 && *number <= 4 && std::floor(*number) == *number)) return false;
            m_glassSurge = GlassSurge::Pattern(int(*number));
        } else if (name == "glass_wet" && number) {
            m_glassWork.wait();
            for (auto& pane : m_glass.pane)
                if (pane.there()) pane.water.scatter(*number);
        } else if (name == "wind_patches" && number) { // 0..1, the fields of wind seen from the air
            m_sea.windPatches = float(*number);
            applySea();
        } else if (name == "sea_over" && number) { // mm of a sea that comes over the bow now
            const auto& front = m_panes.front;
            seaOver(float(*number), 0, {0, std::min(1.35f, front.y - .65f), front.z - m_panes.bow}, 4.5f);
        } else if (name == "searchlight" && flag) {
            m_craft.lamps.search = *flag;
        } else if (name == "anchor" && flag) {
            switchAnchor(*flag);
        } else if (name == "gate" && flag) {
            screenGate().open = *flag;
        } else if (name == "gate_placed" && number) {
            screenGate().place(*number);
        } else if (name == "engine_tilt" && number) {
            const float lower = hasSternDrives() ? TwinDrive::trimIn : 0.f;
            engineTilt().place(std::min(glm::radians(*number) - lower, tiltLimit()));
        } else if (name == "engine_tilt_run" && number) {
            engineTilt().run = *number > 0 ? 1 : *number < 0 ? -1 : 0;
        } else if (name == "hull_rays" && flag) {
            m_hullRays = *flag;
        } else if (name == "reflections" && flag) {
            settings.waterReflections = *flag;
        } else if (name == "caustics" && flag) {
            settings.waterCaustics = *flag;
        } else if (name == "clouds" && flag) {
            m_clouds = *flag;
        } else if (name == "drone" && c.app.scripted()) {
            return flyDrone(value);
        } else if ((name == "gull_home" || name == "gull_shore" || name == "gull_islet") && c.app.scripted()) {
            return flyToGulls(name, value);
        } else if ((name == "gull_view" || name == "gull_boat") && c.app.scripted()) {
            return watchGulls(value, name == "gull_boat");
        } else if (name == "stand" && c.app.scripted()) {
            return standOnDeck(value);
        } else if (name == "shower" && c.app.scripted()) {
            // "x,z,age": one that has lived for so many seconds stands there now. "off", "rare", "often": all of them.
            using Frequency = BayShowers::Frequency;
            if (value == "off" || value == "rare" || value == "often") {
                m_showers = value == "off" ? Frequency::Never : value == "rare" ? Frequency::Rare : Frequency::Often;
                return true;
            }
            const auto v = numbers(value);
            if (v.size() != 3 || !showery()) return false;
            passShowers();
            // It needs a street of clouds over the place, so the weather goes on until one has come. The hour stays.
            const auto air = m_weather.settings().wind;
            const BayShowers::Shower grown{
                .at = {v[0], v[1]}, .radius = BayShowers::largest, .reach = BayShowers::widest};
            double later = m_weather.time();
            for (auto gone = m_weather.airOffset();
                 m_passing.clouded(grown, gone) < .97f && later < m_weather.time() + 14400.;
                 gone = air.direction * float(air.speed * later))
                later += 30.;
            if (later != m_weather.time()) m_weather.setTime(later);
            m_passing.bring({v[0], v[1]}, v[2], m_weather.time());
            cameraCut = true;
        } else if (name == "shower_menu" && c.app.scripted() && flag) {
            m_menu->showerChoice = *flag;
        } else if (name == "weather_ahead" && c.app.scripted() && number) {
            // The weather and the water on the boats go on for so many seconds within one frame.
            for (float left = std::clamp(*number, 0.f, 3600.f); left > 0.f; left -= .5f) {
                m_weather.update(std::min(left, .5f));
                passShowers();
                wetBoats(std::min(left, .5f));
            }
            cameraCut = true;
        } else if (name == "bay_models" && c.app.scripted() && number) {
            m_bayModels = glm::clamp(*number, 0.f, 9.f); // comparisons of the pictures with the models
        } else if (name == "plane_at" && c.app.scripted()) {
            return placePlane(value);
        } else if (name == "survey_camera" && m_strategy && flag) {
            // Let scripted shore inspections keep the supplied eye and lens.
            m_surveyCamera = *flag;
        } else if (name == "freeze" && flag) {
            m_freeze = *flag;
            if (!m_freeze) m_showBowWater = m_showBowFan = m_showBurst = true;
            m_clock = sectionTime;
        } else if (name == "bow_water" && c.app.scripted() && m_freeze && flag) {
            // Compare a landing with and without the drops at the very
            // same instant. Leave the wave, wake and puff history alone.
            m_showBowWater = *flag;
        } else if (name == "bow_fan" && c.app.scripted() && m_freeze && flag) {
            m_showBowFan = *flag; // the same for the sheet that runs along her shoulders
        } else if (name == "slam_burst" && c.app.scripted() && m_freeze && flag) {
            m_showBurst = *flag; // and for what a landing throws aside
        } else if (name == "clock" && number) {
            resetWaveMotion();
            m_clock = sectionTime = double(*number);
            m_weather.setTime(kWeatherStart + m_clock);
            m_passing.forget();
            for (auto& palm : m_palmWind) palm.first = true;
            for (auto& grove : m_groves) grove.next = -1;
#if CRUISER_VISIBILITY
        } else if (name == "wall_culling" && flag) {
            settings.occlusionCulling = *flag;
#if CRUISER_CLUSTER_LOD
        } else if (name == "stress_count" && m_clusterPilot && !m_rockStream && m_houseReady && number) {
            if (!(*number >= 0 && *number <= 100 && std::floor(*number) == *number)) return false;
            return buildStressGrid(int(*number));
        } else if (name == "stress_rocks" && !m_stress.empty()) {
            if (value != "dense" && value != "coarse") return false;
            for (const auto& cell : m_stress) {
#if CRUISER_PAGES
                if (m_pages) m_pages->show(cell.rockSite, value == "dense");
#endif
                if (cell.dense) m_scene->setVisible(cell.dense, value == "dense");
                m_scene->setVisible(cell.coarse, value == "coarse");
            }
        } else if (name == "stress_houses" && !m_stress.empty() && flag) {
            for (const auto& cell : m_stress) {
#if CRUISER_PAGES
                if (m_pages) m_pages->show(cell.houseSite, *flag);
#endif
                if (cell.house) m_scans->setVisible(cell.house, *flag);
            }
        } else if (name == "cluster_memory_mib" && m_clusterPilot && number) {
            if (!(*number >= 0 && *number <= 512 && std::floor(*number) == *number)) return false;
            return [&](auto& cfg) {
                if constexpr (requires { cfg.clusterWorkspaceBytes; }) {
                    cfg.clusterWorkspaceBytes = std::uint32_t(*number) << 20;
                    return true;
                }
                return false;
            }(settings);
        } else if (name == "cluster_visibility" && m_clusterPilot && flag) {
            return [&](auto& cfg) {
                if constexpr (requires { cfg.clusterVisibilityBuffer; }) {
                    cfg.clusterVisibilityBuffer = *flag;
                    return true;
                }
                return false;
            }(settings);
#if CRUISER_GPU_PAGE_FEEDBACK
        } else if (name == "cluster_page_gpu" && m_pages && flag) {
            settings.gpuPageRequests = *flag;
        } else if (name == "page_reset_counters" && m_pages && flag && *flag) {
            m_pageGpu = m_pageZ = m_pageRead = m_pageHidden = m_pageCpu = 0;
#endif
        } else if (name == "cluster_gpu" && m_clusterPilot && flag) {
            settings.gpuClusterLod = *flag;
        } else if (name == "cluster_adaptive" && m_clusterPilot && flag) {
            return [&](auto& cfg) {
                if constexpr (requires { cfg.clusterLodAdaptiveHiZ; }) {
                    cfg.clusterLodAdaptiveHiZ = *flag;
                    return true;
                }
                return false;
            }(settings);
        } else if (name == "cluster_readback" && m_clusterPilot && flag) {
            m_readList = *flag;
        } else if ((name == "cluster_driven" || name == "cluster_hiz" || name == "cluster_temporal") &&
                   m_clusterPilot && flag) {
            return [&](auto& cfg) {
                if constexpr (requires { cfg.gpuDrivenClusters; }) {
                    if (name == "cluster_driven")
                        cfg.gpuDrivenClusters = *flag;
                    else if (name == "cluster_hiz")
                        cfg.clusterLodHiZ = *flag;
                    else if constexpr (requires { cfg.clusterLodTemporalHiZ; })
                        cfg.clusterLodTemporalHiZ = *flag;
                    else
                        return false;
                    return true;
                }
                return false;
            }(settings);
        } else if (name == "cluster_audit" && m_clusterPilot && flag) {
            settings.clusterLodAudit = *flag;
        } else if (name == "cluster_lod" && m_clusterPilot && flag) {
            settings.clusterLodErrorPixels = *flag ? 1.5f : 0.f;
#endif
        } else if (name == "cluster_culling" && flag) {
            settings.clusterCulling = *flag;
        } else if (name == "gpu_clusters" && flag) {
            settings.gpuClusterCulling = *flag;
        } else if (name == "sun_culling" && flag) {
            settings.shadowCasterCulling = *flag;
        } else if (name == "shadow_lod" && flag) {
            settings.shadowLod = *flag;
        } else if (name == "shadow_caster_size" && number && *number >= 0.f && *number < 1.f) {
            settings.shadowCasterMinSize = *number;
        } else if (name == "shadow_cache" && flag) {
            settings.cacheStaticShadows = *flag;
        } else if (name == "shared_wind" && flag) {
            settings.surfaceVertexBudget = *flag ? 524288 : 0;
#endif
#if CRUISER_SIM_LOD
        } else if (!m_strategy && name == "simulation_lod" && flag) {
            m_simulationLod = *flag;
#endif
        } else if (name == "far_blur" && flag) {
            settings.distanceDetail.blur = *flag;
        } else if (name == "reduce_trees" && flag) {
            m_reduceTrees = *flag;
        } else if (name == "rest_palms" && flag) {
            settings.distanceDetail.stopMotion = *flag;
        } else if (name == "coastal_grade" && number && *number >= 0.f && *number <= 1.f) {
            m_grade = *number;
        } else if (name == "time_of_day" && number && *number >= 0 && *number <= 24) {
            setTimeOfDay(std::fmod(float(*number) * 60.f, 1440.f));
        } else if (name == "sun_elevation" && number) {
            setElevation(*number);
        } else if (name == "sun_azimuth" && number) {
            m_minute = -1;
            m_azimuth = *number;
        } else if (name == "night" && flag) {
            m_minute = -1;
            m_night = *flag;
            setLamps(m_night || m_elevation < 9.f);
        } else if (name == "lamps" && flag) {
            setLamps(*flag);
        } else if (name == "wakes" && flag) {
            settings.waterWakes = *flag;
        } else if (CurrentSettings::supported && name.starts_with("current_")) {
            if (name == "current_speed" && number && *number >= 0 && *number <= 3)
                m_current.speed = *number;
            else if (name == "current_to" && number && *number >= 0 && *number <= 360)
                m_current.bearing = *number;
            else if (name == "current_turbulence" && number && *number >= 0 && *number <= 1)
                m_current.turbulence = *number;
            else if (name == "current_wakes" && flag)
                m_current.wake = *flag;
            else if (name == "current_wash" && flag)
                m_current.wash = *flag;
            else if (name == "current_boat" && flag && !m_strategy)
                m_current.boat = *flag;
            else
                return false;
            updateCurrent();
        } else if (number && setSeaValue(name, *number)) {
            m_sea.preset = -1;
            applySea();
        } else if (name == "boat_x" && number) {
            m_boat.position.x = *number;
            moveHull();
        } else if (name == "boat_z" && number) {
            m_boat.position.y = *number;
            moveHull();
        } else if (name == "boat_wet" && number && c.app.scripted()) {
            m_coats[std::size_t(aboard())].wet = glm::clamp(*number, 0.f, 1.f);
        } else if (name == "boat_yaw" && number) {
            m_boat.yaw = glm::radians(*number);
            moveHull();
        } else if (name == "boat_roll" && number && m_sail) {
            // Scenario setup only. Rotate the body, letting the next physics tick detect a capsize.
            const auto yaw = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), m_boat.yaw);
            const auto roll = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), glm::radians(*number));
            m_world->bodies().SetRotation(m_hull, yaw * roll, JPH::EActivation::Activate);
            readHull(1.f);
        } else if (name == "boat_drop" && number && m_sail && c.app.scripted() && !m_hull.IsInvalid()) {
            // Scenario setup only. So many metres up, from where she falls. Her way stays.
            const auto at = m_world->bodies().GetPosition(m_hull);
            m_world->bodies().SetPosition(m_hull, at + JPH::Vec3(0, *number, 0), JPH::EActivation::Activate);
            readHull(1.f);
        } else if (name == "boat_way" && number && m_sail && c.app.scripted() && !m_hull.IsInvalid()) {
            // Scenario setup only. Under way at once, m/s ahead.
            const auto v = m_world->bodies().GetLinearVelocity(m_hull);
            m_world->bodies().SetLinearVelocity(
                m_hull, JPH::Vec3(-std::sin(m_boat.yaw) * *number, v.GetY(), -std::cos(m_boat.yaw) * *number));
            readHull(1.f);
        } else if (m_strategy) {
            return false;
        } else if (name == "tree_render") {
            if (value == "normal")
                m_treePass = TreePass::Normal;
            else if (value == "unshadowed")
                m_treePass = TreePass::NoCaster;
            else if (value == "hidden")
                m_treePass = TreePass::Hidden;
            else if (value == "reduced")
                m_treePass = TreePass::Reduced;
            else
                return false;
        } else if (name == "house_lod") {
            if (value == "auto")
                m_houseLod = -1;
            else if (value == "full")
                m_houseLod = 0;
            else if (value == "middle")
                m_houseLod = 1;
            else if (value == "far")
                m_houseLod = 2;
            else
                return false;
        } else if (name == "saltbay_render" || name == "saltmarsh_render") {
            if (value == "full")
                m_housePass = HousePass::Full;
            else if (value == "unshadowed")
                m_housePass = HousePass::NoCaster;
            else if (value == "hidden")
                m_housePass = HousePass::Hidden;
            else
                return false;
            applyHousePass();
        } else if (name == "warm_engines" && flag && c.app.scripted() && !m_strategy) {
            // Explicit setup for measurements that begin at settled idle or under way.
            m_warmEngines = *flag;
            if (m_helm && atIgnition() && !m_rescue) boardEngines();
        } else if (name == "helm" && flag) {
            if (*flag)
                takeHelm(0);
            else
                releaseHelm();
        } else if (name == "rider_view" && m_helm && riderViews() && number && *number >= 0 &&
                   *number <= riderViews() && *number == std::floor(*number)) {
            if (*number && capsized()) return false;
            riderView(int(*number));
        } else if (name == "storm" && (value == "sea" || value == "boat")) {
            storm(value == "boat");
        } else if (name == "model") {
            if (value == "yacht")
                selectBoat(Vessel::Yacht);
            else if (value == "cruiser")
                selectBoat(Vessel::Cruiser);
            else if (value == "bowrider")
                selectBoat(Vessel::Bowrider);
            else
                return false;
        } else if (name == "cruise" && (value == "yard" || value == "view-daybreak") && m_survey) {
            takeHelm(CruiserMenu::jet);
            setSea(0); // Calm for the close view from the Jet 190.
            m_boat.position = bay::Yard::quay + glm::vec2(104.f, 35.f);
            m_boat.yaw = glm::radians(90.f);
            moveHull();
            chaseView();
            if (value == "view-daybreak") viewDaybreak();
        } else if (name == "cruise" && value == "port" && m_survey && m_docks.find("port")) {
            takeHelm(CruiserMenu::jet);
            setSea(0);
            // Off the head of the small pier, with the cargo quay on her bow.
            const auto& port = *m_docks.find("port");
            const auto at = port.view({-118.f, 0, 52.f});
            m_boat.position = {at.x, at.z};
            m_boat.yaw = -glm::radians(port.bearing(9.f));
            moveHull();
            chaseView();
        } else if (m_isles && (name == "cruise" || name == "model" || name == "storm")) {
            constexpr std::array<std::pair<std::string_view, int>, 7> crafts{{{"jet", CruiserMenu::jet},
                                                                                  {"angler", CruiserMenu::angler},
                                                                                  {"bowrider", kBowriderRoute},
                                                                                  {"day", 0},
                                                                                  {"squall", CruiserMenu::squall},
                                                                                  {"pilot", CruiserMenu::pilot},
                                                                                  {"cay172", CruiserMenu::cay}}};
            const auto it = std::ranges::find(crafts, value, &std::pair<std::string_view, int>::first);
            if (name != "cruise" || it == crafts.end() || home(it->second).route != it->second) return false;
            takeHelm(it->second);
        } else if (name == "cruise" && !m_strategy &&
                   (value == "spark" || value == "jet" || value == "tiki" || value == "sloop" || value == "thunder")) {
            takeHelm(value == "thunder" ? CruiserMenu::thunder
                     : value == "spark"   ? CruiserMenu::spark
                     : value == "jet"   ? CruiserMenu::jet
                     : value == "sloop" ? CruiserMenu::sloop
                                        : CruiserMenu::tiki);
        } else if (name == "cruise" && !m_strategy && (value == "angler" || value == "pilot" || value == "squall")) {
            takeHelm(value == "angler"   ? CruiserMenu::angler
                     : value == "squall" ? CruiserMenu::squall
                                         : CruiserMenu::pilot);
        } else if (name == "cruise" && !m_strategy && value == "rescue") {
            takeHelm(0, 0);
        } else if (name == "cruise" && value == "fastback") {
            takeHelm(CruiserMenu::fastback);
        } else if (name == "cruise" && value == "cay172") {
            takeHelm(7);
        } else if (name == "cruise" && value == "yacht") {
            takeHelm(6);
        } else if (name == "cruise" && value == "bowrider") {
            takeHelm(5);
        } else if (name == "cruise" && (value == "saltbay" || value == "saltmarsh")) {
            takeHelm(4);
        } else if (name == "cruise" && value == "night") {
            nightCruise(false);
        } else if (name == "cruise" && (value == "town" || value == "bow")) {
            waterfront(value == "bow");
        } else if (name == "cruise" && (value == "day" || value == "morning")) {
            dayCruise(value == "morning");
        } else if (name == "cruiser" && flag) {
            setCruiser(*flag);
        } else if (name == "view" && value == "stern") {
            sternView();
        } else if (name == "view") {
            const auto it = std::ranges::find(kViewIds, value);
            if (it == kViewIds.end()) return false;
            setView(View(it - kViewIds.begin()));
        } else if (name == "follow" && flag) {
            followBoat(*flag);
        } else if (name == "sail" && flag) {
            setSail(*flag);
        } else if (name == "throttle" && number) {
            if (!capsized()) m_throttle = std::clamp(*number, -0.4f, 1.0f);
        } else if (name == "rudder" && number) {
            if (!capsized()) m_rudder = std::clamp(*number, -1.0f, 1.0f);
        } else {
            return false;
        }
        return true;
    }

    glm::vec3 probeCenter() const override {
        // Turning the pilot's head moves the camera target by metres.
        // Keep the grid centred on the airframe in both views.
        return !m_freeFlight && flying() && m_planeReady ? m_plane.centre(m_desc.level) : camera.target;
    }

    std::optional<glm::mat4> indirectFrame() const override {
        if (m_freeFlight) return std::nullopt;
        if (flying() && m_planeReady) return m_plane.frame(m_desc.level);
        if (m_helm && m_riderView && !m_car && !flying() && !m_strategy) return m_boat.transform;
        return std::nullopt;
    }

    std::string perfDetails() const override {
        auto details =
            std::format("water={} compute={} modes={} rings={} triangles={} hs={:.2f} town_batches={} culled={} "
                        "coral={} cube_faces={} depth_reused={}",
                        int(m_stats.water), int(m_stats.waterCompute), m_stats.waterModes, m_stats.waterRings,
                        m_stats.waterTriangles, m_waves.significantHeight(), m_district.size(), m_stats.culled,
                        m_colonies, m_stats.skyCubeFaces, int(m_stats.depthReused));
#if CRUISER_VISIBILITY
        details += std::format(" hidden={} skipped={} proxies={} cached={} shared={} sun_triangles={} gpu_clusters={}",
                               m_stats.occluded, m_stats.clusterTrianglesCulled, m_stats.shadowProxies,
                               m_stats.cachedShadowInstances, m_stats.sharedSurfaceVertices, m_stats.shadowTriangles,
                               m_stats.gpuClusters);
#endif
#if CRUISER_CLUSTER_LOD
#if CRUISER_PAGES
        if (m_pages) {
            const auto& st = m_pages->stats();
#if CRUISER_CLUSTER_FEEDBACK
#if CRUISER_BRANCHES
            details += std::format(" page_splits={} page_refinements={} page_source={}", st.splits, st.refinements,
                                   st.sourceBytes);
#endif
            details += std::format(" page_feedback=1 page_wanted={}", st.wanted);
#if CRUISER_GPU_PAGE_FEEDBACK
            details +=
                std::format(" page_gpu={} page_hiz={} page_read={} page_hidden={} page_cpu={} page_buffers={}",
                            m_pageGpu, m_pageZ, m_pageRead, m_pageHidden, m_pageCpu, m_stats.clusterPageFeedbackBytes);
#endif
#endif
            details +=
                std::format(" page_bytes={} page_resident={} page_pending={} page_uploads={} page_evictions={}"
                            " page_failures={} page_deferred={} page_peak={} page_house={} page_shore={} page_dense={}",
                            st.bytes, st.resident, st.pending, st.uploads, st.evictions, st.failures, st.deferred,
                            m_pages->peakBytes(), m_pages->active(CoastPages::House),
                            m_pages->active(CoastPages::Shore), m_pages->active(CoastPages::Dense));
        }
#endif
        if (!m_stress.empty()) {
            auto houseTriangles = m_scans->model(m_saltbay)->triangles();
#if CRUISER_PAGES
            if (m_pages) houseTriangles = m_pages->triangles(CoastPages::House);
#endif
            details += std::format(" stress_cells={} dense_tris={} coarse_tris={} house_tris={}", m_stress.size(),
                                   m_denseTriangles, m_coarseTriangles, houseTriangles);
        }
        if (m_clusterPilot)
            details += std::format(" lod_input={} lod_culled={} lod_drawn={} lod_proxies={} lod_draws={} "
                                   "lod_gpu_draws={} lod_gpu_input={}",
                                   m_stats.clusterLodInput, m_stats.clusterLodCulled, m_stats.clusterLodDrawn,
                                   m_stats.clusterLodProxies, m_stats.clusterLodDraws, m_stats.clusterLodGpuDraws,
                                   m_stats.clusterLodGpuInput);
        if (m_clusterPilot) {
            details += std::format(" lod_last_readback={}", m_listTriangles);
            details += [](const auto& stats) -> std::string {
                if constexpr (requires { stats.clusterLodDispatches; })
                    return std::format(" lod_dispatches={} lod_shared={} lod_reserved={} lod_budget={} lod_hiz={} "
                                       "lod_matched_input={}",
                                       stats.clusterLodDispatches, stats.clusterLodShared,
                                       stats.clusterLodReservedBytes, stats.clusterLodBudgetBytes,
                                       stats.clusterLodHiZCulled, stats.clusterLodSharedInput);
                return {};
            }(m_stats);
            details += [](const auto& stats) -> std::string {
                if constexpr (requires { stats.clusterWorkspaceBytes; })
                    return std::format(" lod_workspace={} lod_limit={} lod_limited={} lod_evicted={} lod_visibility={}",
                                       stats.clusterWorkspaceBytes, stats.clusterWorkspaceLimit,
                                       int(stats.clusterMemoryLimited), stats.clusterPageEvictions,
                                       stats.clusterVisibilityBytes);
                return {};
            }(m_stats);
            details += [](const auto& stats) -> std::string {
                if constexpr (requires { stats.clusterCutReused; })
                    return std::format(
                        " lod_resident={} lod_upload={} lod_cached={} lod_bypass={} lod_sample={} lod_saved_bp={}",
                        stats.clusterResidentBytes, stats.clusterGeometryUploadBytes, int(stats.clusterCutReused),
                        int(stats.clusterDepthBypassed), int(stats.clusterDepthSavings >= 0),
                        int(std::max(0.f, stats.clusterDepthSavings) * 10000.f + .5f));
                return {};
            }(m_stats);
            details += [](const auto& stats) -> std::string {
                if constexpr (requires { stats.clusterDepthReused; })
                    return std::format(
                        " lod_lists={} lod_commands={} lod_levels={} lod_zdraws={} lod_temporal={} lod_history={}",
                        stats.clusterLodLists, stats.clusterLodCommands, stats.clusterDepthLevels,
                        stats.clusterDepthDraws, int(stats.clusterDepthTemporal), int(stats.clusterDepthReused));
                if constexpr (requires { stats.clusterLodLists; })
                    return std::format(" lod_lists={} lod_commands={} lod_levels={} lod_zdraws={}",
                                       stats.clusterLodLists, stats.clusterLodCommands, stats.clusterDepthLevels,
                                       stats.clusterDepthDraws);
                return {};
            }(m_stats);
        }
#endif
        details += std::format(" shadow_size={} water_steps={} trees_reduced={} trees_mid={} trees_total={}",
                               settings.shadowMapSize, m_stats.waterReflectionSteps, m_reducedTrees, m_middleTrees,
                               m_trees.size());
        return details;
    }

    void shutdown(Context& c) override {
        endFreeFlight();
        if (m_scene) m_signal.clear(*m_scene);
        closeOperation();
        closeHarbour();
        leaveCraft();
        stopAudio(c.app.audio());
        m_fleet.clear();
        m_tenders.clear();
        m_launchGear = {};
        m_launchTilt = {};
        m_launchGate = {};
        m_lanyard = {};
        m_sportTrim.place(-TwinDrive::trimIn);
        m_launchCooling = {};
        m_yardLaunches.clear();
        m_balconies.clear();
        m_locker = {};
        m_sportHelm = {};
        m_express = {};
        m_sportRig = {};
        m_roof = {};
        m_sternDrives = {};
        m_cruiserLenses = {};
        m_washLens = {};
        m_district.clear();
        m_eelgrass = {};
        m_reefRocks.clear();
        m_corals = {};
        m_bowSprays = {};
        m_buoys.clear();
        m_markLamps.clear();
        m_lamps.clear();
#if CRUISER_CLUSTER_LOD
        clearStressGrid();
        if (m_denseRock) m_scene->removeMesh(m_denseRock);
        if (m_coarseRock) m_scene->removeMesh(m_coarseRock);
        m_denseRock = m_coarseRock = {};
        for (const auto& site : m_rockSites) m_scene->removeInstance(m_bed[site.slot]);
        m_rockSites.clear();
        m_rockStream.reset();
#if CRUISER_PAGES
        m_pages.reset();
#endif
#endif
        m_bed.clear();
        m_channel.clear();
        if (openSea()) {
            if (m_strategy) m_strategy->pilots = {};
            m_berths = {};
            static_cast<VesselMotion&>(*this) = {};
        }
        m_shelves.clear();
        m_depths.clear();
        m_foamMesh = {};
        m_idleWater = {};
        m_anchorWater = {};
        m_trails = {};
        m_foamPool.clear();
        m_foamVisible = 0;
        m_homeKeys = {};
        m_strandStands.clear();
        m_standPatches.clear();
        m_strandLevels = {};
        m_flotsam.clear();
        m_surveyCamera = false;
        m_sectors.clear();
        m_horizon.clear();
        m_fadingIsland = {};
        m_detailedCays = 0;
        m_buoyancy.clear();
        leaveDrive();
        m_road = {};
        m_world.reset();
        m_bayBodies.reset();
        m_surf = {};
        m_yard = {};
        m_docks = {};
        m_wharves.clear(), m_quays.clear();
        m_soundWalls.clear();
        m_yardSport.clear();
        m_ships = {};
        m_planeStruck = false;
        m_palmWind.clear();
        m_canopyMotion = {};
        m_groves.clear();
        m_hardwoods.clear();
        m_trees.clear();
#if CRUISER_TREE_STREAM
        m_treePlacements.clear();
        m_treeStream.reset();
#endif
        m_anglerWrap = {};
        m_swimSheet = {};
        m_teakRelief = {};
        m_cruiserMaps = {};
        m_liveries = {};
        m_registrations = {};
        m_gelcoat = {};
        m_console = {};
        m_pilotTach = {};
        m_pilotMaps = {};
        m_pilotKit = {};
        m_pilotUpper = {};
        m_pilotChart = {};
        m_pilotSole = {};
        m_pilotBelting = {};
        m_pilotUpholstery = {};
        m_pilotBoarding = {};
        m_pilotDash = {};
        m_pilotPlotter = {};
        m_wheelhouse = {};
        m_bridge = {};
        m_anglerBridge = {};
        m_launchPlotter = {};
        m_squallPanel = {};
        m_squallFaces = {};
        m_outboardArt = {};
        m_rivaroArt = {};
        m_embossing = {};
        m_loungeMaps = {};
        m_braid = {};
        m_groveMaps.clear();
        m_islandGroves = {};
        m_garden.clear();
        m_maps.clear();
        m_poleMaps = {};
        m_plasterMaps = {};
        m_rockMaps = {};
        m_pavingMaps = {};
        m_baySward.reset();
        m_bayStands.reset();
        m_bayWoods.reset();
        m_summits = {};
        m_bay.reset();
        m_bayPatterns = {};
        m_bayPictures = {};
        m_lee = {};
        m_survey.reset();
        m_drone.reset();
        m_gulls.reset();
        m_stand.reset();
        m_scans.reset();
        m_manager.reset();
        m_vapour = {};
        m_scene.reset();
    }

private:
#if CRUISER_SIM_LOD
    bool m_simulationLod = false;
    SimulationView m_simView;
    glm::vec3 m_shadowRay{};
    int m_heldWind = 0, m_heldFloaters = 0, m_skippedMist = 0;

    // Include the mirror image and the sun shadow down to the lower shore.
    bool affectsView(glm::vec3 center, float radius) const {
        const float reach = std::max(0.f, center.y + radius - m_desc.level + 3.f);
        if (m_simView.relevant(center, radius, m_shadowRay * reach)) return true;
        center.y = 2.f * m_desc.level - center.y;
        return m_simView.relevant(center, radius + 3.f);
    }

    bool sampleMoored(Floater& f) {
        if (!m_simulationLod || m_freeze) return true;
        const glm::vec3 center(f.position.x, m_desc.level + 1.f, f.position.y);
        const bool active = affectsView(center, 2.f * f.halfLength + 4.f);
        if (f.sample.due(sectionTime, active, 6.0)) return true;
        ++m_heldFloaters;
        return false;
    }

    void updateSimulationView(Context& c) {
        const float aspect = float(c.app.pixelWidth()) / float(std::max(1u, c.app.pixelHeight()));
        m_simView = m_simulationLod ? SimulationView(camera.view(), camera.fovFor(aspect), aspect, 0.18f, 18.f)
                                    : SimulationView{};
        m_heldWind = m_heldFloaters = m_skippedMist = 0;
    }

#endif
    static glm::mat4 pivot(glm::mat4 model, glm::vec3 at, float angle, glm::vec3 axis) {
        return glm::translate(glm::rotate(glm::translate(model, at), angle, axis), -at);
    }

    // Each handset feels the acceleration at its own mount, even when changing views.
    template <class Cord>
    struct Handset {
        BoatModule cable;
        Cord lead;
        std::optional<glm::vec3> velocity;
        double when = 0;

        void swing(const quench::BoatDynamics::Motion& body, glm::vec3 mount, double time) {
            if (cable.lod != 0) return;
            const auto axes = glm::mat3_cast(body.rotation);
            const auto arm = mount + Cord::home[Cord::joints / 2] - glm::vec3(0, kHullCentre, 0);
            const auto pace = body.velocity + glm::cross(body.angular, axes * arm);
            const auto gain = (pace - velocity.value_or(pace)) / kTick;
            velocity = pace;
            lead.step(glm::transpose(axes) * (glm::vec3(0, -Cord::gravity, 0) - gain), kTick);
            when = time;
        }

        void pose(Scene& scene, const glm::mat4& model, int cut, bool moving, double time) {
            const bool changed = cable.lod != cut;
            cable.poseCut(scene, model, cut);
            if (cut != 0) {
                lead.place();
                velocity.reset();
                if (cut >= 0 && changed) cable.bend(scene, lead.pose(), true);
            } else {
                if (!moving || !velocity || time - when > .1) {
                    velocity.reset();
                    const auto down = glm::transpose(glm::mat3(model)) * glm::vec3(0, -Cord::gravity, 0);
                    lead.step(down, float(std::clamp(time - when, 0., .1)));
                }
                cable.bend(scene, lead.pose(), changed);
            }
            when = time;
        }
    };

    struct PilotGear {
        BoatModule shell, panels;
        std::array<Handset<PilotCord>, 2> radios;
        static constexpr glm::vec3 mounts[] = {HarbourBoat::pilotStation, HarbourBoat::pilotBridge};
        std::array<BoatModule, std::size(pilotPanes)> panes;
        std::array<BoatModule, std::size(pilotWipers)> wipers;
        std::array<BoatModule, std::size(pilotClosures)> closures;

        // The first one is the player's. Her sisters take the paint that no sea runs over.
        void instanceHouse(Scene& scene, const PilotGear& first, MaterialId player, MaterialId sister) {
            shell.instanceOf(scene, first.shell, player, sister);
            panels.instanceOf(scene, first.panels);
            for (auto& radio : radios) radio.cable.instanceOf(scene, first.radios[0].cable);
            for (std::size_t k = 0; k < wipers.size(); ++k) wipers[k].instanceOf(scene, first.wipers[k]);
            for (std::size_t k = 0; k < closures.size(); ++k) closures[k].instanceOf(scene, first.closures[k]);
            for (std::size_t k = 0; k < panes.size(); ++k) panes[k].instanceOf(scene, first.panes[k]);
        }
        // swept: the way of the wipers, 0 parked.
        void poseHouse(Scene& scene, const glm::mat4& hull, int cut, bool moving, double time, float swept = 0.f) {
            shell.poseCut(scene, hull, cut);
            for (std::size_t k = 0; k < radios.size(); ++k)
                radios[k].pose(scene, glm::translate(hull, mounts[k]), cut, moving, time);
            panels.poseCut(scene, hull, cut);
            for (std::size_t k = 0; k < ScreenWipers::pilot.size(); ++k) {
                const auto unit = ScreenWipers::pose(ScreenWipers::pilot[k], swept);
                wipers[3 * k].poseCut(scene, hull * unit.arm, cut);
                wipers[3 * k + 1].poseCut(scene, hull * unit.link, cut);
                wipers[3 * k + 2].poseCut(scene, hull * unit.blade, cut);
            }
            for (auto& part : closures) part.poseCut(scene, hull, cut);
            for (auto& pane : panes) pane.poseCut(scene, hull, cut);
        }

        BoatModule deck;
        std::array<BoatModule, PilotDrive::count> prop, rudder;
        std::array<float, PilotDrive::count> phase{};
        float helm = 0.f;

        void pose(Scene& scene, const glm::mat4& hull, float range) {
            // Waterline space, not the solver's centre of mass. Keep all four
            // moving parts on precisely the same cut as the bearings.
            const auto axis = PilotDrive::axis();
            deck.pose(scene, hull, range);
            for (unsigned i = 0; i < PilotDrive::count; ++i) {
                const auto angle = -PilotDrive::side(i) * phase[i];
                prop[i].poseCut(scene, pivot(hull, PilotDrive::hub(i), angle, axis), deck.lod);
                rudder[i].poseCut(scene, pivot(hull, PilotDrive::stock(i), helm, {0, 1, 0}), deck.lod);
            }
        }
    };

    struct AnglerGear {
        BoatModule hull, windscreen, station, wash;
        Handset<AnglerCord> handset;

        void pose(Scene& scene, const glm::mat4& model, int level, glm::vec4 identity, glm::vec4 glass,
                  MaterialId graphics, MaterialId radio, int state) {
            hull.poseCut(scene, model, level);
            wash.poseCut(scene, model * berth::anglerMount(), level);
            windscreen.poseCut(scene, model, level);
            station.poseCut(scene, model, level);
            if (level < 0) return;
            for (auto part : hull.cuts[level]) scene.setInstanceColor(part.instance, glm::vec4(1), identity);
            for (auto part : wash.cuts[level]) scene.setInstanceColor(part.instance, glm::vec4(1), identity);
            for (auto part : windscreen.cuts[level]) scene.setInstanceColor(part.instance, glm::vec4(1), glass);
            for (auto part : station.cuts[level])
                if (part.surface == graphics || part.surface == radio)
                    scene.setInstanceColor(part.instance, glm::vec4(1), glm::vec4(glm::vec3(model[3]), state));
        }
    };

    struct Anchorage {
        Floater boat;
        HarbourBoat::Type type;
        yacht::Ride ride{};
        std::optional<YachtGear> shafts;
        // Keep all three outboards, their rotors, the sleeves, the tilt gear, the deck and the wiper at the same authored level.
        static constexpr std::size_t harness = 2 * FleetBoat::outboards.size(), gear = harness + 1, deck = gear + 1, wiper = deck + 1;
        std::array<std::array<ModelInstanceId, wiper + 3>, 4> drives{}; // Last the arm, the link and the blade.
        int rotorLod = -1;
        float lastDriveAngle = 0.f, lastTilt = 0.f;
        std::optional<PilotGear> pilot;
        std::optional<AnglerGear> angler;
        std::optional<Whips> aerials; // Angler and Pilot
        std::optional<FleetLights> berthLights;
        std::vector<WorkHelm> stations;
        std::optional<HelmStation> helm;
        int route = -1;
        glm::vec2 original{};
        float originalYaw = 0;
        int registration = 0;
        float rise = 0; // load waterline above mean sea level on a stand or in slings
        bool indoor = false;
        bool detailed = false;
        boatlamps::Switches lamps;
        LightId lamp{}, secondLamp{}, stern{}, terrace{}, spa{}, salon{}, bar{};
        std::array<LightId, HarbourBoat::washCount> wash{};
    };
    TwinDrive m_sternDrives;
    std::vector<Anchorage> m_fleet;
    MaterialDesc m_yachtPaint{}, m_planks{}, m_upperTeak{};
    MaterialId m_teakFinish{}, m_upperFinish{};
    MaterialId m_yachtFinish{}, m_anglerFinish{}, m_playerAngler{}, m_pilotFinish{}, m_playerPilot{};
    MaterialId m_pilotGlass{}, m_pilotDeflector{}, m_pilotFender{};
    MaterialId m_pilotHatch{};
    struct PilotTrim {
        BoatModule::Finish cabin, bridge;
    };
    PilotTrim m_pilotVinyl{}, m_pilotCovers{}, m_pilotHarness{};
    BoatModule::Finish m_pilotDrySteel{}, m_pilotDryRubber{};
    MaterialId m_pilotBelt{};
    MaterialId m_pilotPanel{};
    MaterialId m_pilotCordage{};
    std::array<BoatModule::Finish, pilotfinish::finishes.size()> m_pilotKit{};
    std::array<MaterialDesc, pilotfinish::upper.size()> m_pilotUpper{};
    MaterialDesc anglerPaint(bool player = false) const {
        auto paint = m_yachtPaint;
        const auto& wrap = m_liveries[int(ShowModel::Angler)];
        paint.textures[2] = player && wrap ? wrap->texture() : m_anglerWrap->texture();
        paint.params[1].z = -1.f;
        if (player) paint.params[0].y = boatwater::Seas::single(m_anglerSeas); // the light of the waves has params[3]
        boatwater::reach(paint, boatwater::angler);
        paint.name = "Angler / Cove";
        return paint;
    }
    // The seas over the one at hand, for the finishes that the harbour's shader draws (boatwater::Seas::apart).
    glm::vec2 m_anglerSeas{};
    MaterialDesc m_anglerGlazing{};
    MaterialId m_playerGlazing{};
    void wetAngler(glm::vec2 seas) {
        if (seas == m_anglerSeas) return;
        m_anglerSeas = seas;
        m_scene->setMaterial(m_playerAngler, anglerPaint(true));
        m_anglerGlazing.params[3] = glm::vec4(seas, 0, 0);
        m_scene->setMaterial(m_playerGlazing, m_anglerGlazing);
    }
    glm::vec2 m_pilotSeas{};
    void wetPilot(glm::vec2 seas) {
        if (seas == m_pilotSeas) return;
        m_pilotSeas = seas;
        m_scene->setMaterial(m_playerPilot, pilotPaint(true));
    }
    // The finishes of the Sport Cruiser that the player has. That of her decks has one number left (BridgeDisplay::deck).
    std::vector<std::pair<MaterialId, MaterialDesc>> m_sportFinishes;
    glm::vec2 m_sportSeas{};
    void wetSport(glm::vec2 seas) {
        if (seas == m_sportSeas) return;
        m_sportSeas = seas;
        for (auto& [id, desc] : m_sportFinishes) {
            // The light of the waves has params[3] of the paint.
            (id == m_landingTeak ? desc.params[1] : desc.params[0]).y = boatwater::Seas::single(seas);
            m_scene->setMaterial(id, desc);
        }
        m_planks.params[1].y = boatwater::Seas::single(seas);
        m_scene->setMaterial(m_teakFinish, m_planks);
    }
    MaterialDesc pilotPaint(bool player = false) const {
        auto paint = m_yachtPaint;
        paint.params[1].z = -2.f;
        if (player) paint.params[0].w = boatwater::Seas::single(m_pilotSeas); // the livery has the first three
        boatwater::reach(paint, boatwater::pilot);
        paint.name = "Pilot / Paint";
        applyLivery(paint, ShowModel::Pilot);
        return paint;
    }
    BridgeDisplay m_bridge, m_express, m_anglerBridge, m_launchPlotter, m_pilotPlotter, m_squallPanel;
    assets::AssetRef<TextureAsset> m_squallFaces; // the sheet of the Squall's displays and dials
    SurfaceId m_panelSurface{}, m_airframeSurface{};

    // Bowrider's wheel already loads these two sheets in both Free cruise and Strategy.
    bool dressBridge(BridgeDisplay& display) {
        if (!m_loungeMaps[3].ready()) return false;
        display.sheet(*m_scene, m_loungeMaps[3]->texture());
        if (m_loungeMaps[4].ready()) display.emboss(*m_scene, m_loungeMaps[4]->texture());
        return true;
    }

    Result<void> buildFleet(Scene& scene, SurfaceId surface, SurfaceId bridge, SurfaceId inlay, SurfaceId hull,
                            TextureId skyline) {
        const auto numbers = m_strategy ? m_registrations->texture() : m_console->texture();
        // The shader gives the coat to gelcoat and window bands only: the mesh carries every finish of a yacht.
        m_yachtPaint = gloss::lacquer(
            {.surface = surface,
             .roughness = 0.32f,
             .doubleSided = true,
             .textures = {m_gelcoat->texture(), numbers, m_cruiserMaps[0]->texture()},
             .params = {glm::vec4(0), glm::vec4(-6, m_strategy ? 0.f : 1.f, 0, 0), boatwater::reach(boatwater::yacht)},
             .name = "harbour boats"});
        const auto paint = scene.addMaterial(m_yachtPaint);
        m_yachtFinish = scene.addMaterial(m_yachtPaint);
        m_yachtLens = scene.addMaterial({.surface = m_yachtPaint.surface,
                                         .roughness = .18f,
                                         .metallic = .18f,
                                         .params = {glm::vec4(0), glm::vec4(boatlamps::lensCode, boatlamps::lensGlow, 0, 0)},
                                         .name = "yacht running lights"});
        // The side lamps of Gale 38 stand on the ends of the wheelhouse eaves.
        m_pilotLens = scene.addMaterial({.surface = m_yachtPaint.surface,
                                         .roughness = .14f,
                                         .params = {glm::vec4(0), glm::vec4(boatlamps::lensCode, boatlamps::lensGlow, 1.298f, 0)},
                                         .name = "Gale 38 lamps"});
        if (!m_strategy) {
            m_anglerFinish = scene.addMaterial(anglerPaint());
            m_playerAngler = scene.addMaterial(anglerPaint(true));
            m_pilotFinish = scene.addMaterial(pilotPaint());
            m_playerPilot = scene.addMaterial(pilotPaint(true));
            // Angler uses the VHF part of the same sheet, including in the smaller archipelago build.
            m_pilotPlotter.buildPanel(scene, bridge, "Gale 38 instruments and VHF", BridgeDisplay::pilotPage);
            if (m_pilotTach) m_pilotPlotter.panel.textures[2] = m_pilotTach->texture();
            m_pilotPlotter.sheet(scene, m_pilotChart->texture());
            m_anglerBridge.buildPanel(scene, bridge, "Angler displays");
        }
        m_upperTeak = m_yachtPaint;
        m_upperTeak.name = "flybridge teak";
        m_upperFinish = scene.addMaterial(m_upperTeak);
        const auto laminate =
            gloss::glass({.surface = surface,
                          .baseColor = {1, 1, 1, 0.32f},
                          .roughness = 0.075f,
                          .metallic = 0.23f,
                          .blend = BlendMode::AlphaBlend,
                          .doubleSided = true,
                          .textures = {TextureId{}, TextureId{}, TextureId{}, skyline},
                          .params = {glm::vec4(0), glm::vec4(-7, 0, 0, 0), boatwater::reach(boatwater::yacht)},
                          .name = "marine glazing"});
        const auto glazing = scene.addMaterial(laminate);
        if (!m_strategy) {
            m_anglerGlazing = laminate;
            m_anglerGlazing.name = "Angler glazing";
            boatwater::reach(m_anglerGlazing, boatwater::angler);
            m_playerGlazing = scene.addMaterial(m_anglerGlazing);
        }
        // The helms of the Angler and the Sport Cruiser share the yacht's finishes.
        if (m_isles) m_bridge.build(scene, bridge, inlay);
        for (auto kind : {HarbourBoat::Pilot, HarbourBoat::Angler, HarbourBoat::Yacht}) {
            if (m_strategy && kind != HarbourBoat::Yacht) continue;
            if (m_isles && kind != HarbourBoat::Angler &&
                !(kind == HarbourBoat::Pilot && home(CruiserMenu::pilot).route == CruiserMenu::pilot)) continue;
            const HarbourBoat model(kind);
            MeshId part{}, panes{};
            if (kind == HarbourBoat::Yacht) {
                const auto body = addMesh(scene, model.mesh);
                if (!body) return Error{body.error()};
                part = *body;
                const auto windows = addMesh(scene, model.panes);
                if (!windows) return Error{windows.error()};
                panes = *windows;
            }
            MeshId trim{};
            if (!model.trim.indices.empty()) {
                const auto detail = addMesh(scene, model.trim);
                if (!detail) return Error{detail.error()};
                trim = *detail;
            }
            MeshId sole{};
            if (kind == HarbourBoat::Yacht) {
                const auto boards = addMesh(scene, model.sole);
                if (!boards) return Error{boards.error()};
                sole = *boards;
                m_bridge.build(scene, bridge, inlay);
            }
            const auto anchor = [&](glm::vec2 at, float yaw, int registration, int route = -1) {
                // Keep the installed yard boats. Do not populate the open-water anchorages on a solo start.
                if (solo() && !(m_isles && route < 0) && route != CruiserMenu::pilot && route != CruiserMenu::angler)
                    return;
                Anchorage a{.boat = {.position = at,
                                     .yaw = glm::radians(yaw),
                                     .halfLength = model.half * 0.79f,
                                     .halfWidth = model.beam * 0.73f},
                            .type = kind,
                            .route = route, .original = at, .originalYaw = glm::radians(yaw),
                            .registration = registration};
                if (part)
                    a.boat.instance = scene.addInstance(
                        {.mesh = part, .material = m_yachtFinish});
                if (panes)
                    a.boat.fittings[0] = scene.addInstance({.mesh = panes, .material = glazing, .castsShadows = false});
                for (auto centre : model.helmStations) {
                    auto& station = a.stations.emplace_back();
                    station.centre = centre;
                }
                a.lamp = scene.addLight({.intensity = 0.f});
                if (kind == HarbourBoat::Angler) {
                    a.aerials.emplace(Whips::angler);
                    for (int level = 0; level < 4; ++level) {
                        const auto leg = m_scans->loadModel(std::format("vessels/angler-drive-lod{}.qmodel", level), 1.f);
                        const auto rotor =
                            m_scans->loadModel(std::format("vessels/angler-prop-lod{}.qmodel", level), 1.f);
                        const auto centre = m_scans->loadModel(std::format("vessels/angler-centre-lod{}.qmodel", level), 1.f);
                        const auto deck = m_scans->loadModel(std::format("vessels/angler-deck-lod{}.qmodel", level), 1.f);
                        const auto boot =
                            m_scans->loadModel(std::format("vessels/angler-harness-lod{}.qmodel", level), 1.f);
                        const auto gear = m_scans->loadModel(std::format("vessels/angler-tilt-lod{}.qmodel", level), 1.f);
                        a.drives[level][Anchorage::harness] = m_scans->addModel(boot, glm::mat4(1), false);
                        a.drives[level][Anchorage::gear] = m_scans->addModel(gear, glm::mat4(1), false);
                        a.drives[level][Anchorage::deck] = m_scans->addModel(deck, glm::mat4(1), false);
                        for (std::size_t i = 0; const auto part : {"arm", "link", "blade"})
                            a.drives[level][Anchorage::wiper + i++] = m_scans->addModel(
                                m_scans->loadModel(std::format("vessels/angler-wiper-{}-lod{}.qmodel", part, level), 1.f),
                                glm::mat4(1), false);
                        for (size_t i = 0; i < FleetBoat::outboards.size(); ++i) {
                            const auto unit = FleetBoat::outboards[i] == 0.f ? centre : leg;
                            a.drives[level][2 * i] = m_scans->addModel(unit, glm::mat4(1), false);
                            a.drives[level][2 * i + 1] = m_scans->addModel(rotor, glm::mat4(1), false);
                        }
                    }
                }
                if (kind == HarbourBoat::Yacht) {
                    a.boat.fittings[1] = scene.addInstance({.mesh = trim, .material = paint, .visible = false});
                    a.boat.fittings[2] = scene.addInstance({.mesh = sole, .material = m_upperFinish});
                    for (auto& id : a.wash) id = scene.addLight({.intensity = 0.f});
                    a.bar = scene.addLight({.intensity = 0.f});
                    a.stern = scene.addLight({.intensity = 0.f});
                    a.secondLamp = scene.addLight({.intensity = 0.f});
                    a.terrace = scene.addLight({.intensity = 0.f});
                    a.spa = scene.addLight({.intensity = 0.f});
                    a.salon = scene.addLight({.intensity = 0.f});
                }
                m_fleet.push_back(a);
            };
            if (kind == HarbourBoat::Pilot && m_isles) {
                const auto& b = home(CruiserMenu::pilot);
                anchor(b.at, b.yaw, 867, b.route);
            } else if (kind == HarbourBoat::Pilot) {
                anchor({-86, -224}, -28, 867, CruiserMenu::pilot);
                anchor({218, -293}, 71, 868);
                anchor({-318, -445}, 124, 869);
            } else if (m_isles) {
                const auto& b = home(CruiserMenu::angler);
                anchor(b.at, b.yaw, 875, b.route);
                for (const auto& boat : m_yard.boats) {
                    if (boat.sport) continue;
                    anchor(boat.at, glm::degrees(boat.yaw), boat.registration);
                    m_fleet.back().rise = boat.rise;
                    m_fleet.back().indoor = boat.indoor;
                    if (boat.rise == 0) {
                        auto& lights = m_fleet.back().berthLights.emplace();
                        if (auto result = lights.load(scene, FleetBoat::Angler); !result) return result;
                    }
                }
            } else if (kind == HarbourBoat::Angler) {
                anchor({52, -188}, 134, 875, CruiserMenu::angler);
                anchor({-167, -321}, -51, 876);
                anchor({307, -594}, 13, 877);
            } else {
                anchor(kYachtBerth, kYachtYaw, 878, 6);
                if (!m_strategy) anchor({-388, -1635}, 58, 879);
            }
        }
        const Anchorage* primary = nullptr;
        const AnglerGear* firstAngler = nullptr;
        const PilotGear* firstPilot = nullptr;
        std::array<const WorkHelm*, 3> firstStation{};
        // One finish pads both consoles of Gale 38. The lower one lies under the roof, rain falls on the upper one
        // (Coat::rainOnly). So do the wheel and the levers of the flybridge.
        const auto dash = !m_pilotDash ? MaterialId{} : wetFinish(scene, hull,
            {.roughness = .52f, .doubleSided = true, .textures = {TextureId{}, TextureId{}, m_pilotDash->texture()},
             .name = "Pilot / Console"}, boatwater::pilot, "Pilot / Bridge trim");
        WorkHelm::Open flybridge;
        if (m_pilotDash) {
            flybridge.chrome = wetFinish(scene, hull, m_bridge.stainless, boatwater::pilot);
            flybridge.satin = wetFinish(scene, hull, m_bridge.moulding, boatwater::pilot);
            m_bridge.rainedHalf = boatwater::pilot.half;
            m_bridge.rained = flybridge.grip = scene.addMaterial(m_bridge.openGrip());
            m_wetFinishes.add(flybridge.grip);
        }
        const BoatModule::Finish matt{"Pilot / Console", dash};

        for (auto& a : m_fleet) {
            // The Angler and lower/upper Pilot installations share the same
            // bridge finishes. Instance each bank across its sister ships.
            for (std::size_t i = 0; i < a.stations.size(); ++i) {
                auto& station = a.stations[i];
                const bool angler = a.type == HarbourBoat::Angler;
                auto& first = firstStation[angler ? 2 : i];
                if (first) {
                    station.instanceOf(scene, *first);
                    continue;
                }
                const auto name = angler ? "angler" : i ? "pilot-boat-upper" : "pilot-boat";
                const auto origin = angler ? FleetBoat::anglerBody : glm::vec3(0, -1.30f, 0);
                if (auto r = station.load(scene, name, origin, m_bridge, glazing,
                                          !angler && i ? flybridge : WorkHelm::Open{}); !r) return r;
                if (!angler) {
                    if (i) {
                        station.dials[0].instanceOf(scene, a.stations[0].dials[0]);
                    } else {
                        const auto pin = HarbourBoat::pilotStation + HarbourBoat::gauge(0);
                        const auto hand = m_pilotPlotter.material;
                        if (auto r = station.dials[0].load(scene, "pilot-boat-pointer", origin - pin,
                                {{"Pilot / Pointer", hand, false, .25f}, matt, {"Helm / Stainless", m_bridge.chrome}}); !r)
                            return r;
                    }
                    station.dials[1].instanceOf(scene, station.dials[0]);
                }
                first = &station;
            }
            if (a.type == HarbourBoat::Pilot) {
                a.aerials.emplace(Whips::pilot);
                auto& gear = a.pilot.emplace();
                if (firstPilot) {
                    gear.instanceHouse(scene, *firstPilot, m_playerPilot, m_pilotFinish);
                    gear.deck.instanceOf(scene, firstPilot->deck, m_playerPilot, m_pilotFinish);
                    for (unsigned i = 0; i < PilotDrive::count; ++i) {
                        gear.prop[i].instanceOf(scene, firstPilot->prop[i]);
                        gear.rudder[i].instanceOf(scene, firstPilot->rudder[i]);
                    }
                } else {
                    constexpr glm::vec3 origin{0, -1.30f, 0};
                    const BoatModule::Finish steel{"Cruiser / Stainless", m_pilotSteel};
                    // Protected trim stays dry. The outdoor gelcoat and transom still take spray.
                    const auto lining = scene.addMaterial(
                        {.roughness = .36f, .doubleSided = true, .name = "Pilot / satin cabin lining", .wetness = 0.f, .snow = 0.f});
                    const auto sole = scene.addMaterial({.roughness = .445f, .doubleSided = true,
                        .textures = {m_pilotSole[0]->texture(), TextureId{}, m_pilotSole[1]->texture()},
                        .name = "Pilot / Cabin sole", .wetness = 0.f, .snow = 0.f});
                    const auto joinery = scene.addMaterial({.roughness = .49f, .doubleSided = true,
                        .textures = {m_cruiserMaps[0]->texture(), TextureId{}, m_teakRelief[0]->texture()},
                        .name = "Pilot / oiled timber", .wetness = 0.f, .snow = 0.f});
                    const BoatModule::Finish enamel{"Cruiser / Enamel", m_pilotCoat};
                    const BoatModule::Finish rubber{"Pilot / Fender", m_pilotFender};
                    const BoatModule::Finish brass{"Helm / Binnacle", m_bridge.satin};
                    const BoatModule::Finish chrome{"Helm / Stainless", m_bridge.chrome};
                    const BoatModule::Finish trim{"Pilot / Lining", lining};
                    if (auto r = gear.shell.load(scene, "pilot-boat", origin,
                            {steel, enamel, trim, {"Pilot / Belting", m_pilotBelt}, {"Cruiser / Cordage", m_pilotCordage},
                             {"Pilot / Boarding deck", m_pilotPanel},
                             m_pilotKit[pilotfinish::DeckGrip],
                             {"Cruiser / Work paint", m_playerPilot, true, .016f},
                             {"Cruiser / Topsides", m_playerPilot, true, 0.f}}); !r) return r;
                    if (auto r = gear.deck.load(scene, "pilot-boat-deck", origin,
                            {steel, enamel, rubber, brass, chrome, trim, {"Cruiser / Teak", joinery},
                             {"Cruiser / Cordage", m_pilotCordage},
                             m_pilotKit[pilotfinish::DeckGrip],
                             {"Pilot / Cabin sole", sole},
                             m_pilotKit[pilotfinish::Lettering], m_pilotKit[pilotfinish::Landing],
                             m_pilotKit[pilotfinish::Coaming], m_pilotKit[pilotfinish::Waterway],
                             m_pilotKit[pilotfinish::Canister],
                             m_pilotKit[pilotfinish::Buoy], m_pilotKit[pilotfinish::Reflector],
                             m_pilotKit[pilotfinish::Brushed], m_pilotKit[pilotfinish::Cradle],
                             m_pilotKit[pilotfinish::Lashing], m_pilotKit[pilotfinish::PackingStrap],
                             {"Cruiser / Lens", m_pilotLens, false},
                             m_pilotDrySteel, m_pilotDryRubber, m_pilotVinyl.cabin, m_pilotVinyl.bridge,
                             m_pilotCovers.cabin, m_pilotCovers.bridge,
                             m_pilotHarness.cabin, m_pilotHarness.bridge}); !r) return r;
                    const auto crystal = scene.addMaterial({.baseColor = {1,1,1,.07f}, .roughness = .095f,
                        .blend = BlendMode::AlphaBlend, .name = "Pilot / Dial glass", .wetness = 0.f, .snow = 0.f});
                    const auto chart = m_pilotPlotter.material;
                    if (auto r = gear.panels.load(scene, "pilot-boat-panels", origin,
                            {brass, chrome, trim, matt, {"Helm / Graphics", m_bridge.wheel, false},
                             {"Pilot / Dial glass", crystal, false}, {"Pilot / Fascia", chart, false, 0.f},
                             {"Pilot / Screen", chart, false, 1.f}, {"Pilot / Radio", chart, false, 1.f}}); !r) return r;
                    if (auto r = gear.radios[0].cable.load(scene, "pilot-boat-radio-cord",
                                                          origin - HarbourBoat::pilotStation, {matt}); !r) return r;
                    gear.radios[1].cable.instanceOf(scene, gear.radios[0].cable);
                    for (std::size_t k = 0; k < gear.wipers.size(); ++k)
                        if (auto r = gear.wipers[k].load(scene, pilotWipers[k], origin, {steel, enamel}); !r) return r;
                    for (std::size_t k = 0; k < gear.closures.size(); ++k)
                        if (auto r = gear.closures[k].load(scene, pilotClosures[k], origin,
                                {steel, enamel, trim, rubber, m_pilotDrySteel, m_pilotDryRubber,
                                 {"Pilot / Cabin sole", sole}}); !r) return r;
                    for (std::size_t k = 0; k < gear.panes.size(); ++k) {
                        const std::string_view label = pilotPanes[k];
                        const auto glass = label == "pilot-boat-deflector" ? m_pilotDeflector :
                                           label == "pilot-boat-fore-hatch" ? m_pilotHatch : m_pilotGlass;
                        if (auto r = gear.panes[k].load(scene, pilotPanes[k], origin,
                                {{"Cruiser / Glazing", glass, false}}); !r) return r;
                    }
                    for (unsigned i = 0; i < PilotDrive::count; ++i) {
                        const auto prop = i ? "pilot-boat-prop-stbd" : "pilot-boat-prop";
                        const auto rudder = i ? "pilot-boat-rudder-stbd" : "pilot-boat-rudder";
                        if (auto r = gear.prop[i].load(scene, prop, origin, {steel}); !r) return r;
                        if (auto r = gear.rudder[i].load(scene, rudder, origin, {steel}); !r) return r;
                    }
                    firstPilot = &gear;
                }
                continue;
            }
            if (a.type == HarbourBoat::Angler) {
                auto& gear = a.angler.emplace();
                if (firstAngler) {
                    // The selectable hull comes first. Keep the yard in its factory colours.
                    gear.hull.instanceOf(scene, firstAngler->hull, m_playerAngler, m_anglerFinish);
                    gear.wash.instanceOf(scene, firstAngler->wash);
                    gear.windscreen.instanceOf(scene, firstAngler->windscreen, m_playerGlazing, glazing);
                    gear.station.instanceOf(scene, firstAngler->station);
                    gear.handset.cable.instanceOf(scene, firstAngler->handset.cable);
                } else {
                    constexpr auto origin = FleetBoat::anglerBody;
                    if (auto r = gear.hull.load(
                            scene, "angler-hull", origin,
                            {{"Angler / Cove", m_playerAngler}, {"Cruiser / Lens", paint, false, .6875f}});
                        !r)
                        return r;
                    if (auto r = gear.wash.load(scene, "sport-cruiser-wash", glm::vec3(0),
                                                {{"Cruiser / Lens", paint, false, .6875f},
                                                 {"Cruiser / Stainless", m_bridge.chrome},
                                                 {"Cruiser / Fittings", m_bridge.satin, false}});
                        !r)
                        return r;
                    if (auto r = gear.windscreen.load(scene, "angler", origin, {{"Cruiser / Glazing", m_playerGlazing, false}});
                        !r)
                        return r;
                    if (auto r = gear.station.load(scene, "angler-station", origin,
                                                   {{"Helm / Graphics", m_anglerBridge.material, false},
                                                    {"Pilot / Radio", m_pilotPlotter.material, false, 1.f},
                                                    {"Helm / Stainless", m_bridge.chrome},
                                                    {"Helm / Lacquer", m_bridge.lacquer},
                                                    {"Helm / Binnacle", m_bridge.satin}});
                        !r)
                        return r;
                    if (auto r = gear.handset.cable.load(scene, "angler-radio-cord", origin,
                                                         {{"Helm / Binnacle", m_bridge.satin}}); !r) return r;
                    firstAngler = &gear;
                }
            }
            if (a.type != HarbourBoat::Yacht) continue;
            auto& shafts = a.shafts.emplace();
            auto& helm = a.helm.emplace();
            if (primary) {
                shafts.instanceOf(scene, *primary->shafts);
                helm.instanceOf(scene, *primary->helm);
            } else {
                const auto rails = wetFinish(scene, hull, m_bridge.stainless, boatwater::yacht, "yacht rails");
                const auto housing = wetFinish(scene, hull, {.roughness = .394f, .metallic = .42f,
                                                             .name = "yacht lamp housings"}, boatwater::yacht);
                if (auto r = shafts.load(scene, m_yachtFinish, rails, m_yachtLens, housing); !r) return r;
                if (auto r = helm.load(scene, false, m_bridge); !r) return r;
                primary = &a;
            }
        }
        return {};
    }

    // Occupied stations survey the same seabed as the hull and plot live
    // moorings. The idle sister yacht shares the finish but has no power.
    bool powerBridge(BridgeDisplay& display, const VesselMotion& ship, bool occupied, float distance) {
        const bool angler = &display == &m_anglerBridge;
        if (occupied && !angler) display.loadProbes(*m_scans);
        if (!m_strategy && !angler && (occupied || distance < 10.f) && !m_wheelhouse)
            m_wheelhouse = m_scans->loadTexture("materials/marine/marine_wheelhouse.ktx2");
        if (!angler && m_wheelhouse.ready()) display.trim(*m_scene, m_wheelhouse->texture(), m_embossing->texture());
        if (!dressBridge(display)) return false;
        return occupied && plot(display, ship, angler ? 3 : 2, angler ? CruiserMenu::angler : display.express ? -1 : 6);
    }

    // The chart and the readings of a display that someone stands at. own: the route of a boat that lies in the fleet too.
    bool plot(BridgeDisplay& display, const VesselMotion& ship, std::size_t engines, int own) {
        // The batteries keep the displays on when the engines have stopped.
        if (ship.capsized() || ship.m_revs.count() != engines) return false;
        const auto at = ship.m_boat.position;
        BridgeDisplay::Contacts targets;
        for (const auto& buoy : m_buoys) targets.add(buoy.position);
        for (const auto& shipAtAnchor : m_fleet) {
            if (solo() && shipAtAnchor.route >= 0) continue;
            if (shipAtAnchor.rise > 0 || (own >= 0 && shipAtAnchor.route == own)) continue;
            if (m_harbour && shipAtAnchor.route >= 0)
                targets.add(mooringOf(shipAtAnchor.route).at);
            else
                targets.add(shipAtAnchor.boat.position);
        }
        if (m_harbour && !solo())
            for (const auto& b : m_moorings)
                if (b.route != aboard() && b.route != 6 && b.route != 7 &&
                    b.route != CruiserMenu::pilot && b.route != CruiserMenu::angler)
                    targets.add(b.at);
        for (const auto& shipAtPier : m_yardSport)
            if (shipAtPier.rise == 0) targets.add(shipAtPier.boat.position);
        m_ships.each([&](const auto& s) { targets.add({s.at, .5f * glm::vec2(s.hull->beam, s.hull->length), s.yaw}); });
        if (!display.chart(
                *m_scene, at, m_desc.level, [this](glm::vec2 p) { return bottomAt(p); }, targets, m_wharves,
                sectionTime))
            return false;
        const auto wind = windAt(glm::vec3(ship.m_boat.transform * glm::vec4(0, 10, 0, 1)));
        const float dimmer = m_night ? 1.f : glm::smoothstep(-2.f, 8.f, -m_elevation);
        display.update(*m_scene, ship.m_boat.transform, ship.m_boat.yaw, ship.m_boatSpeed,
                       m_desc.level + waterAt(at) - bottomAt(at), ship.m_rudder, ship.m_revs,
                       {wind.x, wind.z}, dimmer, radarAngle());
        return true;
    }

    // The displays of the Squall at hand. The importer puts them first in her hull, and every level of detail has a
    // material of its own. Her sisters in their berths share these materials and stay dark (boatlamps::Power).
    void runSquallDisplays() {
        auto& panel = m_squallPanel;
        if (m_craft.type != FleetBoat::Squall || m_craft.lod < 0 || !m_craft.lamps.power || !m_panelSurface) return;
        if (!panel.material) panel.buildPanel(*m_scene, m_panelSurface, "squall displays", BridgeDisplay::squallPage);
        const auto& hull = m_scans->model(m_craft.models[m_craft.lod][FleetBoat::Body]);
        if (!m_squallFaces.ready() || !hull.ready() || hull->parts().empty()) return;
        panel.material = hull->parts()[0].material;
        panel.sheet(*m_scene, m_squallFaces->texture());
        panel.aboard = {.tilt = OutboardTilt::gauge(m_craft.tilt.angle, Rib::limit) / 25.f,
                        .hours = float(timeOfDay()) / 60.f,
                        .chain = m_craft.anchor.paid()};
        panel.live = plot(panel, *this, 2, -1);
    }

    // The water at a place, as the renderer has it: clearer where the bed lies deep.
    quench::shader::QuenchWaterOptics waterMedium(glm::vec2 at) const {
        return m_desc.look.at(at, m_desc.look.clears() ? m_desc.level - bottomAt(at) : 0.f);
    }
    // Each hull picks up the colour of the water at its own position, including at a mooring.
    float hullBounce(glm::vec2 at) const {
        if (settings.water == Water::Off) return 0.f;
        const auto local = waterMedium(at);
        const glm::vec3 extinction = glm::vec3(local.scattering + local.absorption);
        return boatwater::packed(glm::vec3(local.scattering) / glm::max(extinction, glm::vec3(1e-5f)));
    }

    void floatFleet() {
        const bool night = m_lampsOn && (m_night || m_elevation < 9.f);
        const bool caustics = settings.waterCaustics && (night || (!m_night && m_elevation > 5.f)) &&
                              (settings.water == Water::High || settings.water == Water::Medium);
        const auto eye = camera.eye();
        bool slopes = false;
        bool deckShadows = false;
        m_pilotPlotter.live = false;
        m_bridge.live = false;
        m_anglerBridge.live = false;
        m_yard.hulls = 0;
        for (auto& a : m_fleet) {
            const auto& ship = m_strategy ? vessel(Vessel::Yacht) : static_cast<const VesselMotion&>(*this);
            const bool controlled =
                (m_harbour || m_craft.harbourHull()) ? a.route == aboard() : a.route == 6 && (m_strategy || isYacht());
            // Pilot and Angler are resident. Hide the entire installation when changing helms.
            if (solo() && a.route == CruiserMenu::angler && !controlled) {
                if (a.rotorLod >= 0) {
                    for (auto id : a.drives[a.rotorLod]) m_scans->setVisible(id, false);
                    a.rotorLod = -1;
                }
                for (auto part : {&a.angler->hull, &a.angler->windscreen, &a.angler->station, &a.angler->wash,
                                  &a.angler->handset.cable})
                    part->hide(*m_scene);
                for (auto& station : a.stations)
                    for (auto part : {&station.wheel, &station.lever, &station.selector, &station.compass})
                        part->hide(*m_scene);
                m_scene->setLight(a.lamp, {.intensity = 0.f});
                continue;
            }
            if (m_menu->menuFleet && a.route == CruiserMenu::pilot) {
                const bool present = controlled || !solo();
                for (auto& station : a.stations) {
                    if (!present) for (auto& dial : station.dials) dial.hide(*m_scene);
                    if (!present)
                        for (auto part : {&station.wheel, &station.lever, &station.selector, &station.compass})
                            part->hide(*m_scene);
                }
                if (!present) {
                    a.pilot->deck.hide(*m_scene);
                    for (auto& part : a.pilot->prop) part.hide(*m_scene);
                    for (auto& part : a.pilot->rudder) part.hide(*m_scene);
                    a.pilot->poseHouse(*m_scene, {}, -1, false, sectionTime);
                    m_scene->setLight(a.lamp, {.intensity = 0.f});
                    continue;
                }
            }
            if (m_harbour && !controlled && a.route >= 0) {
                const auto& b = mooringOf(a.route);
                a.boat.position = b.at;
                a.boat.yaw = glm::radians(b.yaw);
            }
            if (a.rise > 0) {
                a.boat.transform =
                    placed({a.original.x, m_desc.level + a.rise, a.original.y}, glm::vec3(1), a.originalYaw);
            } else if (controlled) {
                a.boat.transform = ship.m_boat.transform;
                if (a.boat.instance) m_scene->setTransform(a.boat.instance, ship.m_boat.transform);
                for (auto part : a.boat.fittings)
                    if (part) m_scene->setTransform(part, ship.m_boat.transform);
            } else {
#if CRUISER_SIM_LOD
                // Keep the stateful yacht ride, lamp selection and player physics on the original clock.
                if (a.type == HarbourBoat::Yacht || (m_harbour && a.route >= 0) || sampleMoored(a.boat))
#endif
                    place(a.boat, a.type == HarbourBoat::Yacht ? &a.ride : nullptr);
            }
            const auto& pose = a.boat.transform;
            if (a.type == HarbourBoat::Pilot) {
                const float range = glm::distance(camera.eye(), glm::vec3(pose[3]));
                auto& gear = *a.pilot;
                if (controlled && m_craft.type == FleetBoat::Pilot && !ship.capsized()) {
                    gear.phase = {ship.m_propPhase, ship.m_otherPhases[0]};
                    gear.helm = m_craft.control.helm * m_craft.dynamics.foils.front().helm;
                }
                const int before = gear.deck.lod;
                gear.pose(*m_scene, pose, range);
                if (before != gear.deck.lod || gear.deck.lod < 2) {
                    bendAerials(*a.aerials, pose, controlled);
                    gear.deck.bend(*m_scene, a.aerials->pose(), before != gear.deck.lod || cameraCut);
                }
                const bool mine = controlled && m_craft.type == FleetBoat::Pilot;
                if (mine) m_craft.wipers.shown = m_craft.wipers.phase;
                // Left on their way, the blades run on to their park at the mooring.
                const float swept = mine                                             ? m_craft.wipers.share()
                                    : m_harbour && a.route == CruiserMenu::pilot ? parked(a.route).model.wipers.share()
                                                                                  : 0.f;
                gear.poseHouse(*m_scene, pose, gear.deck.lod, controlled && m_sail, sectionTime, swept);
                const auto* seas = mine && takesSeas() ? &m_seas : nullptr;
                if (a.route == CruiserMenu::pilot) wetPilot(seas ? seas->apart(sectionTime) : glm::vec2(0));
                m_wetFinishes.pour(*m_scene, gear.shell, coatOf(a.route), seas, sectionTime);
                for (const auto& part : gear.wipers) m_wetFinishes.pour(*m_scene, part, coatOf(a.route), seas, sectionTime);
                for (const auto& part : gear.closures) m_wetFinishes.pour(*m_scene, part, coatOf(a.route), seas, sectionTime);
                for (std::size_t k = 0; k < gear.panes.size(); ++k) {
                    // The three windows ahead, four to a side and the glass of the flybridge (BoatGlass::pilot).
                    const bool live = mine && m_liveGlass && (k < 11 || std::string_view(pilotPanes[k]) == "pilot-boat-deflector");
                    // The windows that look aft lie in the lee.
                    const bool meets = live || k < 11 || std::string_view(pilotPanes[k]) == "pilot-boat-fore-hatch";
                    m_wetFinishes.pour(*m_scene, gear.panes[k], coatOf(a.route), meets ? seas : nullptr, sectionTime, live);
                }
                m_wetFinishes.pour(*m_scene, gear.deck, coatOf(a.route), seas, sectionTime);
                for (const auto& part : gear.prop) m_wetFinishes.pour(*m_scene, part, coatOf(a.route));
                for (const auto& part : gear.rudder) m_wetFinishes.pour(*m_scene, part, coatOf(a.route));
                m_wetFinishes.pour(*m_scene, gear.panels, coatOf(a.route).rainOnly());
                for (const auto& radio : gear.radios)
                    m_wetFinishes.pour(*m_scene, radio.cable, coatOf(a.route).rainOnly());
                if (range < 10.f && !m_wheelhouse)
                    m_wheelhouse = m_scans->loadTexture("materials/marine/marine_wheelhouse.ktx2");
                if (m_wheelhouse.ready()) m_bridge.trim(*m_scene, m_wheelhouse->texture(), m_embossing->texture());
            }
            const auto world = [&](glm::vec3 p) { return glm::vec3(pose * glm::vec4(p, 1)); };
            const bool big = a.type == HarbourBoat::Yacht;
            if (!big) {
                const bool live = controlled && m_craft.harbourHull() && !ship.capsized();
                bool powered = false;
                if (a.pilot) {
                    powered = live && m_pilotChart.ready() && m_pilotTach.ready() &&
                                         plot(m_pilotPlotter, ship, PilotDrive::count, CruiserMenu::pilot);
                    m_pilotPlotter.live |= powered;
                    // Both displays share one survey. Moored sisters share the mesh but have no power bit.
                    a.pilot->panels.set(*m_scene, m_pilotPlotter.material, glm::vec4(0, 0, 0, powered ? 5.f : 1.f));
                }
                for (auto& station : a.stations) {
                    const float distance = glm::distance(eye, world(station.centre));
                    dressBridge(m_bridge);
                    station.pose(*m_scene, pose, distance, ship.m_rudder, ship.m_throttle, live, night,
                                 m_bridge.material);
                    if (!a.pilot) continue;
                    for (const auto* part : {&station.wheel, &station.lever})
                        m_wetFinishes.pour(*m_scene, *part, coatOf(a.route));
                    for (int k : {0, 1}) {
                        station.dials[k].set(*m_scene, m_pilotPlotter.material, glm::vec4(0, 0, 0, powered ? 5.f : 1.f));
                        const auto angle = HarbourBoat::tachAngle(live ? ship.m_revs.crank[k] : 0.f);
                        const auto pin = station.centre + HarbourBoat::gauge(k);
                        station.dials[k].poseCut(*m_scene, glm::rotate(glm::translate(pose, pin), angle, {0, 0, 1}),
                                                 a.pilot->deck.lod);
                    }
                }
            }
            if (big) {
                const float range = glm::distance(eye, world({0, TwinDrive::yachtHub.y, TwinDrive::yachtHub.z}));
                a.shafts->pose(*m_scene, pose, range, controlled ? ship.m_rudder : 0.f,
                               controlled ? ship.m_propPhase : 0.f);
            }
            if (caustics && glm::distance(eye, world(glm::vec3(0))) < 105.f) slopes = true;
            // The final channel selects lamp light, daylight caustics or diffuse bounce alone.
            const bool dark = a.rise > 0 || (a.route == CruiserMenu::pilot && m_rescue && m_rescue->blackout());
            const float lightMode = dark ? -1.f : night ? 1.f : (caustics ? 0.f : -1.f);
            // The five fractional bits carry the registration offset for
            // the hull, including negative light modes.
            const auto& coat = coatOf(a.route);
            const float sea = hullBounce({pose[3].x, pose[3].z});
            // Under way her side lamps burn, at her berth the white one alone.
            a.lamps.update(big ? boatlamps::Rig::Yacht : boatlamps::Rig::Motor,
                           {.lit = night && !dark && !(controlled && ship.capsized()),
                            .manned = controlled && !madeFast()});
            const float lampMode =
                lightMode > 0.f ? boatlamps::harbour(a.lamps, boatlamps::turn(a.boat.transform)) : lightMode;
            const float pool = boatPool(pose[3]);
            if (a.type != HarbourBoat::Yacht && !controlled && m_harbour && a.route >= CruiserMenu::jet) {
                auto& dock = parked(a.route);
                dock.model.lod = 0;
                dock.lights.update(*m_scene, dock.model, a.boat.transform, a.lamps, eye, pool);
            }
            const glm::vec4 identity = coat.custom(sea, lampMode + (a.registration - 860) / 32.f);
            const glm::vec4 plain = coat.custom(sea, lampMode);
            if (a.type == HarbourBoat::Angler) {
                const bool live = controlled && m_craft.type == FleetBoat::Angler;
                const float angle = live ? m_craft.control.helm * m_craft.dynamics.drives.front().helm : 0.f;
                // At her mooring she keeps her engines as they were left.
                const float tilt = live                                          ? m_craft.tilt.angle
                                   : m_harbour && a.route == CruiserMenu::angler ? parked(a.route).model.tilt.angle
                                                                                 : 0.f;
                const float range = glm::distance(eye, world(FleetBoat::anglerHub(0)));
                const bool resident = m_survey && a.route < 0;
                const bool show =
                    !resident ||
                    (a.indoor ? m_yard.interior() : bay::Yard::hullVisible(false, eye, pose[3], a.rotorLod >= 0));
                if (!show && a.rotorLod >= 0) {
                    for (auto id : a.drives[a.rotorLod]) m_scans->setVisible(id, false);
                    a.rotorLod = -1;
                }
                const bool changed = show && FleetBoat::selectLevel(*m_scans, a.drives, range, a.rotorLod);
                if (resident && a.rotorLod >= 0) ++m_yard.hulls;
                const float helmRange = glm::distance(eye, world(a.stations.front().centre));
                const bool powered = powerBridge(m_anglerBridge, ship, live, helmRange);
                m_anglerBridge.live |= powered;
                const int state = WorkHelm::gear(live ? ship.m_throttle : 0.f) + 1 + (powered ? 4 : 0) + (night ? 8 : 0);
                glm::vec4 glass = coat.custom(sea, controlled && m_riderView ? -1.f : 0.f);
                if (live && m_craft.liveGlass) glass.z = -1.f - glass.z; // WetGlass.h draws the water on it
                if (a.route == CruiserMenu::angler) wetAngler(live ? m_seas.apart(sectionTime) : glm::vec2(0));
                a.angler->pose(*m_scene, pose, a.rotorLod, identity, glass, m_anglerBridge.material,
                               m_pilotPlotter.material, state);
                a.angler->handset.pose(*m_scene, pose, a.rotorLod, live && m_sail, sectionTime);
                if (a.berthLights) a.berthLights->update(*m_scene, a.rotorLod, pose, a.lamps, eye, pool);
                if (a.rotorLod >= 0) {
                    const auto& level = a.drives[a.rotorLod];
                    const auto body = glm::translate(pose, FleetBoat::anglerBody);
                    for (const auto id : {level[Anchorage::deck], level[Anchorage::harness], level[Anchorage::gear]}) {
                        m_scans->setTransform(id, body, changed || cameraCut);
                        if (changed) m_scans->setVisible(id, true);
                    }
                    const auto water = live ? m_seas.over(coat.custom(), sectionTime) : coat.custom();
                    for (const auto id : level) m_scans->setInstanceColor(id, glm::vec4(1), water);
                    const bool cut = changed || cameraCut;
                    if (live) m_craft.wipers.shown = m_craft.wipers.phase;
                    // Left on its way, the blade runs on to its park at the mooring.
                    const float swept = live ? m_craft.wipers.share()
                                        : m_harbour && a.route == CruiserMenu::angler ? parked(a.route).model.wipers.share()
                                                                                      : 0.f;
                    const auto wiper = ScreenWipers::pose(ScreenWipers::angler[0], swept);
                    for (std::size_t i = 0; const auto& part : {wiper.arm, wiper.link, wiper.blade}) {
                        const auto id = level[Anchorage::wiper + i++];
                        m_scans->setTransform(id, glm::translate(pose * part, FleetBoat::anglerBody), cut);
                        if (changed) m_scans->setVisible(id, true);
                    }
                    if (cut || a.lastDriveAngle != angle || a.lastTilt != tilt)
                        m_scans->setJointPalette(level[Anchorage::harness], 0, FleetBoat::riggingPose(angle, tilt), cut);
                    if (cut || a.lastTilt != tilt)
                        m_scans->setJointPalette(level[Anchorage::gear], 0, FleetBoat::gearPose(tilt), cut);
                    a.lastDriveAngle = angle;
                    a.lastTilt = tilt;
                    if (cut || a.rotorLod < 2) {
                        bendAerials(*a.aerials, pose, live);
                        m_scans->setJointPalette(level[Anchorage::deck], 0, a.aerials->pose(cockpit::anglerOrigin), cut);
                    }
                }
                for (size_t i = 0; a.rotorLod >= 0 && i < FleetBoat::outboards.size(); ++i) {
                    const float x = FleetBoat::outboards[i];
                    const auto motor = a.drives[a.rotorLod][2 * i];
                    const auto rotor = a.drives[a.rotorLod][2 * i + 1];
                    const auto swivel = pose * FleetBoat::outboardPose(x, angle, tilt);
                    const float phase = (live ? (i ? ship.m_otherPhases[i - 1] : ship.m_propPhase) : 0.f) + .71f * float(i);
                    m_scans->setTransform(motor, glm::translate(swivel, FleetBoat::anglerOrigin(x)), changed || cameraCut);
                    m_scans->setTransform(rotor, FleetBoat::anglerRotor(swivel, x, phase), changed || cameraCut);
                    if (changed) {
                        m_scans->setVisible(motor, true);
                        m_scans->setVisible(rotor, true);
                    }
                }
            }
            if (a.pilot && a.pilot->deck.lod >= 0) {
                for (auto part : {&a.pilot->shell, &a.pilot->deck})
                    for (auto cut : part->cuts[a.pilot->deck.lod])
                        if (cut.surface == m_pilotFinish || cut.surface == m_playerPilot)
                            m_scene->setInstanceColor(cut.instance, glm::vec4(1), identity);
                // Her lenses share the system of the other boats. The crew switches the searchlights, also by day.
                auto lamps = a.lamps;
                if (controlled && m_craft.type == FleetBoat::Pilot) lamps.on |= m_craft.lamps.on & boatlamps::Search;
                a.pilot->deck.set(*m_scene, m_pilotLens,
                                  boatlamps::custom(coat.custom(), lamps, boatlamps::turn(a.boat.transform)));
            }
            if (a.boat.instance) m_scene->setInstanceColor(a.boat.instance, glm::vec4(1), identity);
            const bool inside = controlled && !m_strategy && m_riderView && big;
            if (a.boat.fittings[0])
                m_scene->setInstanceColor(a.boat.fittings[0], glm::vec4(1),
                                          coat.custom(sea, inside         ? -1.f
                                                           : night && big ? 1.f
                                                                          : 0.f));
            if (!big) {
                const float sos = m_rescue && a.route == CruiserMenu::pilot ? m_rescue->flash() : 0.f;
                auto lamp = berth::deckLamp(a.type, night && !dark ? pool : 0.f, sos);
                lamp.position = world(lamp.position);
                if (lamp.type == LightType::Spot) lamp.direction = glm::mat3(pose) * lamp.direction;
                m_scene->setLight(a.lamp, lamp);
            } else {
                // Only the chart sleeps in the exterior view.
                const bool occupied = controlled && !m_strategy && m_riderView && !ship.capsized();
                const auto distance = glm::distance(eye, world({0, 6.12f, -3.32f}));
                const bool powered = powerBridge(m_bridge, ship, occupied, distance);
                m_bridge.live |= powered;
                a.helm->pose(*m_scene, pose, distance, controlled ? ship.m_rudder : 0.f,
                             controlled ? ship.m_throttle : 0.f, powered, night, 0.f,
                             controlled && radioOn(Vessel::Yacht, ship));
                m_scene->setInstanceColor(a.boat.fittings[2], glm::vec4(1), plain);
                const float aftDistance = glm::distance(eye, world({0, 4, 12}));
                // Separate thresholds avoid toggling on a swell at the boundary.
                const bool nearTrim = aftDistance < (a.detailed ? 64.f : 54.f);
                if (nearTrim != a.detailed) {
                    m_scene->setVisible(a.boat.fittings[1], nearTrim);
                    a.detailed = nearTrim;
                }
                auto& rails = a.shafts->rails;
                if (aftDistance < 165.f) {
                    rails.pose(*m_scene, pose, aftDistance * 1.65f);
                    for (const auto& cut : rails.cuts[rails.lod])
                        if (cut.surface == m_yachtFinish) m_scene->setInstanceColor(cut.instance, glm::vec4(1), plain);
                } else {
                    rails.hide(*m_scene);
                }
                // The housings of her masthead light and sternlight cut the sectors. The anchor light is on the painted mast.
                auto& lamps = a.shafts->lamps;
                lamps.pose(*m_scene, pose, glm::distance(eye, world({0, 8.5f, 10.3f})) * 1.65f);
                boatlamps::Switches running;
                running.on = a.lamps.burns(boatlamps::MastAhead) ? boatlamps::Mast : 0;
                lamps.set(*m_scene, m_yachtLens,
                          boatlamps::custom(glm::vec4(0), running, boatlamps::turn(a.boat.transform)));
                m_wetFinishes.pour(*m_scene, rails, coatOf(a.route));
                m_wetFinishes.pour(*m_scene, lamps, coatOf(a.route));
                auto& steps = a.shafts->steps;
                steps.pose(*m_scene, pose, aftDistance * 1.65f);
                for (const auto& cut : steps.cuts[steps.lod])
                    m_scene->setInstanceColor(cut.instance, glm::vec4(1), plain);
                auto& frame = a.shafts->terrace;
                frame.pose(*m_scene, pose, aftDistance * 2.8f);
                for (const auto& cut : frame.cuts[frame.lod])
                    m_scene->setInstanceColor(cut.instance, glm::vec4(1), plain);
                auto& weave = a.shafts->weave;
                if (nearTrim) {
                    weave.pose(*m_scene, pose, aftDistance * 2.8f);
                    for (const auto& cut : weave.cuts[weave.lod])
                        m_scene->setInstanceColor(cut.instance, glm::vec4(1), plain);
                    m_scene->setInstanceColor(a.boat.fittings[1], glm::vec4(1), plain);
                } else
                    weave.hide(*m_scene);
                // Each cone fits one shadow map. Keep distant boats out of the caster lists.
                const bool close = night && aftDistance < 58.f;
                deckShadows |= close;
                const auto downlight = [&](LightId id, glm::vec3 at, float intensity, float range, glm::vec3 axis) {
                    m_scene->setLight(id, {.type = LightType::Spot,
                                           .color = {1, 0.637f, 0.35f},
                                           .intensity = night ? intensity : 0.f,
                                           .position = world(at),
                                           .direction = glm::normalize(glm::mat3(pose) * axis),
                                           .range = range,
                                           .innerAngle = 0.68f,
                                           .outerAngle = 1.022f,
                                           .castsShadows = close && id != a.salon && id != a.bar});
                };
                // The two middle fittings light the table, leaving the headliner in shade.
                for (float side : {-1.f, 1.f})
                    downlight(side < 0 ? a.lamp : a.secondLamp, HarbourBoat::downlight(side) - glm::vec3(0, 0.045f, 0),
                              11.f, 4.8f, {-side * 0.28f, -1, 0.12f});
                downlight(a.terrace, {0, 7.27f, 6.83f}, 23.f, 9.2f, {0, -0.30f, 1.f});
                downlight(a.stern, HarbourBoat::sternLamp() - glm::vec3(0, 0, 0.04f), 3.7f, 4.35f, {0, -0.36f, -1});
                downlight(a.bar, {1.487f, 7.303f, 6.21f}, 1.66f, 2.4f, {0.08f, -1, 0.55f});
                downlight(a.salon, {0, 3.91f, 9.16f}, 5.2f, 3.4f, {0, -1, 0});
                m_scene->setLight(a.spa, {.type = LightType::Point,
                                          .color = {0.37f, 0.91f, 1.f},
                                          .intensity = night ? 1.65f : 0.f,
                                          .position = world({0, 5.6f, -6.86f}),
                                          .range = 2.7f,
                                          .castsShadows = false});
                const float wash =
                    a.lamps.burns(boatlamps::Underwater)
                        ? 1.f - glm::smoothstep(145.f, 210.f, glm::distance(eye, world({0, 0, 0})))
                        : 0.f;
                for (int j = 0; j < HarbourBoat::washCount; ++j) {
                    const auto& lamp = HarbourBoat::underwaterLamps()[j];
                    m_scene->setLight(a.wash[j], {.type = LightType::Spot,
                                                  .color = {0.24f, 1.f, 0.735f},
                                                  .intensity = wash * (lamp.stern ? 68.f : 117.f),
                                                  .position = world(lamp.position + lamp.direction * 0.16f),
                                                  .direction = glm::normalize(glm::mat3(pose) * lamp.direction),
                                                  .range = lamp.stern ? 8.9f : 10.4f,
                                                  .innerAngle = 0.99f,
                                                  .outerAngle = 1.56f,
                                                  .castsShadows = false,
                                                  .sourceRadius = 0.69f});
                }
            }
        }
        m_bridge.backlight(*m_scene, m_boat.transform);
        // Each focused source at the yard occupies one layer. The low
        // profile gives the most important light a map, including outdoors.
        int shadowPools = 0;
        if (m_survey) {
            shadowPools = m_yard.site().shadowPools;
            for (const auto& place : m_docks.all()) shadowPools += place.site().shadowPools;
            shadowPools = std::min(shadowPools, 4);
        }
        const bool atYard = shadowPools > 0;
        settings.localShadowMapsOnly = deckShadows || atYard;
        settings.localLightShadows = deckShadows ? 4 : atYard ? shadowPools : 0;
        // The streaks of the port stand in the water, which asks for no shadow of them. For those on wet ground the engine would trace rays
        // over the whole frame. Beside the lamps of the old yard it does so for theirs.
        settings.lampImageShadows = m_yard.site().pools > 0 || std::ranges::none_of(m_docks.all(), [](const auto& place) { return place.site().streaks > 0; });
        settings.localShadowMapSize = atYard                          ? (settings.water == Water::High     ? 2048u
                                                                         : settings.water == Water::Medium ? 1024u
                                                                                                           : 512u)
                                      : settings.water == Water::High ? 512u
                                                                      : 256u;
        if (m_bridge.deck(m_upperTeak, m_boat.transform)) m_scene->setMaterial(m_upperFinish, m_upperTeak);
        if (slopes != m_yachtPaint.waterLight) {
            m_yachtPaint.waterLight = slopes;
            if (!m_strategy) {
                m_scene->setMaterial(m_anglerFinish, anglerPaint());
                m_scene->setMaterial(m_playerAngler, anglerPaint(true));
                m_scene->setMaterial(m_pilotFinish, pilotPaint());
                m_scene->setMaterial(m_playerPilot, pilotPaint(true));
                for (auto slot : pilotfinish::upper)
                    if (const auto id = m_pilotKit[slot].material) {
                        auto& desc = m_pilotUpper[slot];
                        applyLivery(desc, ShowModel::Pilot);
                        m_scene->setMaterial(id, desc);
                    }
            }
            m_scene->setMaterial(m_yachtFinish, m_yachtPaint);
        }
    }

    MaterialId m_pilotCoat{}, m_pilotSteel{}, m_launchDials{}, m_launchStereo{}, m_launchPointers{}, m_launchLenses{};
    struct LaunchGear {
        BoatModule hull, wheel, gate, lanyard, mount, tilt, hose, drive, prop;

        // What moves on her. A parked boat has her engine down, her windscreen closed and her controls at rest.
        struct Controls {
            float helm = 0, tilt = 0, phase = 0, gate = 0;
            Bowrider::Readings dials;
            const Lanyard& lanyard;
        };

        auto members() { return std::array{&hull, &wheel, &gate, &lanyard, &mount, &tilt, &hose, &drive, &prop}; }

        void instanceOf(Scene& scene, const LaunchGear& original) {
            const std::array from{&original.hull, &original.wheel, &original.gate,
                                  &original.lanyard, &original.mount, &original.tilt,
                                  &original.hose, &original.drive, &original.prop};
            const auto to = members();
            for (std::size_t i = 0; i < to.size(); ++i) to[i]->instanceOf(scene, *from[i]);
        }

        void hide(Scene& scene) {
            for (auto* member : members()) member->hide(scene);
        }

        // All members switch together, including on parked launches. Returns the frame of the engine.
        glm::mat4 pose(Scene& scene, const glm::mat4& at, float distance, const Controls* controls = nullptr) {
            const int before = hull.lod;
            hull.pose(scene, at, distance);
            const int level = hull.lod;
            for (auto* member : {&gate, &lanyard, &mount, &tilt, &hose}) member->poseCut(scene, at, level);
            if (!controls) {
                for (auto* member : {&wheel, &drive, &prop}) member->poseCut(scene, at, level);
                return at;
            }
            const bool changed = level != before;
            const auto& c = *controls;
            const auto engine = Bowrider::leg(c.tilt, c.helm);
            const auto leg = at * engine;
            wheel.poseCut(scene, at * Bowrider::wheel(c.helm), level);
            drive.poseCut(scene, leg, level);
            prop.poseCut(scene, pivot(leg, Bowrider::shaft, c.phase, Bowrider::aft), level);
            hull.bend(scene, Bowrider::controls(c.dials), changed);
            gate.bend(scene, ScreenGate::pose(ScreenGate::bowrider, c.gate), changed);
            lanyard.bend(scene, c.lanyard.pose(Lanyard::bowrider), changed);
            tilt.bend(scene, OutboardTilt::gear(OutboardTilt::rivaro, c.tilt), changed);
            static const OutboardTilt::Sleeve sleeve(OutboardTilt::rivaro);
            hose.bend(scene, sleeve.pose(c.tilt, Bowrider::lock * c.helm * OutboardTilt::steering(c.tilt)), changed);
            return leg;
        }
    };
    LaunchGear m_launchGear;
    struct YardLaunch {
        glm::mat4 transform;
        LaunchGear gear;
    };
    std::vector<YardLaunch> m_yardLaunches;
    OutboardTilt m_sportTrim; // stroke from the lower stop, signed angle at the shaft
    OutboardTilt m_launchTilt; // there is one Bowrider to drive in every mode
    ScreenGate m_launchGate;
    ScreenWipers m_sportWipers;
    Lanyard m_lanyard; // of her stop switch
    std::optional<glm::vec3> m_lanyardPace; // of the switch a tick ago
    std::optional<Whips> m_aerials;         // of the boat under way
    const Whips::Pair* m_aerialsOf = nullptr;
    double m_lanyardTime = 0;
    OutboardCooling m_launchCooling;
    static constexpr float yachtPropSpeed = 32.f, cruiserPropSpeed = 114.f, outboardPropSpeed = 131.f;
    float pilotShaftRpm(unsigned i) const {
        return m_craft.dynamics.drives[i].rpm * PilotDrive::shaftRated * m_revs.ratio(i);
    }
    float pilotShaftRate(unsigned i) const { return pilotShaftRpm(i) * glm::two_pi<float>() / 60.f; }
    float propSpeed() const {
        return isYacht() ? yachtPropSpeed : m_cruiser ? cruiserPropSpeed : outboardPropSpeed;
    } // rad/s at full throttle
    // A positive helm sends the shaft aft and to starboard. Forward thrust
    // then pushes the stern to port and turns the bow to starboard.
    float outboardAngle() const {
        return Bowrider::lock * m_rudder * OutboardTilt::steering(m_launchTilt.angle);
    }
    float m_shaftOffset = 0;
    void hideCruiserModules() {
        m_sportRig.hide(*m_scene);
        m_locker.hide(*m_scene);
        m_sportHelm.hide(*m_scene);
        m_express.live = false;
        m_express.backlight(*m_scene, m_boat.transform);
        if (m_express.deck(m_planks, m_boat.transform)) m_scene->setMaterial(m_teakFinish, m_planks);
    }

    struct YardSport {
        Floater boat;
        float rise = 0;
        bool indoor = false;
        Cruiser hull;
        TwinDrive drives;
        HelmStation helm;
        BoatModule locker;
        MaterialId lid{};
        boatlamps::Switches lamps;
    };
    std::vector<YardSport> m_yardSport;
    MaterialId m_calmLanding{};

    Result<void> buildYardFleet(Scene& scene, SurfaceId surface) {
        if (m_yard.boats.empty()) return {};
        const std::array sides{scene.addMaterial(navigationLens(0, false)),
                               scene.addMaterial(navigationLens(1, false))};
        const auto unlit = scene.addMaterial(washLens(false));
        std::vector<BoatModule::Swap> calm; // the enamel comes first
        for (const auto& [id, desc] : m_sportFinishes) {
            calm.push_back({id, id == m_lidPaint ? id : scene.addMaterial(desc)});
            if (desc.name == "bonded cabin glass") m_wetFinishes.add(calm.back().second);
            if (id == m_landingTeak) m_calmLanding = calm.back().second;
        }
        auto planks = m_planks;
        calm.push_back({m_teakFinish, scene.addMaterial(planks)});
        for (const auto& b : m_yard.boats) {
            if (!b.sport) continue;
            auto& ship = m_yardSport.emplace_back();
            ship.boat = {.position = b.at, .yaw = b.yaw, .halfLength = 4.5f, .halfWidth = 1.34f, .ride = .02f};
            ship.rise = b.rise;
            ship.indoor = b.indoor;
            ship.helm.instanceOf(scene, m_sportHelm);
            ship.drives.instanceOf(scene, m_sternDrives);
            calm.front().second = scene.addMaterial(cruiserEnamel(surface, b.registration));
            ship.lid = calm.front().second;
            ship.locker.instanceOf(scene, m_locker, calm);
            if (auto r = ship.hull.instanceOf(scene, m_sportRig, calm, m_cruiserLenses, sides, m_washLens, unlit);
                !r)
                return r;
        }
        return {};
    }

    // The player's boats at the small berths of the port.
    void portLines() {
        const auto eye = camera.eye();
        if (m_harbour)
            for (const auto& berth : m_madeFast) {
                auto* dock = berth ? m_docks.haven(berth->at) : nullptr;
                if (!dock || !dock->near({eye.x, eye.z}, 150.f)) continue;
                auto pose = m_boat.transform;
                if (berth->route != aboard()) {
                    Floater f;
                    f.position = berth->at;
                    f.yaw = glm::radians(berth->yaw);
                    f.halfLength = berth->half.y;
                    f.halfWidth = berth->half.x;
                    place(f);
                    pose = f.transform;
                }
                dock->tie(yardHull(berth->route), pose, {berth->at, berth->yaw}, m_desc.level);
            }
        const auto [model, pivot] = m_yard.rope();
        for (auto& dock : m_docks.all()) dock.rig(*m_scans, {model, pivot}, eye);
    }

    void yardLines() {
        portLines();
        // Every fairlead is within 110 m of the quay origin and no
        // warp can resolve beyond 120 m. Release any outstanding cuts.
        if (glm::distance(camera.eye(), glm::vec3(bay::Yard::quay.x, m_desc.level, bay::Yard::quay.y)) > 240.f) {
            m_yard.rig(*m_scans, camera.eye());
            return;
        }
        for (const auto& a : m_fleet)
            if (a.route < 0 && a.type == HarbourBoat::Angler && a.rise == 0)
                m_yard.tie(bay::Yard::Hull::Angler, a.boat.transform, a.original, m_desc.level);
        for (const auto& ship : m_yardSport)
            if (ship.rise == 0)
                m_yard.tie(bay::Yard::Hull::Sport, ship.boat.transform, ship.boat.position, m_desc.level);
        if (m_harbour) {
            for (const auto& berth : m_madeFast) {
                if (!berth || m_docks.haven(berth->at)) continue;
                if (berth->route == aboard()) {
                    m_yard.tie(yardHull(berth->route), m_boat.transform, berth->at, m_desc.level);
                } else {
                    Floater f;
                    f.position = berth->at;
                    f.yaw = glm::radians(berth->yaw);
                    f.halfLength = berth->half.y;
                    f.halfWidth = berth->half.x;
                    place(f);
                    m_yard.tie(yardHull(berth->route), f.transform, berth->at, m_desc.level);
                }
            }
        }
        m_yard.rig(*m_scans, camera.eye());
    }

    void floatYardFleet() {
        for (auto& ship : m_yardSport) {
            auto& boat = ship.boat;
            if (ship.rise > 0)
                boat.transform =
                    placed({boat.position.x, m_desc.level + ship.rise, boat.position.y}, glm::vec3(1), boat.yaw);
            else
#if CRUISER_SIM_LOD
                if (sampleMoored(boat))
#endif
                place(boat);
            const auto pose = boat.transform;
            const auto eye = camera.eye();
            const auto range = glm::distance(eye, glm::vec3(pose[3]));
            const bool lit = m_lampsOn && ship.rise == 0;
            ship.lamps.update(boatlamps::Rig::Motor, {.lit = lit, .motor = false});
            ship.drives.update(*m_scene, pose, eye, true, 0, glm::vec2(0), 0);
            if (range > (ship.helm.station.lod >= 0 ? 250.f : 225.f))
                ship.helm.hide(*m_scene);
            else
                ship.helm.pose(*m_scene, pose, range, 0, 0, false, lit, true);
            if (ship.indoor ? !m_yard.interior()
                            : !bay::Yard::hullVisible(true, eye, pose[3], ship.hull.shell.lod >= 0)) {
                if (ship.hull.shell.lod >= 0) {
                    ship.hull.hide(*m_scene);
                    ship.locker.hide(*m_scene);
                }
                ship.hull.glares.shine(*m_scene, pose, eye, boatlamps::cruiserWhite(ship.lamps));
                continue;
            }
            ++m_yard.hulls;
            if (ship.hull.rig.lod < 2) bendAerials(ship.hull.aerials, pose, false);
            ship.hull.pose(*m_scene, pose, RoofPanel{}.pose(), eye, 0, false, lit, ship.lamps);
            ship.locker.pose(*m_scene, pose, range);
            const auto sea = m_ashore.custom(hullBounce(boat.position), ship.rise > 0 ? -10.f : pose[3].y);
            ship.hull.spray(*m_scene, m_wetFinishes, m_ashore, sea);
            m_wetFinishes.pour(*m_scene, ship.locker, m_ashore);
            ship.locker.set(*m_scene, ship.lid, sea);
            ship.locker.set(*m_scene, m_calmLanding, sea);
        }
    }

    void poseCruiser(const VesselMotion& ship) {
        const auto model = ship.m_boat.transform;
        const auto eye = camera.eye();
        m_locker.pose(*m_scene, model, glm::distance(eye, glm::vec3(model * glm::vec4(0, 1, 6.42f, 1))));
        const bool inside = m_riderView && !m_craft && m_cruiser && !m_strategy;
        const auto distance = glm::distance(eye, glm::vec3(model * glm::vec4(.65f, 1.65f, -.34f, 1)));
        m_express.live = powerBridge(m_express, ship, inside, distance);
        m_express.roof = m_roof.shut();
        m_sportHelm.pose(*m_scene, model, distance, ship.m_rudder, ship.m_throttle, m_express.live, m_sportLit,
                         m_roof.shut(), radioOn(Vessel::Cruiser, ship));
        m_express.backlight(*m_scene, model);
        if (m_express.deck(m_planks, model)) m_scene->setMaterial(m_teakFinish, m_planks);
        bendAerials(m_sportRig.aerials, model, &ship == this && !m_strategy);
        m_sportWipers.shown = m_sportWipers.phase;
        m_sportRig.liveGlass = m_liveGlass && hasSternDrives();
        m_sportRig.pose(*m_scene, model, m_roof.pose(), eye, radarAngle(), inside, m_sportLit, m_sportLamps,
                        m_sportWipers.share());
    }

    // Nobody sees the lanyard swing from further away than the finest level reaches. There it hangs as built.
    bool lanyardInSight() {
        if (m_launchGear.lanyard.lod == 0) return true;
        m_lanyard = {};
        m_lanyardPace.reset();
        return false;
    }
    // The whip aerials of the boat under way bend in the ticks of her physics.
    void swingAerials(const quench::BoatDynamics::Motion& body) {
        const auto* pair = m_craft.type == FleetBoat::Squall             ? &Whips::squall
                           : m_craft.type == FleetBoat::Pilot            ? &Whips::pilot
                           : m_craft.type == FleetBoat::Angler           ? &Whips::angler
                           : !m_craft && m_model == Vessel::Cruiser      ? &Whips::sport
                                                                         : nullptr;
        if (pair != m_aerialsOf) {
            m_aerials.reset();
            if (pair) m_aerials.emplace(*pair);
            m_aerialsOf = pair;
        }
        if (!pair) return;
        const glm::vec3 shift(0, -kHullCentre, pair == &Whips::squall ? -Rib::aft : 0.f);
        const auto axes = glm::mat3_cast(body.rotation);
        m_aerials->step(body.velocity, body.angular, axes, shift, windAt(body.position + axes * glm::vec3(0, 3, 0)), kTick);
        m_aerials->when = sectionTime;
    }
    // Those of a hull on show: as her physics left them, or in the wind at her mooring.
    void bendAerials(Whips& own, const glm::mat4& pose, bool live) {
        if (live && m_aerials && std::abs(sectionTime - m_aerials->when) < .25) {
            own = *m_aerials;
            return;
        }
        own.rest(glm::mat3(pose), windAt(glm::vec3(pose * glm::vec4(0, 3, 0, 1))), float(sectionTime - own.when));
        own.when = sectionTime;
    }

    // The lanyard of the stop switch swings with the deck it hangs from.
    void swingLanyard(const quench::BoatDynamics::Motion& body) {
        if (!lanyardInSight()) return;
        const auto axes = glm::mat3_cast(body.rotation);
        const auto pace = body.velocity + glm::cross(body.angular, axes * (Lanyard::bowrider.eye - glm::vec3(0, kHullCentre, 0)));
        const auto gain = (pace - m_lanyardPace.value_or(pace)) / kTick;
        m_lanyardPace = pace;
        const auto wind = windAt(body.position + glm::vec3(0, 1, 0)) - pace;
        const auto local = glm::transpose(axes);
        m_lanyard.step(Lanyard::bowrider, local * (glm::vec3(0, -Lanyard::gravity, 0) - gain), local * wind, kTick);
        m_lanyardTime = sectionTime;
    }
    // Where no physics moves her, at a mooring or on the chart, it hangs plumb while she rolls.
    void hangLanyard(const VesselMotion& ship) {
        const float dt = float(std::clamp(sectionTime - m_lanyardTime, 0., .1));
        m_lanyardTime = sectionTime;
        m_lanyardPace.reset();
        if (!lanyardInSight()) return;
        const auto local = glm::transpose(glm::mat3(ship.m_boat.transform));
        const auto wind = windAt(glm::vec3(ship.m_boat.transform[3]) + glm::vec3(0, 1, 0));
        m_lanyard.step(Lanyard::bowrider, local * glm::vec3(0, -Lanyard::gravity, 0), local * wind, dt);
    }

    void driveBowrider(const VesselMotion& ship) {
        if (&ship != this || !m_sail || m_strategy) hangLanyard(ship);
        const auto hull = ship.m_boat.transform;
        const float distance = glm::distance(camera.eye(), glm::vec3(hull[3]));
        const float up = m_launchTilt.angle;
        const LaunchGear::Controls controls{
            .helm = ship.m_rudder,
            .tilt = up,
            .phase = ship.m_propPhase,
            .gate = m_launchGate.share,
            .dials = {.throttle = ship.m_throttle,
                      .knots = std::abs(ship.m_boatSpeed) * 1.9438445f,
                      .revs = ship.m_sail ? ship.m_revs.crank[0] : 0.f,
                      .trim = up / OutboardTilt::rivaro.limit},
            .lanyard = m_lanyard};
        const auto leg = m_launchGear.pose(*m_scene, hull, distance, &controls);
        const bool runs = &ship == this && takesSeas() && m_panes.gate == &ScreenGate::bowrider;
        for (const auto* part : m_launchGear.members())
            m_wetFinishes.pour(*m_scene, *part, coatOf(kBowriderRoute), runs ? &m_seas : nullptr, sectionTime,
                               runs && m_liveGlass && (part == &m_launchGear.hull || part == &m_launchGear.gate));
        // Her display wakes for whoever takes the helm. On the parked launches, which share its material, it stays dark.
        m_launchPlotter.live = false;
        if (&ship == this && !m_strategy && m_loungeMaps[2].ready()) {
            m_launchPlotter.sheet(*m_scene, m_loungeMaps[2]->texture());
            m_launchPlotter.live = plot(m_launchPlotter, ship, 1, -1);
        }
        m_launchGear.hull.set(*m_scene, m_launchPlotter.material, glm::vec4(0, 0, 0, m_launchPlotter.live ? 5.f : 1.f));
        const bool stereo = radioOn(Vessel::Bowrider, ship);
        m_launchGear.hull.set(*m_scene, m_launchStereo, glm::vec4(0, 0, 0, stereo ? boatlamps::Power : 0u));
        if (&ship == this) {
            m_propPose = glm::translate(leg, Bowrider::shaft);
            m_shaftOffset = glm::dot(m_propPose[3] - hull * glm::vec4(Bowrider::swivel, 1), hull[0]);
        }
    }
    static Floater bowrider(glm::vec2 at, float yaw) {
        return {.position = at,
                .yaw = yaw,
                .halfLength = kBoatLength * 0.36f,
                .halfWidth = kBoatBeam * 0.6f,
                .ride = 0.02f};
    }

    // Fixtures with emissive glass omit the bulb. The lit descriptor is in world
    // space for fixed lights and in boat space for lamps that travel with it.
    struct Lamp {
        LightId light{};
        InstanceId bulb{};
        LightDesc desc;
        float radius = 0.1f;
        bool onBoat = false;
        bool cruiserOnly = false;
        boatlamps::Circuit circuit = boatlamps::White; // the switch it hangs on
    };

    static constexpr glm::vec3 kPierFoot{14.0f, 0.9f, -111.0f};
    static constexpr double kWeatherStart = 900.0;
    // Where the boat lies moored: beside the pier's end.
    static constexpr glm::vec2 kMooring{kPierFoot.x + 3.1f, kPierFoot.z - Pier::length + 7.0f};
    static constexpr float kMooredYaw = 0.0698f; // 4 degrees
    // Hydrostatic box, centred 10 cm above the waterline. The running surfaces stop
    // short of the stem and swim step. Mass is seawater density times displaced volume.
    struct Hull {
        glm::vec3 half;
        float mass, thrust, turnRadius;

        float draft() const { return mass / (Buoyancy::kWaterDensity * 4.f * half.x * half.z); }
    };
    static constexpr Hull kLaunch{{1.0f, 0.45f, 2.9f}, 4160.f, 9000.f, 9.f};
    static constexpr Hull kCruiser{{1.70f, 0.62f, 5.51f}, 19970.f, 91000.f, 13.5f};
    static constexpr Hull kYacht{yacht::half, yacht::mass, 570000.f, 68.f};
    bool isYacht() const { return m_model == Vessel::Yacht; }
    const Hull& hullSpec() const { return m_craft ? m_craftHull : isYacht() ? kYacht : m_cruiser ? kCruiser : kLaunch; }

    struct RunningLoads {
        float drag = 0.25f;   // Jolt projects the entire box, including its dry part
        float support = 0.f;  // dynamic lift as a share of weight
        float trimArm = 0.f;  // pitching moment divided by weight (m)
    };

    RunningLoads runningLoads(float speed) const {
        if (isYacht()) return {};
        const auto& h = hullSpec();
        const float beam = 2.f * h.half.x;
        const float length = 2.f * h.half.z;
        const float draft = h.draft();
        // Beam Froude number, using the running box as a chine proxy. The trim
        // peaks around the hump, then relaxes as pressure carries more weight.
        // These smooth curves approximate the two game hulls in calm water.
        const float cv = std::max(0.f, speed) / std::sqrt(9.81f * beam);
        const float rise = glm::smoothstep(0.38f, 2.16f, cv);
        const float hump = glm::smoothstep(0.12f, 1.50f, cv) * (1.f - 0.47f * glm::smoothstep(1.50f, 2.34f, cv));
        // Small-angle longitudinal metacentric height of the buoyancy box.
        // Scale the pressure couple to its restoring stiffness. Jolt still
        // integrates pitch, inertia, wave contact and the shaft moment.
        const float gm = length * length / (12.f * draft) - (h.half.y - 0.5f * draft);
        // Correct for the dry topsides of the short hull in forward motion.
        // Keep the full transom drag in reverse on both boats.
        const float displacement = m_cruiser ? 0.25f : glm::mix(0.25f, 0.106f, glm::smoothstep(0.f, 0.38f, cv));
        const float cd = glm::mix(displacement, m_cruiser ? 0.097f : 0.032f, rise);
        return {.drag = cd, .support = 0.54f * rise, .trimArm = gm * (m_cruiser ? 0.052f : 0.073f) * hump};
    }

    strategy::Pose strategyPose() const { return {m_boat.position, -m_boat.yaw, m_boatSpeed, capsized()}; }

    void updatePilotHull() {
        const auto& h = hullSpec();
        strategy::NavigationHull model{h.draft(), h.half.x, h.half.z, h.turnRadius};
        // At full helm backing at 3.1 m/s the loaded yacht travels about
        // 18.6 m per 10.6 degrees of turn, including water damping.
        if (isYacht()) model.asternRadius = 100.f;
        m_strategy->pilots[int(m_model)].configure(model, m_desc.level, m_boat.position);
    }
    static constexpr float kHullCentre = FleetBoat::hullCentre;
    static constexpr glm::vec2 kYachtBerth{84, -352};
    static constexpr float kYachtYaw = -63;
    glm::vec2 mooring() const {
        if (m_isles) return homes().front().at;
        if (isYacht()) return kYachtBerth;
        return kMooring + glm::vec2(m_cruiser ? 1.1f : 0.f, 0.f);
    }
    static constexpr float kTick = 1.0f / 120.0f;

    bool stormSky() const { return stormy(kSkies[std::size_t(m_sky)]); }
    bool marineSky() const { return m_sky == skyIndex("trades") || m_sky == skyIndex("mist"); }

    struct ReefRock {
        glm::mat4 pose;
        glm::vec4 tint;
        float radius;
        unsigned variant;
        int level = 4;
        InstanceId id{};
    };
    std::array<std::array<MeshId, 4>, 3> m_reefLevels{};
    MaterialId m_reefMaterial{};
    std::vector<ReefRock> m_reefRocks;
    island::CoralGarden m_corals;
    int m_colonies = 0;
    island::EelgrassStream m_eelgrass;

    // Broken runs of rock on either side of the sand tongues. Coordinates
    // are in the home lagoon only. Leave room above them for the keel.
    static void lagoonLedges(island::Reef& reef) {
        struct Ledge {
            glm::vec2 at;
            float radius, yaw;
            unsigned shape;
        };
        constexpr Ledge ledges[]{
            {{104.91f, -191.42f}, .83f, .43f, 1}, {{105.80f, -191.76f}, .54f, .2f, 0},
            {{106.24f, -192.57f}, .75f, 1.12f, 2}, {{107.75f, -193.22f}, 1.19f, .21f, 1},
            {{107.18f, -194.06f}, .51f, -.34f, 0}, {{108.96f, -193.64f}, .62f, -.16f, 2},
            {{103.63f, -191.73f}, .51f, 1.9f, 2}, {{103.12f, -192.22f}, .44f, -.85f, 0},
            {{96.19f, -187.78f}, .94f, -.41f, 1}, {{95.04f, -188.03f}, .63f, .84f, 0},
            {{94.35f, -189.08f}, 1.05f, -.66f, 2}, {{98.53f, -185.37f}, .76f, -.71f, 1},
            {{-224.63f, -250.06f}, 1.12f, -.93f, 2}, {{-225.69f, -251.24f}, 1.39f, -.44f, 1},
            {{-226.89f, -252.19f}, .87f, .08f, 0}, {{-228.05f, -251.71f}, .67f, -.48f, 2},
            {{-231.13f, -249.84f}, 1.14f, .64f, 0}, {{-232.53f, -249.54f}, 1.38f, .16f, 1},
            {{-234.34f, -250.35f}, .97f, -.5f, 2}, {{-235.96f, -250.32f}, .72f, .71f, 2},
        };
        Random scatter{30215u};
        for (auto [at, radius, yaw, shape] : ledges) {
            const auto seat = [&](glm::vec2 p, float r, float h, float angle, unsigned variant) {
                const float y = strandHeight(p);
                if (y >= -1.32f) return;
                const auto grade = [&](glm::vec2 d) { return (strandHeight(p+d) - strandHeight(p-d)) / r; };
                const auto n = glm::normalize(glm::vec3(-grade({.5f*r, 0}), 1, -grade({0, .5f*r})));
                reef.sites.push_back({{p.x, y, p.y}, n, {1.19f, .94f, .77f}, r, std::min(h, -y - 1.27f), angle, variant});
            };
            seat(at, radius, radius * scatter.uniform(.69f, 1.05f), yaw, shape);
            for (int j = 0; j < 11; ++j) {
                const float a = yaw + scatter.uniform(-2.44f, 2.44f);
                const auto p = at + glm::vec2(std::cos(a), std::sin(a)) * radius * scatter.uniform(.84f, 1.64f);
                const float r = radius * scatter.uniform(.09f, .38f);
                seat(p, r, r * scatter.uniform(.51f, .99f), a, scatter.next() % 3);
            }
        }
    }

    static constexpr std::array reefKeys{"reef-cleft", "reef-scarp", "reef-spur"};

    Result<void> trialLedge() {
        auto file = fs::readAssetText("strand/trial-ledge.txt");
        if (!file) return Error{file.error()};
        std::istringstream plan(*file);
        std::string key;
        glm::vec3 p, tint;
        float width, height, yaw, dx, dz;
        while (plan >> key) {
            const auto it = std::ranges::find(reefKeys, key);
            if (it == reefKeys.end() || !(plan >> p.x >> p.y >> p.z >> width >> height >> yaw >> dx >> dz >>
                                         tint.r >> tint.g >> tint.b) ||
                !(width > 0 && height > 0 && p.y + height < -.9f))
                return Error{"Invalid Sea Trials ledge " + key};
            const auto tilt = glm::quat(island::up, glm::normalize(glm::vec3(-dx, 1, -dz)));
            const auto pose = glm::translate(glm::mat4(1), p) * glm::mat4_cast(tilt) *
                              placed({}, {width, height, width}, yaw);
            m_reefRocks.push_back({pose, {tint, 1}, width, unsigned(it - reefKeys.begin())});
        }
        return {};
    }

    Result<void> loadReefModels(Scene& scene, SurfaceId shore) {
        m_rockMaps = {m_scans->loadTexture("materials/rock_face_03_diff_4k.ktx2"),
                      m_scans->loadTexture("materials/rock_face_03_arm_2k.ktx2"),
                      m_scans->loadTexture("materials/rock_face_03_nor_gl_4k.ktx2")};
        m_reefMaterial = scene.addMaterial({
            .surface = shore,
            .roughness = .81f,
            .textures = {m_rockMaps[0]->texture(), m_rockMaps[1]->texture(), m_rockMaps[2]->texture()},
            .params = {glm::vec4(0), glm::vec4(-5, 0, 0, 0)},
            .name = "reef limestone"});
        const auto& keys = reefKeys;
        for (unsigned i = 0; i < keys.size(); ++i) {
            for (int level = 0; level < 4; ++level) {
                auto model = strategy::strandModel(keys[i], level);
                if (!model) return Error{model.error()};
                if (model->meshes.size() != 1 || model->meshes.front().lods.empty())
                    return Error{std::string("Invalid reef mesh ") + keys[i]};
                const auto& mesh = model->meshes.front();
                std::vector<Vertex> vertices;
                vertices.reserve(mesh.vertices.size());
                for (const auto& v : mesh.vertices)
                    vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
                const auto& lod = mesh.lods.front();
                auto id = scene.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), keys[i]});
                if (!id) return Error{id.error()};
                m_reefLevels[i][level] = *id;
            }
        }
        if (openSea()) return {};
        return m_corals.load(scene, m_spit, [&](const std::string& path) {
            m_groveMaps.push_back(m_scans->loadTexture(path));
            return m_groveMaps.back()->texture();
        });
    }

    Result<void> plantReef(Scene& scene, SurfaceId shore, SurfaceId plants, const MeshData& bed) {
        island::Reef reef;
        if (!m_survey) reef.grow(bed);
        if (!openSea()) lagoonLedges(reef);
        m_colonies = reef.colonies;
        if (auto r = loadReefModels(scene, shore); !r) return r;
        if (!openSea() || m_survey) {
            if (auto r = m_eelgrass.load(scene, plants); !r) return r;
            if (m_survey) bay::plantYardBed(*m_survey, reef, m_eelgrass);
        }
        m_reefRocks.reserve(reef.sites.size());
        for (const auto& r : reef.sites) {
            // Sink the lowest bedding plane into the local support triangle.
            const auto foot = r.root - .18f * r.height * r.normal;
            const auto slope = glm::mat4_cast(glm::quat(island::up, r.normal));
            const auto pose = glm::translate(glm::mat4(1), foot) * slope *
                              placed({}, {r.radius, r.height, r.radius * r.aspect}, r.yaw);
            m_reefRocks.push_back({pose, {r.tint, 1}, r.radius, r.variant});
        }
        if (openSea()) return {};
        m_corals.settle(
            *m_jobs, {-520, -470}, {640, 700}, -1.3f, [](glm::vec2 p) { return reefCover(p, groundAt(p)); },
            [](glm::vec2 p) { return strandHeight(p); });
        // Keep the lagoon's sand channels and exclusions around the ledges.
        Random rng{0x5eaf12u};
        for (glm::vec2 centre : kBeds) {
            std::vector<island::EelgrassStream::Root> roots;
            std::vector<glm::vec3> stones;
            for (const auto& site : reef.sites) {
                const auto p = glm::vec2(site.root.x, site.root.z);
                if (glm::distance(p, centre) < 13.f) stones.emplace_back(p, 1.21f * site.radius + .08f);
            }
            const auto blocked = [&](glm::vec2 p) {
                return std::ranges::any_of(stones, [p](glm::vec3 stone) {
                    const auto d = p - glm::vec2(stone);
                    return glm::dot(d, d) < stone.z * stone.z;
                });
            };
            for (int j = 0; j < 810; ++j) {
                const auto p = centre + glm::vec2(rng.uniform(-8.f, 8.f), rng.uniform(-8.f, 8.f));
                const float cover = bedCover(p);
                if (rng.uniform() >= cover || blocked(p)) continue;
                const float h = strandHeight(p);
                if (h > -.78f || h < -7.5f) continue;
                const float reach = (1.f - .39f * groundAt(p).rock) * (.68f + .32f * cover);
                roots.push_back({p, std::min(rng.uniform(.96f, 1.59f) * reach, (-h - .37f) / .58f)});
            }
            m_eelgrass.add(centre, roots, [](glm::vec2 p) { return strandHeight(p); }, rng);
        }
        return {};
    }

    void updateReefDetail() {
        const auto eye = camera.eye();
        const float range =
            74.f * std::sqrt(glm::clamp(settings.renderScale, 0.25f, 1.5f)) / std::tan(0.5f * camera.fovY);
        constexpr std::array limits{.09f, .22f, .46f, 1.05f};
        for (auto& rock : m_reefRocks) {
            const float size = range * rock.radius;
            const auto delta = eye - glm::vec3(rock.pose[3]);
            const float d2 = glm::dot(delta, delta);
            if (rock.level == 4 && d2 > size * size * limits.back() * limits.back()) continue;
            const float span = std::sqrt(d2) / size;
            int level = rock.level;
            while (level < 4 && span > limits[level] * 1.06f) ++level;
            while (level > 0 && span < limits[level - 1] * .94f) --level;
            if (level == rock.level) continue;
            if (rock.id) m_scene->removeInstance(rock.id);
            rock.id = {};
            rock.level = level;
            if (level < 4)
                rock.id = m_scene->addInstance({.mesh = m_reefLevels[rock.variant][level], .material = m_reefMaterial,
                                                .transform = rock.pose, .custom = rock.tint, .castsShadows = level < 2});
        }
        if (!openSea()) {
            m_corals.update(*m_scene, eye, range / 170.f);
            m_corals.follow(*m_scene, eye, range / 170.f);
        }
        m_eelgrass.update(*m_scene, eye, range);
    }

    // Grey boulders on the exposed shores.
    struct Boulder {
        glm::vec2 at;
        glm::vec3 size;
        float y, yaw;
        unsigned model;
    };
    static std::vector<Boulder> shoreBoulders() {
        // The seed continues a stream that once planted the whole island. It keeps every rock where it lay.
        Random rng{0xc1681c4du};
        std::vector<Boulder> stones;
        // Broken limestone along the exposed ends. Keep the navigable
        // shallows clear and seat every block in the same heightfield.
        for (unsigned i = 0; i < 2300; ++i) {
            const float east = rng.uniform(-163, 164);
            const glm::vec2 p{east, rng.uniform(-130, 147)};
            const auto g = groundAt(p);
            if (g.height < 0.1f || g.height > 14.f || (std::abs(p.x) < 83 && p.y < 0) || island::town(p)) continue;
            const float mass = fbm(p / 39.f, 3);
            if (mass < 0.46f || (p.x > 110 && p.y < -60) || (p.x < -104 && p.y < 10)) continue;
            const float radius = rng.uniform(0.46f, 5.9f) * (mass - 0.32f) * 2.9f;
            const glm::vec3 size(radius * 1.41f, radius * rng.uniform(0.55f, 1.31f), radius);
            const float yaw = rng.uniform(-0.45f, 0.45f);
            // Leave an approach from the tower door to the house.
            if (glm::distance(p, kHouse + glm::vec2(-7.f, -7.f)) < 4.2f + size.x) continue;
            if (glm::distance(p, kHill) < 6.f + size.x || glm::distance(p, kHouse) < 8.6f + size.x) continue;
            stones.push_back({p, size, g.height - size.y * 0.23f, yaw, i});
        }
        return stones;
    }

    // Woods where the streets end: on both ends of the island, along the shores of the long district and on its tip.
    std::vector<island::KeyWoods> homeWoods(const island::Waterfront& town, const std::array<island::Bluff, 2>& bluffs,
                                            std::span<const Boulder> boulders) {
        using glm::vec2;
        using Use = island::KeyWoods::Use;
        // Rocks, the stems of the gardens and the footpaths to the landings.
        island::StemGrid stones({-190, -145}, {470, 1165}, 12.f), trails({-190, 80}, {470, 1165}, 6.f);
        for (const auto& stone : boulders) stones.add(stone.at, .74f * stone.size.x, 0);
        for (const auto& tree : town.gardens) stones.add(tree.at, 1.3f, 0);
        for (const auto& step : town.beachPaths) trails.add(step, 1.1f, 0);
        const auto within = [](const island::StemGrid& grid, vec2 p, float reach) {
            return grid.any(p, reach, [](const island::StemGrid::Stem& stem, float far) { return far < stem.reach; });
        };
        const auto built = town.builtGround();
        // The woods run out into the back lots, here less, there more.
        const auto street = [&](vec2 p) {
            const float into = p.y < 88.f ? 104.f - std::abs(p.x) : 110.f - std::abs(p.x - island::axisAt(p.y));
            return into > 1.f + 25.f * glm::smoothstep(.2f, .8f, valueNoise(p / 27.f + 4.f));
        };
        const auto ends = [&](vec2 p, float h) {
            if (p.y > 89.f || within(stones, p, 16.f) || bluffs[p.x > 0].topAt(p) > h + .06f) return Use::Rock;
            if (built.at(p) || (island::town(p) && (street(p) || p.y < -80.f))) return Use::Paved;
            // The keeper's yard, open to the town, with the way from the tower's door past the stairs.
            const vec2 house = glm::abs(p - kHouse);
            const float tower = glm::distance(p, kHill);
            if (tower < 3.4f || (house.x < 5.6f && house.y < 4.8f)) return Use::Paved;
            if (tower < 8.6f || (house.x < 10.5f && house.y < 9.6f) ||
                (p.x > -115.f && p.x < -90.f && std::abs(p.y + 43.f) < 6.f))
                return Use::Lawn;
            return duneMeadow(p) ? Use::Dune : Use::Free;
        };
        const auto shores = [&](vec2 p) {
            if (p.y < 91.f || within(stones, p, 16.f)) return Use::Rock;
            if (built.at(p) || (p.y < 1121.f && street(p)) || within(trails, p, 1.1f)) return Use::Paved;
            return Use::Free;
        };
        const vec2 north = glm::normalize(vec2(.225f, 1.f));
        const std::array<island::KeyWoods::Site, 5> sites{{
            {.centre = {-127, -22},
             .half = {48, 113},
             .breadth = 24,
             .tallest = .98f,
             .mangroves = 0,
             .seed = 70921u,
             .margin = 2.4f,
             .clearance = 3.4f,
             .ragged = 2.f,
             .steepest = .46f},
            {.centre = {130, -24},
             .half = {52, 116},
             .breadth = 27,
             .tallest = 1.04f,
             .mangroves = 0,
             .seed = 81353u,
             .margin = 2.4f,
             .clearance = 3.4f,
             .ragged = 2.f,
             .steepest = .40f},
            {.centre = {.225f * 604.f - 132.f, 604},
             .axis = north,
             .half = {540, 64},
             .breadth = 24,
             .tallest = 1.06f,
             .mangroves = .34f,
             .seed = 52711u,
             .margin = 1.8f,
             .clearance = 3.4f,
             .ragged = 2.f},
            {.centre = {.225f * 604.f + 134.f, 604},
             .axis = north,
             .half = {540, 64},
             .breadth = 24,
             .tallest = 1.06f,
             .mangroves = .30f,
             .seed = 97301u,
             .margin = 1.8f,
             .clearance = 3.4f,
             .ragged = 2.f},
            {.centre = vec2(island::axisAt(1140.f), 1143),
             .half = {150, 34},
             .breadth = 24,
             .tallest = 1.1f,
             .mangroves = .4f,
             .seed = 33149u,
             .margin = 1.8f,
             .clearance = 3.4f,
             .ragged = 9.f},
        }};
        std::array<std::optional<island::KeyWoods>, sites.size()> plans;
        m_jobs->wait(m_jobs->parallelFor("home woods", unsigned(sites.size()), 1, [&](unsigned first, unsigned end) {
            for (auto i = first; i < end; ++i) {
                StrandHeights terrain;
                const auto ground = [&](vec2 p) { return terrain(p); };
                // The hook of the eastern spit stays bare, with grass and flowers in the lee of its dune.
                const auto open = [&](vec2 p) {
                    return i == 1 ? 1.f - glm::smoothstep(-94.f, -74.f, p.y) : i == 0 ? .25f : .2f;
                };
                const auto use = [&](vec2 p) {
                    if (i < 2) return ends(p, terrain(p));
                    // The strips end where the tip begins.
                    if (i == 4 ? p.y < 1114.f : p.y > 1112.f) return Use::Rock;
                    return shores(p);
                };
                plans[i].emplace(sites[i], m_islandGroves, valueNoise, ground, open, use);
            }
        }));
        std::vector<island::KeyWoods> woods;
        for (auto& plan : plans) woods.push_back(std::move(*plan));
        // Sea grape roots in the pockets of the western ledges and hangs over their edges.
        Random pockets{725147u};
        StrandHeights terrain;
        for (int i = 0; i < 760; ++i) {
            const float east = pockets.uniform(-159, -108);
            const vec2 p{east, pockets.uniform(-123, -17)};
            const float size = pockets.uniform(.42f, 1.16f), yaw = pockets.uniform(0, 6.283f);
            const float soil = terrain(p), ledge = bluffs[0].topAt(p);
            if (ledge < soil + .06f || ledge < .8f || ledge > 9.f || valueNoise(p / 6.7f) < .42f) continue;
            woods[0].plants.push_back(island::KeyWoods::shrub(pockets.next() % 3u, {p.x, ledge, p.y}, size, yaw));
        }
        return woods;
    }

    Result<void> plantIsland(Scene& scene, const Context& context, const std::array<MeshId, 6>& rubble,
                             MaterialId stone, island::Waterfront& town, TextureId shelter, TextureId turf,
                             TextureId aggregate, const std::array<island::Bluff, 2>& bluffs, const TreeBounds& shapes,
                             std::span<const Boulder> boulders) {
        using glm::vec2;
        using glm::vec3;
        const auto plants = context.plants, shore = context.sand;
        const bool mobile = context.app.mobile();
        Random rng{coast::bankSeed};
        const auto scan = [&](const char* path) {
            m_maps.push_back(m_scans->loadTexture(path));
            return m_maps.back()->texture();
        };
        const auto leaf = scan("materials/foliage_color.ktx2"), fold = scan("materials/foliage_normal.ktx2");
        const auto shoots = scene.addMaterial({.surface = plants,
                                               .roughness = 0.66f,
                                               .doubleSided = true,
                                               .textures = {TextureId{}, leaf, fold, shelter},
                                               .params = {glm::vec4(0.48f, 2.f, 0, 1)},
                                               .name = "individual hardwood leaves"});
        const auto bark = scene.addMaterial({.surface = plants,
                                             .roughness = 0.87f,
                                             .doubleSided = true,
                                             .textures = {TextureId{}, TextureId{}, TextureId{}, shelter},
                                             .params = {glm::vec4(0, 0, 1, 1)},
                                             .name = "bark"});
        const auto thinLeaves = scene.addMaterial({.surface = plants,
                                                   .roughness = 0.71f,
                                                   .doubleSided = true,
                                                   .textures = {TextureId{}, TextureId{}, TextureId{}, shelter},
                                                   .params = {glm::vec4(0.52f, 0, 0, 1)},
                                                   .name = "sea oats"});
        // LOD 1 is also the near mesh of the offshore groups. Keep it resident
        // beside LOD 3 while the waterfront streams the matching LOD 0 pair.
        using Family = strategy::SpeciesGroup;
        using Tree = strategy::Groves::Tree;
        const auto selectTree = [&](Family group, unsigned variant) -> const Tree& {
            const auto& family = m_islandGroves.families.at(group);
            return family[variant % family.size()];
        };
        const auto placeSpecies = [&](const Tree& type, vec3 centre, float scale, float reach, const glm::mat4& model,
                                      glm::vec4 sway, glm::vec4 tint) {
            const auto place = [&](const strategy::Groves::Level& level, bool visible) {
                const auto part = [&](const strategy::Groves::Part& x, glm::vec4 color) {
                    return scene.addInstance({.mesh = x.mesh,
                                              .material = x.garden(),
                                              .transform = model,
                                              .color = color,
                                              .custom = sway,
                                              .visible = visible});
                };
                return TreeParts{part(level.stem, glm::vec4(1)), part(level.crown, tint)};
            };
            TreeDetail tree{{}, place(type.distant, CRUISER_TREE_STREAM != 0), centre, scale};
            tree.reach = reach;
            tree.casterArm = shapes.at(type.name).casterArm(glm::mat3(model));
            if (sway.w <= -1.9f) m_canopyMotion.hardwood(tree.casterArm, sway.x, model[3].y, sway.y);
            const auto& high = m_garden.at(type.name);
#if CRUISER_TREE_STREAM
            m_treePlacements.push_back({high,
                                        {type.close.stem.mesh, type.close.crown.mesh},
                                        type.close.stem.garden(),
                                        type.close.crown.garden(),
                                        model,
                                        sway,
                                        tint});
            tree.placement = m_treePlacements.size();
            tree.distant = true;
#else
            tree.full = place({{high.stem, type.close.stem.garden()}, {high.crown, type.close.crown.garden()}}, true);
            tree.middle = place(type.close, false);
#endif
            m_trees.push_back(tree);
        };
        m_mobileTrees = mobile;
        m_mangroves = 0;
        MeshData shelf, bridge;
        island::crossing(town, bridge);
        // The woods of the outer keys are planned on all cores, each on the finished ground of its bank.
        constexpr auto keys = unsigned(std::size(island::banks));
        std::array<std::size_t, keys> starts;
        for (unsigned i = 0; i < keys; ++i) {
            starts[i] = shelf.vertices.size();
            island::banks[i].build(shelf, valueNoise);
        }
        std::array<std::optional<island::KeyWoods>, keys> woods;
        m_jobs->wait(m_jobs->parallelFor("key woods", keys, 1, [&](unsigned first, unsigned end) {
            for (auto i = first; i < end; ++i) {
                const auto& key = island::banks[i];
                const auto local = [&key](vec2 p) {
                    const vec2 axis = key.axis(), d = p - key.centre;
                    return vec2(glm::dot(d, axis), glm::dot(d, vec2(-axis.y, axis.x))) / key.radii;
                };
                const auto ground = [&](vec2 p) {
                    const vec2 q = local(p);
                    if (std::abs(q.x) >= 1.59f || std::abs(q.y) >= 1.79f) return -5.f;
                    return island::Key::ground(shelf, starts[i], q);
                };
                // Sand reaches in from both shores and runs out along the tips.
                const auto open = [&](vec2 p) {
                    return std::max(key.beach(p), .8f * glm::smoothstep(.70f, .98f, std::abs(local(p).x)));
                };
                const float breadth = key.radii.y;
                woods[i].emplace(
                    island::KeyWoods::Site{.centre = key.centre,
                                           .axis = key.axis(),
                                           .half = 1.12f * key.radii,
                                           .breadth = breadth,
                                           .tallest = glm::mix(.72f, 1.22f, glm::smoothstep(7.f, 62.f, breadth)),
                                           .mangroves = .45f,
                                           .seed = 649807u + 7919u * i,
                                           .sea = true},
                    m_islandGroves, valueNoise, ground, open, [](vec2 p) {
                        using Use = island::KeyWoods::Use;
                        return island::approach(p) ? Use::Rock : Use::Free;
                    });
            }
        }));
        Random cays{425127};
        for (unsigned i = 0; i < keys; ++i) {
            const auto& key = island::banks[i];
            const auto& wood = *woods[i];
            addPlants(wood.plants);
            // Fallen leaves and shade below the crowns, turf on the dry margin, silt between the mangroves' roots.
            const auto end = i + 1 < keys ? starts[i + 1] : shelf.vertices.size();
            for (auto& v : std::span(shelf.vertices).subspan(starts[i], end - starts[i])) {
                const vec2 p(v.position.x, v.position.z);
                const float shade = wood.shade(p), h = v.position.y;
                const float stand = valueNoise(p / 21.f), fleck = valueNoise(p / 4.7f);
                const float cover = std::max(shade * (.34f + .22f * fleck), .84f * wood.meadow(p));
                const vec3 sand = glm::mix(vec3(.51f, .394f, .239f), vec3(.89f, .797f, .607f), fleck);
                const vec3 litter = glm::mix(vec3(.214f, .156f, .068f), vec3(.096f, .103f, .037f), stand);
                const float silt = wood.tide(p) * glm::smoothstep(-1.1f, -.2f, h) * (1.f - .4f * fleck);
                v.uv = {shade, cover};
                v.color = glm::vec4(glm::mix(sand, litter, std::max(.92f * shade, cover)) *
                                        glm::mix(vec3(1), vec3(.44f, .47f, .40f), silt),
                                    1);
            }
            for (const auto& plant : wood.plants) {
                if (plant.kind != island::KeyWoods::Kind::Tree) continue;
                if (plant.group == strategy::SpeciesGroup::Mangrove) ++m_mangroves;
            }
            // Small outcrops punctuate the beach. Only place them on the bank itself.
            const int clumps = 1 + int(key.radii.x / 34.f);
            for (int j = 0; j < clumps * 21; ++j) {
                const float across = cays.uniform(-1, 1);
                const vec2 p = key.world({across, cays.uniform(-1, 1)});
                const float h = key.at(p);
                if (h < -.07f || h > .72f || island::approach(p) || key.beach(p) > .62f || wood.tide(p) > .4f ||
                    valueNoise(p / 15.f) < .5f)
                    continue;
                for (int k = 0; k < 4; ++k) {
                    const float east = cays.uniform(-1.6f, 1.6f);
                    const vec2 q = p + vec2(east, cays.uniform(-1.6f, 1.6f));
                    const float y = key.at(q);
                    if (y < -.21f || y > .9f) continue;
                    const float r = cays.uniform(.62f, 1.9f) / (1.f + .38f * float(k));
                    const auto& stoneMesh = rubble[cays.next() % rubble.size()];
                    scene.addInstance({.mesh = stoneMesh,
                                       .material = stone,
                                       .transform = placed({q.x, y - .24f * r, q.y}, vec3(1.17f, .78f, .89f) * r,
                                                           cays.uniform(0, 6.28f))});
                }
            }
        }
        const auto seabanks = coastalSurface(scene, shelf, "island shores");
        const auto viaduct = staticScenery(scene, bridge);
        shelf = {};
        bridge = {};
        if (!seabanks) return Error{seabanks.error()};
        if (!viaduct) return Error{viaduct.error()};
        m_bed.push_back(scene.addInstance(
            {.mesh = *seabanks,
             .material = scene.addMaterial({.surface = shore,
                                            .roughness = 0.93f,
                                            .textures = {TextureId{}, turf, aggregate, shelter},
                                            .params = {glm::vec4(0), glm::vec4(0), glm::vec4(0, 0, 1, 0)},
                                            .name = "outer key shoals"}),
             .waterBed = true}));
        scene.addInstance(
            {.mesh = *viaduct, .material = scene.addMaterial({.roughness = 0.79f, .name = "sound crossing"})});
#if CRUISER_VISIBILITY
        // Use the finished triangles, after turning each lot. Solid faces of walls and roofs qualify. What lies flat
        // hides nothing from a boat.
        std::vector<Occluder> walls;
        for (const auto* shell : {&town.plaster, &town.siding, &town.walls}) {
            const auto& indices = shell->indices;
            for (std::size_t k = 0; k + 5 < indices.size(); k += 3) {
                if (indices[k + 2] != indices[k + 3] || indices[k + 1] != indices[k + 4]) continue;
                const auto point = [&](int j) { return shell->vertices[indices[k + j]].position; };
                const auto a = point(0), b = point(1), c = point(2), d = point(5);
                const auto u = b - a, v = c - a;
                const auto across = glm::cross(u, v);
                if (glm::length(u) < 2.f || glm::length(v) < 2.f || glm::length(a + u + v - d) > 0.001f ||
                    std::abs(across.y) > 0.94f * glm::length(across))
                    continue;
                walls.push_back({(a + d) * 0.5f, u * 0.4995f, v * 0.4995f});
                k += 3;
            }
        }
        scene.setOccluders(walls);
        log::info("water", "{} walls and roofs hide what is behind them", walls.size());
#endif
        collectStreets(town);
        m_homes = town.homes;
        m_blocks = town.buildings;
        m_turnarounds = town.courts;
        m_streetRun = town.longestRun;
        m_sconceCount = town.sconces.size();
        m_plasterMaps = {m_scans->loadTexture("materials/plaster_color.ktx2"),
                         m_scans->loadTexture("materials/plaster_mr.ktx2"),
                         m_scans->loadTexture("materials/plaster_normal.ktx2")};
        if (auto r = addBlocks(scene, std::move(town.facades),
                               {.surface = shore,
                                .roughness = 0.78f,
                                .textures = {m_plasterMaps[0]->texture(), m_plasterMaps[1]->texture(),
                                             m_plasterMaps[2]->texture(), shelter},
                                .params = {glm::vec4(0), glm::vec4(0, 5, 0, 0)},
                                .name = "inland facades"},
                               192.f, m_district);
            !r)
            return r;
        island::BoatYard yard(town);
        const auto wire = island::BoatYard::meshPattern(scene);
        if (!wire) return Error{wire.error()};
        if (auto r = addBlocks(scene, std::move(yard.wire),
                               {.roughness = 0.52f,
                                .metallic = 0.43f,
                                .blend = BlendMode::AlphaBlend,
                                .doubleSided = true,
                                .shadows = ShadowMode::None,
                                .textures = {*wire},
                                .name = "boatyard fencing"},
                               64.f, m_district);
            !r)
            return r;
        for (auto stand : island::BoatYard::stands) {
            const auto pose = placed(stand.origin + island::up * island::BoatYard::ride, glm::vec3(1), stand.yaw);
            m_yardLaunches.push_back({pose, {}});
            m_yardLaunches.back().gear.instanceOf(scene, m_launchGear);
        }
        m_poleMaps = {m_scans->loadTexture("materials/wood_color.ktx2"), m_scans->loadTexture("materials/wood_mr.ktx2"),
                      m_scans->loadTexture("materials/wood_normal.ktx2")};
        if (auto r =
                addBlocks(scene, std::move(town.poles),
                          {.roughness = 0.96f,
                           .textures = {m_poleMaps[0]->texture(), m_poleMaps[1]->texture(), m_poleMaps[2]->texture()},
                           .name = "weathered utility poles"},
                          112.f, m_district);
            !r)
            return r;
        m_pavingMaps = {m_scans->loadTexture("materials/limestone_color.ktx2"),
                        m_scans->loadTexture("materials/limestone_mr.ktx2"),
                        m_scans->loadTexture("materials/limestone_normal.ktx2")};
        const auto exterior = [&](MeshData& mesh, const auto& maps, const char* name) {
            return addBlocks(scene, std::move(mesh),
                             {.surface = shore,
                              .roughness = 1.f,
                              .textures = {maps[0]->texture(), maps[1]->texture(), maps[2]->texture(), shelter},
                              .params = {glm::vec4(0), glm::vec4(0, 6, 0, 0)},
                              .name = name},
                             112.f, m_district);
        };
        if (auto r = exterior(town.plaster, m_plasterMaps, "lime render"); !r) return r;
        if (auto r = exterior(town.paving, m_pavingMaps, "limestone paving"); !r) return r;
        if (auto r = exterior(town.siding, m_poleMaps, "painted weatherboards"); !r) return r;
        if (auto r = addBlocks(scene, std::move(town.walls),
                               {.surface = shore,
                                .roughness = 0.76f,
                                .textures = {TextureId{}, turf, aggregate, shelter},
                                .params = {glm::vec4(0), glm::vec4(0, 1, 0, 0)},
                                .name = "coastal town"},
                               112.f, m_district);
            !r)
            return r;
        if (auto r = addBlocks(scene, std::move(town.glass),
                               gloss::glass({.surface = shore,
                                             .roughness = 0.14f,
                                             .metallic = 0.09f,
                                             .params = {glm::vec4(0), glm::vec4(0, 2, 0, 0)},
                                             .name = "windows"}),
                               192.f, m_district);
            !r)
            return r;
        auto fit = [&](const MeshData& mesh, MaterialDesc material) -> Result<void> {
            const auto id = staticScenery(scene, mesh);
            if (!id) return Error{id.error()};
            scene.addInstance({.mesh = *id, .material = scene.addMaterial(material)});
            return {};
        };
        // Wind is evaluated from the original world-space roots. Neither
        // clip the foliage at cell boundaries nor move the instance origin.
        if (auto r = addCells(scene, std::move(town.vines), 24.f, "balcony vines", {.material = shoots}); !r) return r;
        const auto shrub = scene.addMaterial({.surface = plants,
                                              .roughness = 0.67f,
                                              .doubleSided = true,
                                              .textures = {TextureId{}, leaf, fold, shelter},
                                              .params = {glm::vec4(0.28f, 3.f, 0, 1)},
                                              .name = "balcony hibiscus"});
        for (unsigned v = 0; v < island::Hibiscus::variants; ++v) {
            const auto bush = addMesh(scene, island::Hibiscus(v).mesh);
            if (!bush) return Error{bush.error()};
            for (const auto& plant : town.hibiscus)
                if (plant.variety == v)
                    m_balconies.push_back({scene.addInstance({.mesh = *bush,
                                                              .material = shrub,
                                                              .transform = placed(plant.root, plant.scale, plant.yaw),
                                                              .custom = glm::vec4(plant.hue, -0.25f)}),
                                           plant.root,
                                           150.f * glm::clamp(plant.scale.y, .8f, 1.6f) *
                                               (.86f + .28f * glm::fract(plant.root.x * 7.31f + plant.root.z * 3.17f))});
        }
        if (auto r = fit(town.rooms, {.surface = shore,
                                      .roughness = 0.83f,
                                      .params = {glm::vec4(0), glm::vec4(0, 4, 0, 0)},
                                      .name = "villa interiors"});
            !r)
            return r;
        if (auto r = fit(town.diffusers, {.emissive = {1.76f, 0.93f, 0.39f}, .name = "pendant shades"}); !r) return r;
        if (auto r = fit(town.glazing, gloss::glass({.surface = shore,
                                                     .baseColor = {1.f, 1.f, 1.f, 0.33f},
                                                     .roughness = 0.094f,
                                                     .blend = BlendMode::AlphaBlend,
                                                     .shadows = ShadowMode::None,
                                                     .params = {glm::vec4(0), glm::vec4(0, 3, 0, 0)},
                                                     .name = "villa glazing"}));
            !r)
            return r;
        const auto print = island::flamingoPrint(scene);
        if (!print) return Error{print.error()};
        const auto ring = addMesh(scene, island::flamingo());
        if (!ring) return Error{ring.error()};
        m_poolAnchor = town.floatAt;
        m_poolRing = scene.addInstance(
            {.mesh = *ring,
             .material = scene.addMaterial({.roughness = 0.246f, .textures = {*print}, .name = "inflated vinyl"}),
             .transform = placed(m_poolAnchor)});
        const auto pools = staticScenery(scene, town.pools);
        if (!pools) return Error{pools.error()};
        m_district.push_back(
            scene.addInstance({.mesh = *pools,
                               .material = scene.addMaterial({.surface = shore,
                                                              .roughness = 0.13f,
                                                              .params = {glm::vec4(0), glm::vec4(0, 0, 1, 0)},
                                                              .name = "pool surface"})}));
        for (auto pos : town.berths) {
            m_tenders.push_back({bowrider(pos, 1.570796f), {}});
            m_tenders.back().gear.instanceOf(scene, m_launchGear);
        }
        // Group the little chips by stretch of shoreline. A separate
        // instance per chip put hundreds of transforms into every cascade.
        std::array<MeshData, 6> chips, banks;
        for (std::size_t k = 0; k < chips.size(); ++k) chips[k] = rockMesh(0.61f + float(k) * 2.1f, 5);
        bool bakedBanks = false;
#if CRUISER_PAGES
        bakedBanks = m_pages.has_value();
#endif
        m_bankRocks = makeBanks(
            town, rng, chips, bakedBanks ? nullptr : &banks, [&](unsigned k, glm::mat4 transform, glm::vec4 color) {
                scene.addInstance({.mesh = rubble[k], .material = stone, .transform = transform, .color = color});
            });
        // Allow for the armour stones protruding above and beyond the coping.
        for (const auto& rim : town.revetments)
            for (auto p : rim) m_quaySamples.push_back(p + glm::vec3(0, 0.55f, -1.f));
#if CRUISER_PAGES
        if (m_pages) m_bankRocks = m_pages->rocks();
#endif
        for (const auto& bank : banks) {
            if (bank.indices.empty()) continue;
            const auto part = staticScenery(scene, bank, m_clusterPilot);
            if (!part) return Error{part.error()};
            scene.addInstance({.mesh = *part, .material = stone});
        }
        m_palms = m_thickets = 0;
        StrandHeights terrain;
        // Exclude the swash zone on natural beaches. Test around
        // the root as well as under it, including across narrow spits.
        const auto drySite = [&terrain](vec2 p) {
            if (island::town(p) && p.y < 88.f) return true;
            if (terrain(p) < 0.88f) return false;
            for (int j = 0; j < 12; ++j) {
                const float a = j * 6.283185f / 12.f;
                const auto d = vec2(std::cos(a), std::sin(a));
                for (float r : {2.5f, 5.f})
                    if (terrain(p + r * d) < 0.37f) return false;
            }
            return true;
        };
        m_fanPalms = m_datePalms = m_specimens = 0;
        // Keep the random stream and the final draw order serial. Each crown
        // tests its candidate bearings only against the fixed town geometry.
        struct Planting {
            const Tree* tree;
            const island::TreeShape* shape;
            glm::mat4 model;
            glm::vec4 sway;
            vec3 tint;
            float growth;
            bool palm, fan, specimen;
            float windLimit = 32.f;
        };
        std::vector<Planting> plantings;
        plantings.reserve(town.gardens.size());
        // The state of the stream that planted the whole island before the woods. The town keeps its trees by it.
        rng.state = 0xce62f97fu;
        unsigned lots = 0;
        for (const auto& [p, h, size, palm] : town.gardens) {
            const float width = size * (palm ? rng.uniform(0.67f, 0.92f) : rng.uniform(0.91f, 1.38f));
            const float yaw = rng.uniform(0, 6.28f);
            const bool lowPalm = palm && size <= 0.46f && p.y < -88 && island::town(p);
            auto model = placed({p.x, h - (lowPalm ? 0.f : 0.11f), p.y},
                                lowPalm ? vec3(size * 2.6f) : vec3(width, size, width), yaw);
            const auto cultivar = rng.next();
            const bool courtyard =
                palm && !lowPalm && p.y > -88 && p.y < 90 && island::town(p) && (size < 0.89f || cultivar % 3 == 0);
            const bool fan = !courtyard && palm && size > 0.46f && cultivar % 5 == 0;
            const bool roadside = !palm && p.y > 141 && p.y < 387 && std::abs(p.x - island::axisAt(p.y) + 72.5f) < 27;
            using enum strategy::SpeciesGroup;
            const auto group = lowPalm                    ? Rosette
                               : courtyard                ? Date
                               : fan                      ? Fan
                               : palm                     ? Coconut
                               : roadside && size >= .44f ? Street
                                                          : Broadleaf;
            const auto& type = selectTree(group, fan ? cultivar / 5 : courtyard ? cultivar / 3 : cultivar);
            const bool specimen = p.y < -88.f && island::town(p) && size > 0.56f;
            const float growth = float(cultivar >> 8) * (1.f / 16777216.f);
            glm::vec4 sway(type.height * glm::length(vec3(model[1])), palm ? 8.f : 6.f, palm ? 0.f : 0.052f * size,
                           (palm ? -0.75f : -2.f) - growth);
            const float vigour = rng.uniform(0.79f, 1.17f);
            const float salt = glm::clamp(0.64f * rng.uniform() + 0.55f * valueNoise(p / 21.f) - 0.09f, 0.f, 1.f);
            const vec3 cool = fan    ? vec3(0.84f, 1.01f, 0.92f)
                              : palm ? vec3(0.73f, 0.93f, 0.94f)
                                     : vec3(0.76f, 0.91f, 0.96f);
            const vec3 warm = fan    ? vec3(1.26f, 1.07f, 0.78f)
                              : palm ? vec3(1.16f, 1.01f, 0.74f)
                                     : vec3(1.12f, 0.98f, 0.82f);
            const vec3 leafTint = glm::mix(cool, warm, salt) * vigour;
            if (p.y < kHouse.y && p.y > kHouse.y - 17.f && p.x > kHill.x - 4.f && p.x < kHouse.x + 13.f) continue;
            if (!palm && glm::distance(p, vec2(149, -108)) < 7.7f) continue;
            if (palm && !drySite(p)) continue;
            const bool checkLot = !lowPalm && (palm || size >= 0.32f);
            plantings.push_back({&type, checkLot ? &shapes.at(type.name) : nullptr, model, sway, leafTint, growth,
                            palm, fan, specimen});
            if (checkLot) lots = static_cast<unsigned>(plantings.size());
        }
        const auto clearance = m_jobs->parallelFor("crown clearance", lots, 12, [&](unsigned first, unsigned end) {
            for (auto i = first; i < end; ++i) {
                auto& b = plantings[i];
                if (b.shape && !b.shape->fit(town.obstacles, b.model, b.sway, b.windLimit, b.palm)) b.tree = nullptr;
            }
        });
        m_jobs->wait(clearance);
        for (const auto& [tree, shape, model, sway, leafTint, growth, palm, fan, specimen, windLimit] : plantings) {
            if (!tree) continue;
            if (specimen) ++m_specimens;
            if (fan) ++m_fanPalms;
            if (tree->name.starts_with("date-palm-")) ++m_datePalms;
            const vec3 crown = vec3(model[3]) + vec3(0, sway.x, 0);
            const float scale =
                std::max(0.25f, glm::length(vec3(model[1]))) * (0.91f + 0.18f * growth) * (palm && !fan ? 0.40f : 1.f);
            placeSpecies(*tree, crown, scale, palm && !fan ? 1.85f : 1.24f, model, sway, glm::vec4(leafTint, 1));
            if (!palm) m_hardwoods.push_back({m_trees.size() - 1, vec3(model[3]), leafTint, sway});
            if (palm) {
                m_palmWind.push_back({m_trees.size() - 1, crown, leafTint, sway, windLimit});
                ++m_palms;
            } else
                ++m_thickets;
        }
        Random flora{17364u};
        std::array<MeshId, 3> blades;
        for (std::size_t i = 0; i < blades.size(); ++i) {
            island::Plant grass;
            grass.tuft(flora, 0.18f + 0.35f * float(i));
            const auto leaf = addMesh(scene, grass.leaves);
            if (!leaf) return Error{leaf.error()};
            blades[i] = *leaf;
        }
        Random bankSeed{15735u};
        for (const auto& root : town.vergeTufts) {
            const float size = bankSeed.uniform(0.18f, 0.44f);
            scene.addInstance({.mesh = blades[bankSeed.next() % blades.size()],
                               .material = thinLeaves,
                               .transform = placed(root - vec3(0, 0.012f, 0), vec3(size), bankSeed.uniform(0, 6.28f)),
                               .custom = {size, 3.8f, 0.013f * size, 0}});
        }
        std::vector<island::KeyWoods::Plant> shrubs;
        const auto shrubAt = [&](vec2 p, float h, float size, Random& seed) {
            const auto model = seed.next() % 3u;
            shrubs.push_back(island::KeyWoods::shrub(model, {p.x, h, p.y}, size, seed.uniform(0, 6.28f)));
        };
        Random border{94732u};
        const auto wax = scene.addMaterial({.surface = plants,
                                            .roughness = 0.52f,
                                            .doubleSided = true,
                                            .textures = {leaf, TextureId{}, fold, shelter},
                                            .params = {glm::vec4(0.35f, 0, 0, 1)},
                                            .name = "cordyline"});
        std::array<MeshId, 6> clumps;
        for (std::size_t i = 0; i < clumps.size(); ++i) {
            auto mesh = addMesh(scene, island::borderPlant(border, int(i % 3)));
            if (!mesh) return Error{mesh.error()};
            clumps[i] = *mesh;
        }
        for (const auto& [p, back] : town.borders) {
            const float size = border.uniform(0.49f, 1.07f);
            const auto variety = border.next() % 10;
            const auto id = (variety < 5 ? 0 : variety < 8 ? 1 : 2) + (border.next() % 2) * 3;
            scene.addInstance({.mesh = clumps[id],
                               .material = wax,
                               .transform = placed({p.x, island::grade - 0.019f, p.y}, vec3(0.66f, 1.08f, 0.66f) * size,
                                                   border.uniform(0, 6.28f)),
                               .custom = {size, 3.8f, 0.013f * size, 0}});
            if (variety < 6) shrubAt(p + back * 0.23f, island::grade, size * 0.71f, border);
        }
        Random beds{7283u};
        for (const auto& at : town.beds) shrubAt(at, island::grade + 0.16f, beds.uniform(0.33f, 0.84f), beds);
        for (const auto& well : town.palmWells) {
            for (int i = 0; i < 7; ++i) {
                const float a = 6.283185f * i / 7.f + beds.uniform(-0.15f, 0.15f);
                shrubAt(well + vec2(0.73f * std::cos(a), 0.51f * std::sin(a)), island::grade + 0.082f,
                        beds.uniform(0.29f, 0.51f), beds);
            }
        }
        // Hedges behind the sign and on the outer flank of the entrance.
        Random hedge{4913u};
        for (int i = 0; i < 32; ++i) {
            const vec2 p(2.42f - i * 0.52f, -25.72f + hedge.uniform(-0.15f, 0.12f));
            if (i == 6 || i == 10 || (p.x < -0.51f && p.x > -5.8f)) continue;
            shrubAt(p, island::grade, hedge.uniform(0.48f, 0.81f), hedge);
        }
        for (int i = 0; i < 16; ++i) {
            const float x = -2.2f - i * 0.72f;
            const float r = hedge.uniform(0.21f, 0.32f);
            scene.addInstance({.mesh = rubble[i % rubble.size()],
                               .material = stone,
                               .transform = placed({x, island::grade + 0.076f, -27.45f + hedge.uniform(-0.08f, 0.08f)},
                                                   {r, 0.73f * r, 1.14f * r}, i * 2.4f)});
        }
        for (int i = 0; i < 6; ++i) {
            if (i == 2) continue;
            const float size = hedge.uniform(0.42f, 0.69f);
            const auto& tree = selectTree(strategy::SpeciesGroup::Rosette, i);
            const auto model = placed({1.82f - 2.52f * i, island::grade, -26.18f}, vec3(size), i * 2.41f);
            const glm::vec4 sway(tree.height * size, 6.f, 0.f, -0.83f - i * 0.14f);
            const auto crown = vec3(model[3]) + vec3(0, sway.x, 0);
            placeSpecies(tree, crown, size * .4f, 1.24f, model, sway, glm::vec4(1));
            m_palmWind.push_back({m_trees.size() - 1, crown, vec3(1), sway});
        }
        addPlants(shrubs);
        for (const auto& boulder : boulders)
            scene.addInstance(
                {.mesh = rubble[boulder.model % rubble.size()],
                 .material = stone,
                 .transform = placed({boulder.at.x, boulder.y, boulder.at.y}, boulder.size, boulder.yaw)});
        // Pale coral fragments among smaller, darker seeds on the open beach.
        Random shells{42141u};
        MeshData wash;
        for (int i = 0; i < 3750; ++i) {
            const vec2 p{shells.uniform(119.f, 159.f), shells.uniform(-127.f, -87.f)};
            const float h = terrain(p);
            if (h < 0.145f || h > 0.96f) continue;
            const float r = 0.009f + 0.073f * std::pow(shells.uniform(), 5.f);
            const vec3 size(r * 1.33f, r * shells.uniform(0.36f, 0.8f), r);
            const auto hue = glm::mix(vec3(0.07f, 0.041f, 0.022f), vec3(0.83f, 0.77f, 0.69f), shells.uniform());
            append(wash, chips[shells.next() % chips.size()], placed({p.x, h, p.y}, size, shells.uniform(0, 6.28f)),
                   hue);
        }
        // Broken ribbons of wrack from the previous wash. Let the moving
        // swash cover the lowest fragments. Keep the dry sand between runs.
        Random litter{55478u};
        for (int i = 0; i < 6700; ++i) {
            const vec2 p{litter.uniform(103, 159), litter.uniform(-131, -85)};
            const float h = terrain(p);
            if (h < -0.084f || h > 0.257f) continue;
            const float line = 0.098f + 0.103f * (valueNoise(p * 0.58f) - 0.5f);
            if (std::abs(h - line) > litter.uniform(0.019f, 0.111f) || valueNoise(p * 1.13f) < 0.36f) continue;
            const vec2 grad{terrain(p + vec2(0.27f, 0)) - h, terrain(p + vec2(0, 0.27f)) - h};
            const float a = std::atan2(grad.x, grad.y);
            const vec2 along{std::cos(a), -std::sin(a)};
            const int count = 2 + int(litter.next() % 9);
            for (int j = 0; j < count; ++j) {
                const vec2 q = p + along * litter.uniform(-0.39f, 0.39f) +
                               vec2(litter.uniform(-0.069f, 0.069f), litter.uniform(-0.069f, 0.069f));
                const float r = litter.uniform(0.008f, 0.027f);
                const vec3 hue = glm::mix(vec3(0.041f, 0.036f, 0.019f), vec3(0.27f, 0.205f, 0.046f), litter.uniform());
                append(wash, chips[litter.next() % chips.size()],
                       placed({q.x, terrain(q) + 0.004f, q.y}, {r * litter.uniform(1.13f, 4.7f), 0.007f, r},
                              a + litter.uniform(-1.26f, 1.26f)),
                       hue);
            }
        }
        const auto debris = coastalSurface(scene, wash, "shell grit");
        if (!debris) return Error{debris.error()};
        // Chips of one to eight centimetres. From 90 m off the beach the largest cover less than a pixel.
        m_balconies.push_back({scene.addInstance({.mesh = *debris,
                                                  .material = scene.addMaterial({.roughness = 0.93f, .name = "shell grit"})}),
                               {132.f, 0.3f, -108.f},
                               120.f});
        Random dune{0x8981f940u};
        // Bleached limbs settle almost parallel to the high-water mark.
        // Sample along each limb so its forks rest on uneven sand.
        island::Plant drift;
        for (int i = 0; i < 520; ++i) {
            const vec2 p{dune.uniform(105, 161), dune.uniform(-129, -91)};
            const float h = terrain(p);
            if (h < 0.31f || h > 0.52f || valueNoise(p / 6.f) < 0.56f) continue;
            const auto v = vec2(terrain(p + vec2(0, 0.9f)) - h, h - terrain(p + vec2(0.9f, 0)));
            if (glm::dot(v, v) < 0.0004f) continue;
            const auto axis = glm::normalize(v) * dune.uniform(0.34f, 1.26f);
            const auto side = vec2(-axis.y, axis.x);
            const auto sand = [&terrain](vec2 q, float y) { return vec3(q.x, terrain(q) + y, q.y); };
            const vec3 hue = vec3(0.29f, 0.21f, 0.125f) * dune.uniform(0.31f, 1.18f);
            const float k = shells.uniform(0.39f, 0.84f);
            auto prev = sand(p - axis, 0.004f);
            for (int j = 1; j <= 7; ++j) {
                const float f = j / 7.f;
                const auto point =
                    sand(p + axis * (2 * f - 1) + side * (0.1f * std::sin(f * 6.f) + shells.uniform(-0.027f, 0.027f)),
                         0.006f + 0.026f * std::sin(3.14f * f));
                const float r = k * (0.055f - 0.048f * f);
                drift.branch(prev, point, r + 0.007f * k, r, hue * shells.uniform(0.63f, 1.08f), 6);
                if (j == 3 || j == 5) {
                    const auto tip = sand(p + axis * (2 * f - 0.81f) + side * shells.uniform(0.16f, 0.37f),
                                          shells.uniform(0.02f, 0.084f));
                    drift.branch(point, tip, r * 0.7f, 0.003f, hue, 4);
                }
                prev = point;
            }
        }
        if (!drift.stem.indices.empty()) {
            const auto snags = coastalSurface(scene, drift.stem, "driftwood");
            if (!snags) return Error{snags.error()};
            scene.addInstance(
                {.mesh = *snags, .material = scene.addMaterial({.roughness = 0.93f, .name = "driftwood"})});
        }
        for (const auto& bluff : bluffs) {
            if (bluff.rock.indices.empty()) continue;
            const auto part = staticScenery(scene, bluff.rock, m_clusterPilot);
            if (!part) return Error{part.error()};
            m_bed.push_back(scene.addInstance({.mesh = *part, .material = stone, .waterBed = true}));
        }
        return {};
    }

    void setCruiser(bool on) { selectBoat(on ? Vessel::Cruiser : Vessel::Bowrider); }
    void selectBoat(Vessel next) {
        if (m_harbour) {
            // Direct model setters position the camera immediately. Only the
            // interactive fleet selector should lock the controls for a flight.
            switchHarbour(next == Vessel::Bowrider ? 5 : next == Vessel::Yacht ? 6 : 0, Boarding::Cut);
            return;
        }
        if (m_craft) {
            const bool helm = m_helm;
            const bool running = m_sail;
            const auto position = m_boat.position;
            const auto yaw = m_boat.yaw;
            setSail(false);
            leaveCraft();
            m_boat.position = position;
            m_boat.yaw = yaw;
            m_boat.height = waterAt(position) + .02f;
            if (running) setSail(true);
            setLamps(m_lampsOn);
            m_helm = helm;
            m_cruiseIndex = next == Vessel::Bowrider ? 5 : next == Vessel::Yacht ? 6 : 0;
        }
        if (next == m_model) return;
        if (m_strategy) {
            m_strategy->selectBoat(next);
            return;
        }
        const bool on = next == Vessel::Cruiser;
        const bool atHelm = m_helm;
        const bool wasFollowing = m_follow;
        // Switching models while running changes the displacement and the inertia.
        const auto old = m_boat;
        const bool running = m_sail;
        const bool replaceWreck = capsized();
        const auto throttle = m_throttle, rudder = m_rudder;
        JPH::Vec3 velocity = JPH::Vec3::sZero(), spin = JPH::Vec3::sZero();
        JPH::Quat rotation = JPH::Quat::sIdentity();
        if (running) {
            rotation = m_world->bodies().GetRotation(m_hull);
            velocity = m_world->bodies().GetLinearVelocity(m_hull);
            spin = m_world->bodies().GetAngularVelocity(m_hull);
            setSail(false);
        }
        const bool docked = !running && m_boat.position == mooring();

        m_yachtRide = {};
        m_model = next;
        m_cruiser = on;
        (void)m_scene->setParticles(m_froth, frothDesc());
        m_boat = old;
        m_boat.halfLength = on ? 4.5f : kBoatLength * 0.36f;
        m_boat.halfWidth = on ? 1.34f : kBoatBeam * 0.6f;

        if (isYacht()) {
            m_boat.halfLength = 15.8f;
            m_boat.halfWidth = 3.04f;
        }
        if (docked) {
            m_boat.position = mooring();
            m_boat.yaw = isYacht() ? glm::radians(kYachtYaw) : kMooredYaw;
        }
        if (replaceWreck) {
            // A replacement launches at the surface without the wreck's attitude or momentum.
            m_boat.height = waterAt(m_boat.position) + 0.02f;
            setSail(true);
        } else if (running) {
            setSail(true);
            if (isYacht()) {
                // Keep way and heading, without importing a launch's pitch or heave.
                velocity.SetY(0);
                spin = JPH::Vec3(0, spin.GetY(), 0);
            } else
                m_world->bodies().SetRotation(m_hull, rotation, JPH::EActivation::Activate);
            m_world->bodies().SetLinearAndAngularVelocity(m_hull, velocity, spin);
            readHull(1.0f);
            m_throttle = throttle;
            m_rudder = rudder;
        }
        bowSpray().reset(*m_scene);
        resetPropWash();
        showLaunch(next == Vessel::Bowrider);
        if (!on) hideCruiserModules();
        for (auto id : {m_froth, m_crestSpray, m_bubbles, m_anchorDrops}) m_scene->setParticlesVisible(id, false);
        for (auto wake : {m_wake, m_cruiserWake, m_yachtWake}) m_scene->setWake(wake, {}, {0, -1}, 0);
        m_helm = atHelm;
        m_follow = wasFollowing;
        if (m_helm)
            chaseView();
        else if (m_follow)
            sternView();
        setLamps(m_lampsOn);
        m_trailTime = -1;
    }

    void launch(glm::vec2 at, float yaw, Vessel vessel = Vessel::Cruiser) {
        selectBoat(vessel);
        m_boat.position = at;
        m_boat.yaw = glm::radians(yaw);
        evaluateWaves();
        place(m_boat, isYacht() ? &m_yachtRide : nullptr);
        setSail(true);
        m_throttle = 1;
        m_follow = true;
    }

    void followBoat(bool follow) {
        if (!follow && m_riderView) chaseView();
        m_follow = follow;
    }

    void sternView() {
        if (m_riderView) chaseView();
        m_follow = true;
        camera.distance = isYacht() ? 49.f : m_cruiser ? 12.25f : 7.0f;
        camera.pitch = glm::radians(7.f);
        camera.yaw = m_boat.yaw - glm::radians(16.f);
    }

    void waterfront(bool close = false) {
        setSail(false);
        m_minute = -1;
        m_freeze = m_night = false;
        m_clouds = true;
        m_elevation = close ? 38.f : 52.f;
        m_azimuth = close ? 39.f : 97.f;
        m_beforeStorm.reset();
        const auto& night = DepartureWeather::profiles[DepartureWeather::Night];
        m_sea = waterfrontSea(night.sea);
        if (settings.water == Water::Off) settings.water = Water::Medium;
        applySea();
        setSky(night.sky);
        setLamps(false);
        setCruiser(!close);
        m_boat.position = mooring();
        m_boat.yaw = kMooredYaw;
        setView(View::Island);
        if (close) {
            camera.target = {kMooring.x, 0.85f, kMooring.y};
            settings.shadowDistance = 60.f;
            camera.distance = 8.7f;
            camera.pitch = glm::radians(22.f);
            camera.yaw = glm::radians(133.f);
        }
    }

    void waterOrbitLimits() {
        camera.minDistance = 1.5f;
        camera.maxDistance = 3000.f;
        camera.minPitch = glm::radians(-80.f); // under the water, looking up
    }

    float helmHeight() const {
        if (m_craft.type == FleetBoat::Thunder) return 1.24f;
        if (m_craft.type == FleetBoat::Squall) return 1.6f;
        if (m_craft.harbourHull()) return 1.55f;
        if (m_craft.type == FleetBoat::Spark) return .55f;
        // Zooming below the mast brings the cockpit back into the centre.
        if (m_craft.rigged()) return 1.06f + 2.84f * glm::smoothstep(8.f, 16.f, camera.distance);
        return isYacht() ? 5.f : m_cruiser ? 1.58f : 1.f;
    }
    void chaseView(bool cut = true) {
        m_riderView = 0;
        camera.minFovX = OrbitCamera{}.minFovX;
        camera.focusFar = false;
        camera.up = {0, 1, 0};
        m_follow = true;
        waterOrbitLimits();
        camera.distance = m_craft.rigged()                   ? 16.f
                          : m_craft.type == FleetBoat::Spark ? 5.7f
                          : m_craft.type == FleetBoat::Thunder ? 19.f
                          : m_craft.harbourHull()            ? 13.f
                          : m_craft.type == FleetBoat::Squall  ? 15.5f
                          : m_craft                          ? 10.f
                          : isYacht()                        ? 55.f
                          : m_cruiser && m_harbour           ? 18.5f
                          : m_cruiser                        ? 14.8f
                                                             : 8.6f;
        camera.pitch = glm::radians(14.f);
        camera.fovY = glm::radians(43.f);
        camera.yaw = m_boat.yaw;
        camera.target = {m_boat.position.x, m_desc.level + m_boat.height + helmHeight(), m_boat.position.y};
        m_lastView = camera;
        m_freeLook = m_runView = m_turnView = m_boostView = 0;
        cameraCut = cut;
    }

    void riderView(int mode) {
        if (!mode) {
            if (m_riderView) chaseView();
            return;
        }
        m_riderView = mode;
        m_deckLook = {};
        m_deckCamera = {};
        m_follow = true;
        cameraCut = true;
        updateRiderView();
    }

    // The driver's eyes, behind whatever steers the boat. They ride with the deck: the force sample and the rendered
    // eye follow the same station.
    std::optional<DeckCamera::Mount> riderMount() const {
        const auto seat = riderSeat();
        if (!seat.driver) return std::nullopt;
        return helmViews()[seat.station - 1].driver;
    }

    // Only the hand turns this view. It keeps the true bank, including when counter-steering or taking a wave abeam.
    void overviewFrom(const glm::mat4& pose, const Overview& view) {
        const auto eye = glm::vec3(pose * glm::vec4(view.eye, 1));
        const float down = glm::radians(view.down) + m_deckLook.angle.y;
        const float turn = m_deckLook.angle.x;
        const auto look = glm::mat3(pose) * glm::vec3(std::sin(turn) * std::cos(down), -std::sin(down),
                                                       -std::cos(turn) * std::cos(down));
        camera.yaw = std::atan2(-look.x, -look.z);
        camera.pitch = std::atan2(-look.y, std::hypot(look.x, look.z));
        camera.up = glm::vec3(pose[1]);
        camera.distance = 1.5f;
        camera.fovY = glm::radians(view.field);
        camera.target = eye + look * camera.distance;
    }

    void updateRiderView() {
        if (const auto mount = riderMount()) {
            m_deckCamera.apply(*mount, camera, m_boat.transform, m_deckLook.angle);
            m_lastView = camera;
            return;
        }
        const auto& pose = m_boat.transform;
        const auto seat = riderSeat();
        if (!seat.station) return;
        auto view = helmViews()[seat.station - 1].overview;
        if (m_craft.type == FleetBoat::Thunder) {
            m_boostView = m_craft.boost * glm::smoothstep(12.f, 43.f, m_boatSpeed);
            view.field += 8.f * m_boostView;
        }
        overviewFrom(pose, view);
        m_lastView = camera;
    }

    // Keep only the highest point in each metre of the fixed pier geometry.
    std::vector<glm::vec3> m_quaySamples;
    std::vector<island::Obstacle> m_quayBuildings;
    void samplePier(const Pier& pier, const glm::mat4& transform) {
        std::map<std::pair<int, int>, float> tops;
        for (const auto& v : pier.mesh.vertices) {
            const auto p = transform * glm::vec4(v.position, 1.f);
            if (p.y <= 0.f) continue;
            auto& top = tops[{int(std::floor(p.x)), int(std::floor(p.z))}];
            top = std::max(top, p.y);
        }
        for (const auto& [cell, top] : tops) m_quaySamples.emplace_back(cell.first + 0.5f, top, cell.second + 0.5f);
    }

    // The side of a ship between the boat and the eye: the camera comes up close at once and draws back at leisure.
    float m_shipRoom = 1;
    void clearShips(float dt) {
        if (!m_survey) return;
        camera.clearanceReach = 1;
        const float share = m_ships.free(camera.target, camera.eye(), .45f);
        const float want = share < 1 ? std::max(.12f, share) : 1.f;
        m_shipRoom = cameraCut ? want : glm::mix(m_shipRoom, want, 1.f - std::exp(-dt * (want < m_shipRoom ? 16.f : 1.6f)));
        camera.clearanceReach = m_shipRoom;
    }

    void clearQuay() {
        const glm::vec2 axis(std::sin(camera.yaw), std::cos(camera.yaw));
        const glm::vec2 side(axis.y, -axis.x);
        const glm::vec2 origin(camera.target.x, camera.target.z);
        const float reach = camera.distance;
        const float beam = hullSpec().half.x;
        const float water = m_desc.level + m_boat.height;
        // Protect the sightline to the waterline. Feather the sides and both ends
        // of the corridor so the view returns continuously as the player orbits.
        const auto protect = [&](glm::vec3 p, glm::vec2 half, float overlap = 1.f) {
            const auto delta = glm::vec2(p.x, p.z) - origin;
            const float along = glm::dot(delta, axis) - glm::dot(glm::abs(axis), half);
            const float fade = std::max(3.f, reach * 0.18f);
            if (along <= 0.f || along >= reach + fade) return;
            const float lateral = std::abs(glm::dot(delta, side)) - glm::dot(glm::abs(side), half);
            const float width = 1.f + beam * std::max(0.f, 1.f - along / reach);
            if (lateral >= width + fade) return;
            const float weight = overlap * glm::smoothstep(0.f, beam, along) *
                                 (1.f - glm::smoothstep(reach, reach + fade, along)) *
                                 (1.f - glm::smoothstep(width, width + fade, lateral));
            const float slope = (p.y + 0.35f - water) / std::max(beam, along) - (camera.target.y - water) / reach;
            const float limit = std::min(glm::radians(35.f), std::atan(slope));
            camera.clearancePitch = std::max(camera.clearancePitch, glm::mix(camera.pitch, limit, weight));
        };
        for (auto p : m_quaySamples) protect(p, glm::vec2(0));
        // The longer yacht orbit can reach through the houses and trees behind the quay.
        for (const auto& box : m_quayBuildings)
            protect(box.centre + glm::vec3(0, box.half.y, 0), {box.half.x, box.half.z});
        for (const auto& tree : m_trees) {
            // A short orbit can pass under the overhanging leaves without crossing the trunk.
            const auto delta = glm::vec2(tree.crown.x, tree.crown.z) - origin;
            if (glm::dot(delta, delta) >= reach * reach) continue;
            const float overlap = glm::smoothstep(0.f, 4.f, reach - glm::length(delta));
            protect(tree.crown + glm::vec3(0, 3, 0), glm::vec2(3), overlap);
        }
    }

    void collectStreets(const island::Waterfront& town) {
        using namespace glm;
        const float h = island::grade;
        auto& blocks = m_road.blocks;
        // A flat road bed through the gridded quarter, then short stretches
        // following the same island axis as the three avenues.
        blocks.push_back({{0, h + .039f - .5f, 2}, {99, .5f, 93}});
        for (int z = 95; z < 1115; z += 20)
            blocks.push_back({{island::axisAt(z + 10.f), h + .053f - .5f, z + 10.f}, {100, .5f, 10.01f}});
        // Planning clearances also include porches, foliage and empty space under
        // wires. Use only visible masonry, posts and raised sidewalk surfaces.
        for (const auto* mesh : {&town.walls, &town.plaster, &town.siding, &town.paving, &town.poles, &town.facades}) {
            for (std::size_t i = 0; i < mesh->indices.size(); i += 3) {
                const auto& v = mesh->vertices[mesh->indices[i]];
                vec3 a = v.position, b = mesh->vertices[mesh->indices[i + 1]].position,
                     c = mesh->vertices[mesh->indices[i + 2]].position;
                const float lo = std::min({a.y, b.y, c.y}), hi = std::max({a.y, b.y, c.y});
                if (lo > h + 1.46f || hi < h + .06f) continue;
                vec3 n = cross(b - a, c - a);
                if (mesh == &town.walls && v.color.a == float(island::Waterfront::Finish::Sidewalk) / 8.f &&
                    hi < h + .23f) {
                    if (std::abs(n.y) < 1e-5f) continue;
                    if (n.y < 0) std::swap(b, c);
                } else {
                    if (hi < h + .25f || hi - lo < .15f || dot(n, n) < .0144f || n.y * n.y > .12f * dot(n, n)) continue;
                    if (dot(n, v.normal) < 0) std::swap(b, c);
                }
                m_road.surfaces.push_back({a, b, c});
            }
        }
    }
    void startDrive() {
        m_driveInput = {};
        m_car = std::make_unique<Fastback>(m_jobs, m_road, glm::vec3(9.92f, island::grade + .039f, -65.f));
        m_fastback.load(*m_scans);
        m_follow = false;
    }
    void leaveDrive() {
        if (!m_car) return;
        m_fastback.unload(*m_scans);
        m_car.reset();
        m_hood = false;
        camera.up = {0, 1, 0};
    }
    void driveView(bool hood) {
        m_hood = hood;
        camera.up = {0, 1, 0};
        camera.fovY = glm::radians(hood ? 70.f : 54.f);
        camera.distance = hood ? 2.f : 7.3f;
        camera.pitch = glm::radians(11.f);
        auto forward = m_car->read().pose[2];
        camera.yaw = std::atan2(-forward.x, -forward.z);
        m_freeLook = 0;
        m_lastView = camera;
        cameraCut = true;
        updateDrive(0);
    }
    void updateDrive(float dt) {
        m_car->update(dt, m_driveInput);
        if (m_car->read().pose[3].y < -.5f) {
            startDrive();
            driveView(false);
            return;
        }
        const auto& car = m_car->read();
        m_fastback.place(*m_scans, car, cameraCut);
        if (m_hood) {
            auto eye = glm::vec3(car.pose * glm::vec4(.27f, 1.22f, 1.01f, 1));
            auto look = glm::normalize(glm::mat3(car.pose) * glm::vec3(0, -.075f, 1));
            camera.yaw = std::atan2(-look.x, -look.z);
            camera.pitch = -std::asin(look.y);
            camera.up = glm::vec3(car.pose[1]);
            camera.target = eye + look * camera.distance;
        } else {
            if (camera.yaw != m_lastView.yaw || camera.pitch != m_lastView.pitch)
                m_freeLook = 1.6f;
            else if (car.speed > .6f)
                m_freeLook = std::max(0.f, m_freeLook - dt);
            if (m_freeLook <= 0) {
                const auto f = car.pose[2];
                const float yaw = std::atan2(-f.x, -f.z);
                camera.yaw += std::remainder(yaw - camera.yaw, glm::radians(360.f)) * (1 - std::exp(-6.f * dt));
                camera.pitch = glm::mix(camera.pitch, glm::radians(11.f), 1 - std::exp(-3.f * dt));
            }
            camera.clearancePitch = 0;
            camera.target = glm::vec3(car.pose[3]) + glm::vec3(0, 1.0f, 0);
        }
        m_lastView = camera;
    }
    void driveDisplay(const hud::Readout& d, bool mobile) const {
        using namespace hud;
        const auto& car = m_car->read();
        const auto color = car.braking || car.rpm > 6650 ? danger : sea;
        d.label(-21, -25, 40, paper, std::format("{:.0f}", car.speed * 3.6f), 1);
        d.label(-14, -20, 17, sea, "KM/H", 0);
        d.label(102, -25, 27, color, car.gear < 0 ? "R" : car.gear == 0 ? "N" : std::to_string(car.gear), 1);
        d.lane(-96, -1, 198, car.rpm / 7500.f, color);
        if (m_detailHud) d.label(0, -59, 16, paper, std::format("{} rpm", int(std::round(car.rpm / 10)) * 10));
        if (!mobile && car.speed < .5f)
            d.label(0, m_detailHud ? -83 : -59, 15.5f, paper, "W S   Drive     Space   Brake");
    }

    void startFlight() {
        m_plane = {};
        m_airCoat = {};
        m_dials.reset();
        m_plane.parkEngine();
        m_planeReady = false;
        m_follow = true;
        addAircraft();
    }
    void addAircraft() {
        m_vapour.clear(*m_scene);
        // Saltwind exports the same rig at each distance. Warm the smaller
        // meshes once so an orbit never queues another decode or upload.
        static constexpr std::array paths{"aircraft/Cay172Flight.qmodel", "aircraft/Cay172Flight-lod1.qmodel",
                                          "aircraft/Cay172Flight-lod2.qmodel", "aircraft/Cay172Flight-lod3.qmodel"};
        m_planeLod = 0;
        m_planeReady = false;
        for (std::size_t i = 0; i < paths.size(); ++i)
            m_aircraft[i] = m_scans->addModel(m_scans->loadModel(paths[i], i ? .5f : 1.f),
                                             m_plane.pose(m_desc.level), false);
        for (auto& id : m_aircraftLights) id = m_scene->addLight({.intensity = 0.f});
        for (int i = 0; i < 2; ++i) {
            m_aircraftWakes[i] = m_scene->addWake(
                {.halfLength = 1.65f, .halfWidth = .35f, .draft = .125f, .foam = .94f, .planing = .35f});
            m_aircraftWakes[i + 2] =
                m_scene->addWake({.halfLength = .65f, .halfWidth = .24f, .draft = .068f, .foam = .62f});
        }
    }
    Result<void> initPropeller(Context& c, Scene& s) {
        auto bytes = fs::readAsset("aircraft/Cay172-Shutter.qmodel");
        if (!bytes) return Error{bytes.error()};
        auto model = assets::readModel(*bytes);
        if (!model) return Error{model.error()};
        if (model->meshes.size() != 1 || model->meshes.front().lods.empty())
            return Error{"Invalid Cay 172 shutter mesh"};
        const auto& mesh = model->meshes.front();
        std::vector<Vertex> vertices;
        vertices.reserve(mesh.vertices.size());
        for (const auto& v : mesh.vertices)
            vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
        const auto& lod = mesh.lods.front();
        auto id = s.addMesh({vertices, std::span(mesh.indices).subspan(lod.firstIndex, lod.indexCount), "Cay shutter"});
        if (!id) return Error{id.error()};
        // Most of the scene shows through the spinning blades. Give Quench their low mean opacity
        // so the background keeps its own motion vectors. cayprop.hlsl computes the actual exposure.
        const auto mat = s.addMaterial({.surface = c.cayProp, .baseColor = {1, 1, 1, .15f}, .blend = BlendMode::AlphaBlend,
                                        .doubleSided = true, .shadows = ShadowMode::None, .name = "Cay blades"});
        m_propellerExposure = s.addInstance({.mesh = *id, .material = mat, .visible = false, .castsShadows = false});
        return {};
    }
    void leaveFlight() {
        m_vapour.clear(*m_scene);
        m_scene->setVisible(m_propellerExposure, false);
        for (auto id : m_aircraft)
            if (id) m_scans->removeModel(id);
        m_aircraft = {};
        for (auto& id : m_aircraftLights) {
            if (id) m_scene->removeLight(id);
            id = {};
        }
        for (auto& id : m_aircraftWakes) {
            if (id) m_scene->removeWake(id);
            id = {};
        }
        m_planeReady = m_cockpit = m_follow = false;
        camera.up = {0, 1, 0};
    }
    void resetStrategyPlane() {
        m_vapour.clear(*m_scene);
        const auto position = strategy::refloatPlane(m_plane.pos, archipelago());
        m_plane = {};
        m_dials.reset();
        m_plane.pos = position;
        m_strategy->air = {};
    }
    // From chase through the pilot's eyes and the overview between the seats, as at every helm.
    void nextPlaneView() { planeView(!m_cockpit || !m_cabinOverview, m_cockpit); }
    void planeView(bool cockpit, bool overview = false) {
        waterOrbitLimits();
        m_deckLook = {};
        m_cockpit = cockpit;
        m_cabinOverview = cockpit && overview;
        camera.up = {0, 1, 0};
        camera.fovY = glm::radians(cockpit ? DeckCamera::eyeFov : 46.f);
        camera.distance = cockpit ? 2.f : 17.f;
        camera.pitch = glm::radians(12.f);
        camera.yaw = m_plane.yaw + glm::radians(180.f);
        m_freeLook = 0;
        m_lastView = camera;
        cameraCut = true;
    }
    void updateAircraftLights(const glm::mat4& pose) {
        // Local lens centres from floatplane.py in glTF coordinates (+X port, +Z forward).
        const auto at = [&](glm::vec3 p) { return glm::vec3(pose * glm::vec4(p, 1)); };
        const auto axes = glm::mat3(pose);
        const float phase = float(std::fmod(m_clock, 1.2));
        const float beacon = 1.f - glm::smoothstep(.02f, .16f, std::abs(phase - .3f));
        const bool flash = phase >= .8f && phase < .9f;
        // The small luminous sleeves sit inside the lenses between flashes.
        m_scene->setLight(m_aircraftLights[0], {.type = LightType::Tube,
                                               .color = {1, .008f, .002f},
                                               .intensity = 65.f * beacon,
                                               .position = at({0, 3.177f, -5.136f}),
                                               .range = 1.6f,
                                               .castsShadows = false,
                                               .size = {.018f, beacon > 0 ? .042f : .01f},
                                               .tangent = axes[1]});
        for (int i = 0; i < 2; ++i) {
            const glm::vec4 lens{i ? -5.43f : 5.43f, 2.416f, .034f, 1};
            const auto tip = pose * m_plane.wings.transform(lens.x);
            m_scene->setLight(m_aircraftLights[i + 1], {.type = LightType::Tube,
                                                       .color = {.81f, .92f, 1.f},
                                                       .intensity = flash ? 135.f : 0.f,
                                                       .position = glm::vec3(tip * lens),
                                                       .range = 1.8f,
                                                       .castsShadows = false,
                                                       .size = {.03f, flash ? .033f : .006f},
                                                       .tangent = glm::vec3(tip[0])});
        }
        // One beam for the paired landing and taxi reflectors on the left wing.
        const glm::vec4 lamp{4.124f, 2.425f, .59f, 1};
        const auto wing = pose * m_plane.wings.transform(lamp.x);
        m_scene->setLight(m_aircraftLights[3], {.type = LightType::Spot,
                                               .color = {1.f, .83f, .57f},
                                               .intensity = m_lampsOn ? 460.f : 0.f,
                                               .position = glm::vec3(wing * lamp),
                                               .direction = glm::normalize(glm::vec3(wing[2] - .095f * wing[1])),
                                               .range = 55.f,
                                               .innerAngle = .105f,
                                               .outerAngle = .28f,
                                               .castsShadows = false});
        // Skylight bouncing off the pale upholstery, then a dim warm panel light after dusk.
        const float daylight = m_night ? 0.f : glm::smoothstep(-6.f, 18.f, m_elevation);
        m_scene->setLight(m_aircraftLights[4], {.type = LightType::Spot,
                                               .color = glm::mix(kWarmLight, glm::vec3(1.f, .96f, .9f), daylight),
                                               .intensity = m_cockpit ? .72f + 1.65f * daylight : 0.f,
                                               .position = at({0, 1.94f, .09f}),
                                               .direction = glm::normalize(axes[2] - .48f * axes[1]),
                                               .range = .94f,
                                               .innerAngle = .57f,
                                               .outerAngle = .94f,
                                               .castsShadows = false});
    }

    bool filmingPlane() const {
#ifdef CRUISER_STUDIO
        return m_director.duo();
#else
        return false;
#endif
    }

    int flightDetail(glm::vec3 centre) const {
        if (m_cockpit && flying()) return 0;
        // Half of the view height in metres at the airframe. Use a dead band
        // for waves and let a camera cut jump straight to the desired level.
        constexpr std::array limits{5.5f, 18.f, 48.f};
        const float span = glm::distance(camera.eye(), centre) * std::tan(.5f * camera.fovY);
        int level = 0;
        for (float limit : limits) {
            if (span < limit * (m_planeLod > level ? .9f : 1.1f)) break;
            ++level;
        }
        return level;
    }

    // rest: the height at which the ground or the water carries it.
    void strikeBay(CayFlight& f, const CayFlight& before, float rest, float dt) {
        if (!f.grounded) {
            m_planeStruck = m_bayBodies && m_bayBodies->strikes(f.pose(0), m_yard, m_docks, [this](glm::vec3 at) { return m_ships.hits(at); });
            if (!m_planeStruck) return;
            f.pos = before.pos;
            f.stop(before.altitude);
            m_planeFall = 0;
        }
        if (!m_planeStruck || f.altitude <= rest) return;
        m_planeFall += 9.81f * dt;
        f.altitude = std::max(rest, f.altitude - m_planeFall * dt);
    }

    void updateFlight(float dt) {
        auto& f = m_plane;
#ifdef CRUISER_STUDIO
        const int desired = 0;
#else
        const int desired = flightDetail(glm::vec3(f.pose(m_desc.level)[3]));
#endif
        const int previous = m_planeLod;
        if (!m_planeReady || desired != previous) {
            const auto& next = m_scans->model(m_aircraft[desired]);
            if (next.ready() && !next->parts().empty() && next->skins().size() == 1 &&
                std::ranges::all_of(next->textures(), [](const auto& map) { return map.ready(); }) &&
                m_rig.animate(f, m_dials, next->skins()[0])) {
                if (m_planeReady) m_scans->setVisible(m_aircraft[previous], false);
                m_planeLod = desired;
                m_planeReady = true;
                m_scans->setVisible(m_aircraft[desired], true);
            }
        }
        const auto id = m_aircraft[m_planeLod];
        const auto& model = m_scans->model(id);
        const glm::vec2 along = f.forward(), port{along.y, -along.x};
        const auto at = [&](float x, float z) { return waterAt(f.pos + x * port + z * along); };
        const float bow = at(0, 1.35f), stern = at(0, -1.35f), left = at(1.08f, 0), right = at(-1.08f, 0);
        const float surface = .25f * (bow + stern + left + right);
        // A brief skim may start and finish between rendered frames. Submit the
        // deepest contact per source this frame and let the wake map decay on its own.
        auto hits = f.contacts;
        if (m_harbour && !flying() && !onPatrol() && !filmingPlane()) {
            f.altitude = surface;
            f.pitch = std::atan((bow - stern) / 2.7f);
            f.bank = std::atan((left - right) / 2.16f);
            f.alignFloats();
        }
        if (m_planeReady && dt > 0) {
            hits = {};
            const CayFlight before = f;
            const int steps = std::max(1, int(std::ceil(dt * 120.f)));
            const float slope = std::atan((bow - stern) / 2.7f), crossSlope = std::atan((left - right) / 2.16f);
            const float cloud = f.afloat || f.grounded ? 0.f
                : flightCloud(m_weather, f.centre(m_desc.level), marineSky(), stormSky());
            for (int i = 0; i < steps; ++i) {
                if (m_strategy && !m_strategy->flying())
                    m_strategy->air.steer(f, &m_strategy->pilots[int(Vessel::Cruiser)].soundings());
                const auto gust = cloudGust(m_weather, f.centre(m_desc.level), glm::mat3_cast(f.attitude)[0], cloud);
                f.step(dt / steps, surface, slope, crossSlope, [this](glm::vec2 p) { return waterAt(p); }, gust);
                for (std::size_t j = 0; j < hits.size(); ++j) {
                    // The deepest point can come after the floats have arrested the descent.
                    const float sink = std::max(hits[j].sink, f.contacts[j].sink);
                    if (f.contacts[j].depth > hits[j].depth) hits[j] = f.contacts[j];
                    hits[j].sink = sink;
                }
            }
            const float floor = bottomAt(f.pos) - m_desc.level;
            if (floor > -.03f && f.altitude < floor + .24f) f.stop(floor + .24f);
            strikeBay(f, before, std::max(floor + .24f, surface), dt);
            // Estimate humidity from the local rain below the cloud and mist inside it.
            const float damp = f.afloat || f.grounded ? 0.f : std::max(cloud, std::min(1.f, 2.f * aircraftRain()));
            m_vapour.step(*m_scene, f, f.pose(m_desc.level), damp, dt);
        }
        m_soundContacts = hits;
        const auto station = m_strategy ? m_boat.position
                             : m_isles  ? mooring()
                                        : glm::vec2(m_saltbayBase.x, m_saltbayBase.z);
        m_dials.update(f, dt, station - f.pos, float(timeOfDay()), m_clock);
        const glm::mat4 pose = f.pose(m_desc.level);
        if (cameraCut) m_pilotHead.primed = false;
        m_pilotHead.step(f, windAt(glm::vec3(pose * glm::vec4(0, 2, 0, 1))), dt);
        if (m_planeReady && !model->skins().empty() && m_rig.animate(f, m_dials, model->skins()[0])) {
            m_scans->setTransform(id, pose, cameraCut || previous != m_planeLod);
            m_scans->setJointPalette(id, 0, m_rig.palette, cameraCut || previous != m_planeLod);
            const float dimmer = m_night ? 1.f : glm::smoothstep(-2.f, 8.f, -m_elevation);
            wetAirframe(dt);
            m_scans->setInstanceColor(id, glm::vec4(1),
                                      CayDials::wet(m_dials.readings(f, openSea(), dimmer), m_airCoat.soaked, m_airCoat.wet,
                                                    m_airCoat.clock, !f.afloat && !f.grounded, m_airGlass));
            m_scene->setVisible(m_propellerExposure, f.spinning());
            if (f.spinning()) {
                // Hold the last exposure on pause. Open immediately on a slow
                // frame and recover gradually to avoid flicker at variable FPS.
                if (dt > 0) m_shutterTime = std::max(dt, m_shutterTime * std::exp(-dt * 5.f));
                const auto pivot = -glm::vec3(model->skins()[0].inverseBindMatrices[CayRig::propeller][3]);
                m_scene->setTransform(m_propellerExposure, glm::translate(pose, pivot));
                m_scene->setInstanceColor(m_propellerExposure, glm::vec4(1), f.propExposure(m_shutterTime));
            }
            updateAircraftLights(pose);
        }
        const glm::vec2 motion(f.velocity.x, f.velocity.z);
        const float waterSpeed = std::min(glm::length(motion), 32.f);
        for (std::size_t i = 0; i < hits.size(); ++i) {
            const auto& hit = hits[i];
            const float wet = std::sqrt(glm::smoothstep(0.f, i < 2 ? .13f : .18f, hit.depth));
            if (strategyFoam() && dt > 0) m_trails.emit(3 + int(i), hit.point, motion, .86f, waterSpeed * wet);
            m_scene->setWake(m_aircraftWakes[i], {hit.point.x, m_desc.level, hit.point.y}, motion, waterSpeed * wet);
        }
        if (!flying() || m_freeFlight) return;
        if (m_cockpit) {
            if (m_cabinOverview)
                overviewFrom(PilotHead::cabin(pose),
                             {PilotHead::overview, PilotHead::overviewDown, PilotHead::overviewField});
            else
                m_pilotHead.apply(camera, pose, m_deckLook.angle);
        } else {
            if (camera.yaw != m_lastView.yaw || camera.pitch != m_lastView.pitch)
                m_freeLook = 2.5f;
            else if (f.speed > 1.f)
                m_freeLook = std::max(0.f, m_freeLook - dt);
            if (m_freeLook <= 0.f) {
                camera.yaw += std::remainder(f.yaw + glm::radians(180.f) - camera.yaw, glm::radians(360.f)) *
                              (1 - std::exp(-4.f * dt));
                camera.pitch = glm::mix(camera.pitch, glm::radians(10.f) - f.pitch * .43f, 1.f - std::exp(-3.f * dt));
            }
            camera.target = f.centre(m_desc.level);
        }
        m_lastView = camera;
    }

    void followCruiser(float dt, float heading) {
        const auto blend = [dt](float rate) { return 1.f - std::exp(-dt * rate); };
        const auto wrap = [](float angle) { return std::remainder(angle, 6.283185307f); };
        // Orbit input is applied before the section update. Hold a manual
        // view at rest and ease behind the boat again only under way.
        const bool moved = camera.yaw != m_lastView.yaw || camera.pitch != m_lastView.pitch;
        if (moved)
            m_freeLook = 1.6f;
        else if (std::abs(m_boatSpeed) > 0.8f)
            m_freeLook = std::max(0.f, m_freeLook - dt);
        const float turn = wrap(m_boat.yaw - heading);
        m_turnView = glm::mix(m_turnView, glm::clamp(turn / std::max(dt, 0.001f), -0.5f, 0.5f), blend(5));
        const float run = glm::smoothstep(0.5f, 11.f, m_boatSpeed);
        const float before = m_runView;
        m_runView = glm::mix(m_runView, run, blend(2.4f));
        // Apply only the change in pullback, preserving the player's manual zoom.
        const float previousBoost = m_boostView;
        const float boost = m_craft.boost * glm::smoothstep(12.f, 43.f, m_boatSpeed);
        m_boostView = glm::mix(m_boostView, boost, blend(3.6f));
        const float pullback = 1.6f * (m_runView - before) + 4.5f * (m_boostView - previousBoost);
        camera.distance = glm::clamp(camera.distance + pullback, camera.minDistance, camera.maxDistance);
        camera.fovY = glm::radians(43.f + 8.f * m_runView + 9.f * m_boostView);
        if (m_freeLook <= 0) {
            const float delta = wrap(m_boat.yaw - camera.yaw);
            camera.yaw = wrap(camera.yaw + delta * blend(std::abs(delta) > 0.45f ? 1.8f : 3.6f));
            // Leave a strip of sky between the radio and the launch. Never
            // change yaw, a manual orbit or the view through the windscreen.
            float pitch = 14.f - 5.f * m_runView;
            if (m_rescue && m_rescue->requested >= 0 && !m_rescue->inbound()) {
                const float t = m_rescue->flareAge();
                const float reveal = glm::smoothstep(-.45f, .4f, t) *
                    glm::smoothstep(0.f, 1.9f, rescue::Mission::flareDuration - t);
                pitch = glm::mix(pitch, 5.f + 2.f * glm::smoothstep(80.f, 240.f, m_rescue->range()), reveal);
            }
            camera.pitch = glm::mix(camera.pitch, glm::radians(pitch), blend(2.4f));
        }
        const float aim = m_boat.yaw + m_turnView * 0.7f;
        const glm::vec2 look = m_boat.position - 1.6f * m_runView * glm::vec2(std::sin(aim), std::cos(aim));
        camera.target = {look.x, glm::mix(camera.target.y, m_desc.level + helmHeight() + m_boat.height, blend(3.2f)),
                         look.y};
        clearQuay();
        clearShips(dt);
        m_lastView = camera;
    }

    // The active hull owns the one dynamic body. Inactive boats retain their
    // own rendering resources and last safe mooring, following the local wave.
    struct ParkedCraft {
        FleetBoat model;
        FleetLights lights;
        double cordTime = 0; // the scene's clock when the Squall's radio lead last swung
    };
    bool m_harbour = false, m_boarded = false;
    HarbourMenu m_harbourMenu;
    harbour::Transfer m_transfer;
    std::array<ParkedCraft, CruiserMenu::routeCount - CruiserMenu::jet> m_parked;
    bool m_warmEngines = false, m_coldBoarding = false;
    void boardEngines() {
        m_resetWaterAudio = true;
        // Estimated 1.25 s to settle at the berth, then 1.25 s to blend in the waves.
        m_berthSettle = m_strategy || m_rescue ? 0.f : 2.5f;
        // A boat left at her berth is shut down, even if the skipper left
        // the key on. Tying up under power and resuming never come through here.
        m_keyOff = !m_warmEngines && !m_rescue && !m_strategy && atIgnition();
        m_coldBoarding = m_keyOff;
        m_startInGear = false;
        m_revs = {};
        m_starters = {};
        if (m_craft.type == FleetBoat::Pilot) m_craft.pilotDrive = {};
    }
    ParkedCraft& parked(int route) { return m_parked[route - CruiserMenu::jet]; }
    std::vector<harbour::Berth> m_moorings;
    std::array<std::optional<harbour::Berth>, CruiserMenu::routeCount> m_madeFast{};
    static bay::Yard::Hull yardHull(int route) {
        using Kind = bay::Yard::Hull;
        return route == 0                     ? Kind::Sport
               : route == CruiserMenu::angler ? Kind::Angler
               : route == CruiserMenu::jet    ? Kind::Jet
                                              : Kind::Bowrider;
    }
    bool madeFast() const { return m_survey && m_harbour && m_sail && m_madeFast[aboard()].has_value(); }

    // Where the boats of the player lie, the one at hand too: no ship comes to a berth that is taken.
    std::vector<bay::Plate> playersBoats() const {
        std::vector<bay::Plate> boats;
        if (m_harbour)
            for (const auto& b : m_moorings) boats.push_back({b.at, b.solid(), glm::radians(b.yaw)});
        if (m_sail) boats.push_back({m_boat.position, {m_boat.halfWidth, m_boat.halfLength}, m_boat.yaw});
        return boats;
    }

    std::optional<harbour::Berth> berthAlongside() const {
        if (!m_survey || !m_harbour || !m_sail || flying() || madeFast() || capsized()) return {};
        auto berth = home(aboard());
        // The sport cruiser's sheer and step overhang her hydrostatic box.
        const auto envelope = bay::Yard::envelope(yardHull(berth.route));
        const auto* port = m_docks.haven(m_boat.position);
        const auto place = port ? port->alongside(m_boat.position, m_boat.yaw, envelope) : std::nullopt;
        const auto target = place ? std::nullopt : m_yard.alongside(m_boat.position, m_boat.yaw, envelope);
        if (!target && !place) return {};
        const auto speed = m_world->bodies().GetLinearVelocity(m_hull);
        if (std::hypot(speed.GetX(), speed.GetZ()) > .95f) return {};
        berth.at = place ? place->at : *target;
        berth.yaw = place ? place->yaw : std::copysign(90.f, std::sin(m_boat.yaw));
        berth.alongside = envelope;
        if (m_ships.covers({berth.at, envelope, glm::radians(berth.yaw)})) return {};
        if (!solo() && !harbour::clearToMoor(berth, homes(), m_moorings)) return {};
        return berth;
    }

    void toggleMooring() {
        if (madeFast())
            m_madeFast[aboard()].reset();
        else if (auto b = berthAlongside())
            m_madeFast[aboard()] = *b;
        else
            return;
        setLamps(m_lampsOn);
    }

    // Gameplay approximation of breast lines and springs. Oppose surge, sway and
    // yaw with a damped spring at the hull. Waves still drive heave, pitch and roll.
    void tendLines() {
        auto& bodies = m_world->bodies();
        const auto& target = *m_madeFast[aboard()];
        const auto p = bodies.GetCenterOfMassPosition(m_hull);
        const auto bow = bodies.GetRotation(m_hull) * JPH::Vec3(0, 0, -1);
        const auto& hull = hullSpec();
        const auto v = bodies.GetLinearVelocity(m_hull);
        const auto d = target.at - glm::vec2(p.GetX(), p.GetZ());
        const float yaw = std::atan2(-bow.GetX(), -bow.GetZ());
        const float angle = std::remainder(glm::radians(target.yaw) - yaw, glm::two_pi<float>());
        const float inertia = hull.mass * (hull.half.x * hull.half.x + hull.half.z * hull.half.z) / 3.f;
        bodies.AddForce(m_hull, hull.mass * JPH::Vec3(2.25f * d.x - 3.f * v.GetX(), 0, 2.25f * d.y - 3.f * v.GetZ()));
        bodies.AddTorque(m_hull,
                         JPH::Vec3(0, inertia * (4.f * angle - 3.f * bodies.GetAngularVelocity(m_hull).GetY()), 0));
    }

    // ---- the wind on her sides

    // At her anchor always, adrift with Boat drift. The rescue has a drift of its own, that of the boat in distress.
    bool windCarries() const {
        return !m_strategy && !m_rescue && !capsized() && (m_current.boat || !m_craft.anchor.stowed());
    }
    const HullWind& windage() const {
        return m_craft     ? FleetBoat::windage(m_craft.type)
               : isYacht() ? HullWind::yacht
               : m_cruiser ? HullWind::sport
                           : HullWind::bowrider;
    }
    void catchWind(const quench::BoatDynamics::Motion& body) {
        if (!windCarries()) return;
        const auto wind = windAt({body.position.x, m_desc.level + 10.f, body.position.z});
        const auto push = windage().push(wind, body.velocity, body.rotation, kHullCentre);
        auto& bodies = m_world->bodies();
        bodies.AddForce(m_hull, JPH::Vec3(push.force.x, push.force.y, push.force.z));
        bodies.AddTorque(m_hull, JPH::Vec3(push.torque.x, push.torque.y, push.torque.z));
    }

    // ---- the anchor of the Squall 33

    static constexpr float kAtAnchor = .12f; // of the throttle: the windlass does the work
    bool hasAnchor() const {
        return hasWheelhouse() && !m_rescue && !capsized() && (!madeFast() || !m_craft.anchor.stowed());
    }
    glm::vec2 bowRoller() const {
        const auto p = m_boat.transform * glm::vec4(AnchorGear::on(AnchorGear::lip), 1);
        return {p.x, p.z};
    }
    float bowDepth() const { return m_desc.level - bottomAt(bowRoller()); }
    // What keeps the anchor on board.
    float m_anchorRefused = 0; // s, for which the display still says why
    AnchorNote anchorNote() const {
        return m_craft.anchor.down                               ? AnchorNote::None
               : std::abs(m_boatSpeed) > AnchorGear::slowEnough ? AnchorNote::Fast
               : !AnchorGear::shallow(bowDepth())                ? AnchorNote::Deep
                                                                 : AnchorNote::None;
    }
    void switchAnchor(bool down) {
        if (m_craft.type != FleetBoat::Squall || (down && madeFast())) return;
        m_anchorRefused = down && anchorNote() != AnchorNote::None ? 3.f : 0.f;
        if (m_anchorRefused <= 0) m_craft.anchor.down = down;
    }
    float anchorAway() const {
        if (!m_craft.anchor.afloat()) return 0;
        const auto a = m_craft.anchor.place();
        return glm::distance(bowRoller(), {a.x, a.z});
    }
    void tendAnchor() {
        auto& gear = m_craft.anchor;
        if (m_craft.type != FleetBoat::Squall || capsized()) return gear.stow();
        auto& bodies = m_world->bodies();
        const auto v3 = [](auto v) { return glm::vec3(float(v.GetX()), float(v.GetY()), float(v.GetZ())); };
        const auto q = bodies.GetRotation(m_hull);
        const glm::vec3 centre = v3(bodies.GetCenterOfMassPosition(m_hull));
        AnchorGear::Body boat{centre, {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}, {}};
        boat.position = boat.place({0, -kHullCentre, 0});
        const auto mouth = boat.place(AnchorGear::on(AnchorGear::lip));
        const auto arm = mouth - centre, spin = v3(bodies.GetAngularVelocity(m_hull));
        boat.velocity = v3(bodies.GetLinearVelocity(m_hull)) + glm::cross(spin, arm);
        // She has jumped to another place.
        if (gear.afloat() && glm::distance(mouth, gear.place()) > 2 * AnchorGear::locker) gear.stow();
        const auto load = gear.step(kTick, boat, seaAt(mouth).height, m_bodyCurrent, [&](glm::vec2 p) { return bottomAt(p); });
        if (gear.stowed()) return;
        const auto torque = glm::cross(arm, load.force);
        bodies.AddForce(m_hull, JPH::Vec3(load.force.x, load.force.y, load.force.z));
        bodies.AddTorque(m_hull, JPH::Vec3(torque.x, torque.y, torque.z));
    }

    // Menu departures have one crewed craft. The yard and the town retain their own visitors.
    bool solo() const { return m_menu && m_menu->menuFleet && !m_strategy && !m_rescue; }
    std::span<const harbour::Berth> homes() const {
        if (m_isles && m_menu && m_menu->menuFleet) {
            return m_menu->archipelagoStart ? harbour::menuKeys : harbour::menuBay;
        }
        if (m_survey) return harbour::greatBay;
        if (m_isles) return harbour::isles;
        return harbour::home;
    }
    harbour::Berth home(int route) const {
        auto b = homes()[harbour::index(route, homes())];
        if (solo() && m_menu->departure) {
            b.at = *m_menu->departure;
            if (m_survey) b.yaw = harbour::bayYaw(b.at, b.yaw);
        }
        return b;
    }
    harbour::Berth& mooringOf(int route) { return m_moorings[harbour::index(route, m_moorings)]; }
    std::vector<JPH::BodyID> m_mooredBodies;
    std::optional<rescue::Mission> m_rescue;
    rescue::Signal m_signal;
    rescue::SearchBeam m_beamMist;
    FleetLights::Beams m_searchCones; // of the boat at hand
    rescue::Sounder m_sounder;
    rescue::VoyageChart m_logbook;
    JPH::BodyID m_distressHull;
    CurrentSettings m_beforeRescue;

    int aboard() const { return home(m_cruiseIndex).route; }

    void clearMooringBodies() {
        m_yard.clearVisitors();
        m_docks.clearVisitors();
        for (auto id : m_mooredBodies) {
            m_world->bodies().RemoveBody(id);
            m_world->bodies().DestroyBody(id);
        }
        m_mooredBodies.clear();
        m_distressHull = {};
    }

    void moor(const harbour::Berth& b, bool drifting) {
        const auto half = b.solid();
        if (b.alongside.x > 0)
            if (auto* port = m_docks.haven(b.at))
                port->visitor(b.at, glm::radians(b.yaw), half);
            else
                m_yard.visitor(b.at, glm::radians(b.yaw), half);
        const bool swings = !m_strategy && m_left[b.route];
        const JPH::BodyCreationSettings moored(
            new JPH::BoxShape(JPH::Vec3(half.x, .68f, half.y)), JPH::RVec3(b.at.x, m_desc.level, b.at.y),
            JPH::Quat::sRotation(JPH::Vec3::sAxisY(), glm::radians(b.yaw)),
            drifting || swings ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static,
            drifting || swings ? PhysicsLayers::kMoving : PhysicsLayers::kStatic);
        m_mooredBodies.push_back(m_world->bodies().CreateAndAddBody(moored, JPH::EActivation::DontActivate));
        if (swings) m_left[b.route]->body = m_mooredBodies.back();
        if (drifting) m_distressHull = m_mooredBodies.back();
    }

    // The strategy chart and Free cruise do not coexist. Only instantiate
    // the three published models while an operation is under way.
    unsigned m_operationMessage = 0;
    static constexpr std::array lifelineRoutes{CruiserMenu::sloop, CruiserMenu::jet, CruiserMenu::tiki};
    static harbour::Berth distressBerth(int i) {
        auto b = harbour::home[harbour::index(lifelineRoutes[i])];
        b.at = strategy::Lifeline::calls[i].position;
        b.yaw = strategy::Lifeline::calls[i].yaw;
        return b;
    }
    void openOperation() {
        std::array<glm::vec2, 3> half;
        for (int i = 0; i < int(lifelineRoutes.size()); ++i) {
            const auto b = distressBerth(i);
            half[i] = b.half;
            auto& dock = m_parked[b.route - CruiserMenu::jet];
            dock.model.load(*m_scans, craftType(b.route));
            if (auto r = dock.lights.load(*m_scene, dock.model.type); !r) log::error("lamps", "{}", r.error());
            moor(b, false);
        }
        m_operationMessage = 0;
        m_strategy->dispatch(half);
    }
    void closeOperation() {
        if (!m_strategy || !m_strategy->mission) return;
        clearMooringBodies();
        for (const auto route : lifelineRoutes) {
            auto& dock = m_parked[route - CruiserMenu::jet];
            dock.lights.unload(*m_scene);
            dock.model.unload(*m_scans);
        }
        m_strategy->mission.reset();
    }

    void mooringBodies() {
        clearMooringBodies();
        if (!m_sail || solo()) return;
        for (const auto& b : m_moorings) {
            if (b.route == aboard() || (b.route == 7 && onPatrol())) continue;
            const bool drifting = m_rescue && b.route == CruiserMenu::pilot;
            moor(b, drifting);
        }
        m_sounder.piers.clear();
        if (!m_rescue) return;

        const auto barrier = [&](glm::vec2 at, float yaw, glm::vec2 half) {
            const JPH::BodyCreationSettings body(
                new JPH::BoxShape(JPH::Vec3(half.x, 1.8f, half.y)), JPH::RVec3(at.x, m_desc.level, at.y),
                JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw), JPH::EMotionType::Static, PhysicsLayers::kStatic);
            m_mooredBodies.push_back(m_world->bodies().CreateAndAddBody(body, JPH::EActivation::DontActivate));
        };
        // Include anchored traffic outside the playable fleet on the way to the bridge.
        for (const auto& a : m_fleet)
            if (a.route < 0) barrier(a.original, a.originalYaw, {a.boat.halfWidth, a.boat.halfLength});
        for (float m = 0.f; m <= Pier::length; m += 3.f)
            m_sounder.piers.push_back({kPierFoot.x, kPierFoot.z - m});
        const island::Crossing bridge;
        for (int i = 1; i < bridge.spans; ++i)
            for (float side : {-1.f, 1.f}) {
                const auto p = bridge.support(i, side);
                barrier({p.x, p.z}, bridge.yaw, {bridge.collar.x, bridge.collar.z});
                m_sounder.piers.push_back({p.x, p.z});
            }
    }

    void parkAircraft() {
        m_vapour.clear(*m_scene);
        const auto& berth = mooringOf(7);
        m_plane = {};
        m_dials.reset();
        m_plane.parkEngine();
        m_plane.pos = berth.at;
        m_plane.yaw = glm::radians(180.f + berth.yaw);
        m_plane.alignFloats();
        m_cockpit = false;
    }

    static FleetBoat::Type craftType(int route) {
        return route == CruiserMenu::squall    ? FleetBoat::Squall
               : route == CruiserMenu::thunder ? FleetBoat::Thunder
               : route == CruiserMenu::pilot    ? FleetBoat::Pilot
               : route == CruiserMenu::angler ? FleetBoat::Angler
               : route == CruiserMenu::spark  ? FleetBoat::Spark
               : route == CruiserMenu::jet    ? FleetBoat::Jet
               : route == CruiserMenu::sloop  ? FleetBoat::Sloop
                                              : FleetBoat::Tiki;
    }

    // ---- boats that the player has left at anchor

    // Their place is that of the mooring, which follows them. A boat at her own berth lies still, and so does one that
    // is made fast or has no room to swing.
    struct LeftBoat : AtAnchor {
        JPH::BodyID body;
        glm::mat4 pose{1}; // on the last frame's waves
    };
    std::array<std::optional<LeftBoat>, CruiserMenu::routeCount> m_left{};
    int m_lastLeft = -1;
    double m_leftTime = 0, m_leftOwed = 0;

    void leaveAtAnchor(harbour::Berth& berth) {
        const int route = berth.route;
        auto& left = m_left[route].emplace();
        glm::vec3 half;
        if (route >= CruiserMenu::jet) {
            auto& boat = parked(route).model;
            left.hull = boat.dynamics;
            left.hull.sails.clear();
            left.hull.drives.clear();
            left.wind = FleetBoat::windage(boat.type);
            half = boat.half;
            // Nobody stays at the windlass: an anchor on its way goes down.
            if (!boat.anchor.stowed()) boat.anchor.down = true;
        } else {
            // These three have no BoatDynamics under way. One bare hull of their size stands for them, an estimate.
            const auto& hull = route == 6 ? kYacht : route == 0 ? kCruiser : kLaunch;
            half = hull.half;
            left.hull.mass = hull.mass;
            left.hull.hulls = {{.centre = {0, -kHullCentre, 0}, .length = 2 * half.z, .beam = 2 * half.x,
                                .draft = hull.draft(), .dragArea = .24f * half.x * hull.draft()}};
            left.wind = route == 6 ? HullWind::yacht : route == 0 ? HullWind::sport : HullWind::bowrider;
        }
        left.size = 2.f * glm::vec2(half.x, half.z);
        left.centre = kHullCentre;
        left.at = berth.at;
        left.yaw = glm::radians(berth.yaw);
        const float draft = berth.route == 6 ? 1.65f : .6f;
        const auto blows = windAt({left.at.x, m_desc.level + 10.f, left.at.y});
        const glm::vec2 wind(blows.x, blows.z);
        const glm::vec2 lee = glm::length(wind) > .5f ? glm::normalize(wind) : -left.ahead();
        if (route == CruiserMenu::squall && parked(route).model.anchor.afloat()) {
            const auto ground = parked(route).model.anchor.place();
            left.anchor = {ground.x, ground.z};
            left.room = roomAround(left.anchor, draft, 5 * AnchorGear::deepest + left.size.y);
        } else {
            if (route == CruiserMenu::squall) parked(route).model.anchor.stow();
            // The other boats have no ground tackle to show yet. The rode is as long as the place allows, an estimate.
            for (const float rode : {10.f, 7.f, 5.f, 3.f}) {
                left.rode = rode;
                left.anchor = left.bow() - .8f * rode * lee;
                left.room = roomAround(left.anchor, draft, 2.f * rode + left.size.y + 3.f);
                if (left.room.open(lee, rode + left.size.y + 2.f)) break;
                left.rode = 0;
            }
            if (left.rode <= 0) return m_left[route].reset();
        }
        if (!left.clear()) return m_left[route].reset();
        m_lastLeft = route;
    }

    // The free water around an anchor: as far as it is deep enough and nothing stands in it. Other boats come and go,
    // so they are looked at as she swings.
    AtAnchor::Room roomAround(glm::vec2 from, float draft, float reach) const {
        AtAnchor::Room room{.from = from};
        JPH::IgnoreMultipleBodiesFilter others;
        for (auto id : m_mooredBodies) others.IgnoreBody(id);
        others.IgnoreBody(m_hull);
        const JPH::SphereShape feeler(1.f);
        const JPH::RVec3 start(from.x, m_desc.level + .4f, from.y);
        for (int i = 0; i < room.ways; ++i) {
            const auto way = room.way(i);
            float& free = room.free[i];
            while (free < reach && m_desc.level - bottomAt(from + free * way) > draft) free += .5f;
            if (free <= 0) continue;
            const auto cast = JPH::RShapeCast::sFromWorldTransform(
                &feeler, JPH::Vec3::sReplicate(1.f), JPH::RMat44::sTranslation(start), JPH::Vec3(way.x, 0, way.y) * free);
            JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> hit;
            m_world->system().GetNarrowPhaseQuery().CastShape(cast, {}, start, hit, {}, {}, others);
            if (hit.HadHit()) free *= hit.mHit.mFraction;
        }
        return room;
    }

    // Whether she comes too close to another boat, the player's included. Only while the gap closes: a boat that has
    // been laid alongside can still move off.
    bool meetsBoat(const LeftBoat& left, int route, glm::vec2 was, float heading) const {
        const float reach = .5f * left.size.y, beam = .5f * left.size.x;
        const auto close = [&](glm::vec2 at, float yaw, glm::vec2 half) {
            if (glm::distance(at, left.at) > reach + half.y + 4.f) return false;
            const glm::vec2 along = half.y * glm::vec2(-std::sin(yaw), -std::cos(yaw));
            const glm::vec2 before = reach * glm::vec2(-std::sin(heading), -std::cos(heading));
            const float gap = AtAnchor::gap(left.at, reach * left.ahead(), at, along, beam + half.x);
            return gap < 1.5f && gap < AtAnchor::gap(was, before, at, along, beam + half.x);
        };
        for (const auto& b : m_moorings)
            if (b.route != aboard() && b.route != route &&
                close(b.at, glm::radians(b.yaw), b.route == 7 ? glm::vec2(7.8f) : b.half))
                return true;
        for (const auto& a : m_fleet)
            if (a.route < 0 && a.rise == 0 && close(a.boat.position, a.boat.yaw, {a.boat.halfWidth, a.boat.halfLength}))
                return true;
        for (const auto& ship : m_yardSport)
            if (ship.rise == 0 && close(ship.boat.position, ship.boat.yaw, {ship.boat.halfWidth, ship.boat.halfLength}))
                return true;
        return m_sail ? close(m_boat.position, m_boat.yaw, {hullSpec().half.x, hullSpec().half.z})
                      : flying() && m_plane.afloat && close(m_plane.pos, m_plane.yaw, glm::vec2(7.8f));
    }

    void swingAtAnchor() {
        const double passed = sectionTime - std::exchange(m_leftTime, sectionTime);
        if (m_strategy || m_rescue || passed <= 0 || passed > .5) return;
        m_leftOwed += std::min(passed, longestFrame);
        const int ticks = int(m_leftOwed / kTick);
        m_leftOwed -= ticks * double(kTick);
        if (ticks <= 0) return;
        for (auto& berth : m_moorings) {
            auto& left = m_left[berth.route];
            if (!left || berth.route == aboard()) continue;
            const auto was = left->at;
            const float heading = left->yaw;
            const auto wind = windAt({was.x, m_desc.level + 10.f, was.y});
            if (left->rode > 0)
                for (int i = 0; i < ticks; ++i) left->step(kTick, wind, m_bodyCurrent);
            else
                lieToChain(*left, berth, ticks, wind);
            if (!left->clear() || meetsBoat(*left, berth.route, was, heading)) left->stop(was, heading);
            berth.at = left->at;
            berth.yaw = glm::degrees(left->yaw);
            if (m_world && !left->body.IsInvalid())
                m_world->bodies().SetPositionAndRotation(
                    left->body, JPH::RVec3(berth.at.x, m_desc.level, berth.at.y),
                    JPH::Quat::sRotation(JPH::Vec3::sAxisY(), left->yaw), JPH::EActivation::DontActivate);
        }
    }

    // Squall 33 keeps her own chain and anchor. They follow her bow over the waves from the last frame to this one.
    void lieToChain(LeftBoat& left, const harbour::Berth& berth, int ticks, glm::vec3 wind) {
        auto& gear = parked(berth.route).model.anchor;
        Floater f;
        f.position = left.at;
        f.yaw = left.yaw;
        f.halfLength = berth.half.y;
        f.halfWidth = berth.half.x;
        place(f);
        const auto before = std::exchange(left.pose, f.transform);
        const bool first = before == glm::mat4(1);
        std::optional<glm::vec3> last;
        for (int i = 0; i < ticks; ++i) {
            const float k = first ? 1.f : float(i + 1) / float(ticks);
            const glm::vec3 up = glm::normalize(glm::mix(glm::vec3(before[1]), glm::vec3(f.transform[1]), k));
            const glm::vec3 fore(left.ahead().x, 0, left.ahead().y);
            const glm::vec3 ahead = glm::normalize(fore - up * glm::dot(fore, up));
            AnchorGear::Body boat{{left.at.x, glm::mix(before[3].y, f.transform[3].y, k), left.at.y},
                                  glm::quat_cast(glm::mat3(glm::cross(ahead, up), up, -ahead)), {}};
            const auto mouth = boat.place(AnchorGear::on(AnchorGear::lip));
            const glm::vec2 arm = glm::vec2(mouth.x, mouth.z) - left.at, speed = left.speed(arm);
            boat.velocity = last ? (mouth - *last) / kTick : glm::vec3(speed.x, 0, speed.y);
            last = mouth;
            const auto load = gear.step(kTick, boat, m_desc.level + waterAt({mouth.x, mouth.z}), m_bodyCurrent,
                                        [&](glm::vec2 p) { return bottomAt(p); });
            left.step(kTick, wind, {load.force.x, load.force.z}, arm, m_bodyCurrent);
        }
    }

    void openHarbour() {
        m_harbour = true;
        m_madeFast = {};
        m_left = {};
        m_boarded = false;
        m_moorings.assign(homes().begin(), homes().end());
        if (m_rescue) {
            auto& pilot = mooringOf(CruiserMenu::pilot);
            pilot.at = m_rescue->launch();
            pilot.yaw = -m_rescue->call().heading;
            // Keep the first fairway to the casualty clear.
            auto& angler = mooringOf(CruiserMenu::angler);
            angler.at = {49.f, -269.f};
            if (onPatrol()) {
                angler.at = rescue::Patrol::angler;
                mooringOf(CruiserMenu::tiki).at = rescue::Patrol::catamaran;
                mooringOf(CruiserMenu::thunder).at = {86, -266};
            }
        }
        m_berths[int(Vessel::Cruiser)].m_cruiser = !solo();
        if (solo()) {
            showLaunch(!m_craft && !flying() && !m_cruiser);
            if (!m_cruiser || flying()) hideCruiserModules();
            mooringBodies();
            setLamps(m_lampsOn);
            return;
        }
        for (auto& b : m_moorings) {
            if (b.route == aboard() || b.route < CruiserMenu::jet) continue;
            auto& dock = m_parked[b.route - CruiserMenu::jet];
            dock.model.load(*m_scans, craftType(b.route));
            if (auto r = dock.lights.load(*m_scene, dock.model.type); !r) log::error("lamps", "{}", r.error());
        }
        if (!flying()) {
            parkAircraft();
            if (onPatrol()) rescue::Patrol::start(m_plane, m_rescue->call().sector);
            addAircraft();
        }
        showLaunch(true);
        mooringBodies();
        setLamps(m_lampsOn);
    }

    void closeHarbour() {
        if (!m_harbour) return;
        m_harbour = false;
        m_harbourMenu.open = false;
        m_transfer = {};
        clearMooringBodies();
        for (auto& dock : m_parked) {
            if (!dock.model) continue;
            dock.lights.unload(*m_scene);
            dock.model.unload(*m_scans);
        }
        if (!flying()) {
            const bool follow = m_follow;
            leaveFlight();
            m_follow = follow;
        }
        for (auto& a : m_fleet)
            if (a.route >= 0) {
                a.boat.position = a.original;
                a.boat.yaw = a.originalYaw;
                a.ride = {};
            }
        showLaunch(!m_craft && m_model == Vessel::Bowrider);
        if (!m_cruiser) hideCruiserModules();
        setLamps(m_lampsOn);
    }

    void swapCraft(int route) {
        auto& dock = m_parked[route - CruiserMenu::jet];
        std::swap(dock.model, m_craft);
        dock.model.lamps.power = false; // The parked Squall keeps her lights and loses her instrument power.
        std::swap(dock.lights, m_craftLights);
    }

    static constexpr int kBowriderRoute = 5; // in the harbour's menu
    enum class Boarding { Fly, Cut, Reset };
    void switchHarbour(int route, Boarding mode = Boarding::Fly) {
        const bool reset = mode == Boarding::Reset;
        if (!m_harbour || (route == aboard() && !reset)) return;
        if (solo()) {
            // B and F start the new craft at the same chosen point. Nothing is left behind in the channel.
            if (std::ranges::find(CruiserMenu::menuRoutes, route) != CruiserMenu::menuRoutes.end()) {
                takeHelm(route);
                cameraCut = true;
            }
            return;
        }
        m_boarded = true;
        const auto from = camera;
        const bool plane = flying();
        const int old = aboard();
        m_otherPhases = {};
        m_gearDrag = {};
        auto& berth = mooringOf(old);
        berth.at = plane ? m_plane.pos : m_boat.position;
        berth.yaw = plane ? glm::degrees(m_plane.yaw) - 180.f : glm::degrees(m_boat.yaw);
        // A captain can change boats right after casting off. Keep the
        // same clearance near the piers, even with no lines attached.
        berth.alongside = m_survey && !plane && (glm::distance(berth.at, bay::Yard::quay) < 120.f || m_docks.near(berth.at))
                              ? bay::Yard::envelope(yardHull(old))
                              : glm::vec2(0);
        if (madeFast()) berth = *m_madeFast[old];
        m_left[old].reset();
        bool atAnchor = !plane && !madeFast() && !m_rescue;
        const float draft = old == 6 ? 1.65f : old == CruiserMenu::sloop ? 1.1f
                            : old == CruiserMenu::thunder ? .58f
                            : old == CruiserMenu::squall  ? .50f : .45f;
        if (reset || capsized() || (plane && (!m_plane.afloat || m_plane.grounded)) ||
            m_desc.level - bottomAt(berth.at) < draft || !harbour::clearToMoor(berth, homes(), m_moorings)) {
            berth = home(old);
            atAnchor = false;
            m_madeFast[old].reset();
            m_craft.anchor.stow(); // she is at her berth now, not where it lies
        }
        // Detach the controls without leaving the water section, changing
        // weather, resetting the clock or destroying any of the moored models.
        m_helm = false;
        m_riderView = 0;
        if (plane) {
            parkAircraft();
        } else {
            setSail(false);
            if (m_craft) {
                for (auto wake : m_craftWakes) m_scene->removeWake(wake);
                m_craftWakes.clear();
                m_craft.boost = 0.f;
                m_craft.boostHeld = false;
                m_craft.control.helm = 0;
                m_craft.pilotDrive = {};
                m_craft.control.balance = m_craft.bank = 0;
                for (auto& d : m_craft.dynamics.drives) d.bucket = d.rpm = d.load = d.command = 0;
                swapCraft(old);
            }
        }
        m_boostView = 0.f;
        m_throttle = m_rudder = m_propPhase = m_boatSpeed = 0;
        m_trailTime = -1;
        m_yachtRide = {};
        m_screws = {};
        m_cruiseIndex = route;
        if (reset && route == kBowriderRoute) {
            m_launchTilt.place(0);
            m_launchGate.place(0);
        }
        if (reset && route == 0) {
            m_sportTrim.place(-TwinDrive::trimIn);
            m_sportWipers.park();
        }
        // Within her own length of her berth she has not been taken anywhere.
        if (atAnchor && glm::distance(berth.at, home(old).at) > 2.f * berth.half.y) leaveAtAnchor(berth);
        m_left[route].reset();
        const auto& next = mooringOf(route);
        m_model = route == 6 ? Vessel::Yacht : route == 0 ? Vessel::Cruiser : Vessel::Bowrider;
        m_cruiser = m_model == Vessel::Cruiser;
        if (route >= CruiserMenu::jet) {
            swapCraft(route);
            if (reset) {
                m_craft.control = {};
                m_craft.tilt.place(0);
                m_craft.gate.place(0);
                m_craft.hatch.place(0);
                m_craft.wipers.park();
                m_craft.anchor.stow();
                for (auto& sail : m_craft.dynamics.sails) sail.sheet = 0;
            }
            prepareCraft();
        }
        m_boat.position = next.at;
        m_boat.yaw = glm::radians(next.yaw);
        m_boat.halfLength = m_craft ? m_craft.half.z : isYacht() ? 15.8f : m_cruiser ? 4.5f : kBoatLength * .36f;
        m_boat.halfWidth = m_craft ? m_craft.half.x : isYacht() ? 3.04f : m_cruiser ? 1.34f : kBoatBeam * .6f;
        m_boat.height = waterAt(next.at) + (m_craft ? 0.f : .02f);
        m_helm = true;
        boardEngines();
        if (flying()) {
            m_plane.parkEngine();
            m_plane.altitude = waterAt(next.at);
            m_follow = true;
            planeView(false);
            camera.target = {next.at.x, m_desc.level + m_plane.altitude + CayFlight::cg, next.at.y};
        } else {
            setSail(true);
            chaseView(false);
        }
        mooringBodies();
        m_lastView = camera;
        bowSpray().reset(*m_scene);
        resetPropWash();
        m_craftWash = {};
        (void)m_scene->setParticles(m_froth, frothDesc());
        for (auto wake : {m_wake, m_cruiserWake, m_yachtWake}) m_scene->setWake(wake, {}, {0, -1}, 0);
        setLamps(m_lampsOn);
        m_transfer = {};
        if (mode == Boarding::Fly) {
            m_transfer.begin(from, camera);
            camera = from;
        }
        cameraCut = !m_transfer.active();
    }

    void floatParked(const harbour::Berth& b) {
        auto& dock = m_parked[b.route - CruiserMenu::jet];
        Floater f;
        f.position = b.at;
        f.yaw = glm::radians(b.yaw);
        f.halfLength = b.half.y;
        f.halfWidth = b.half.x;
        place(f);
        const auto eye = camera.eye();
        if (dock.model.rigged()) {
            const auto wind = windAt(glm::vec3(f.transform[3]) + glm::vec3(0, 3.5f, 0));
            dock.model.trimCloth(sectionTime, glm::transpose(glm::mat3(f.transform)) * wind);
        }
        dock.model.hangCord(f.transform, float(sectionTime - dock.cordTime));
        dock.model.layChain(*m_scans, f.transform, eye, coatOf(b.route), cameraCut);
        dock.cordTime = sectionTime;
        if (dock.model.aerials) bendAerials(*dock.model.aerials, f.transform, false);
        dock.model.place(*m_scans, f.transform, glm::distance(eye, glm::vec3(f.transform[3])), 0, cameraCut,
                         {m_displaySurface, 0, 0, false, m_sailSurface, m_bulkheadSurface, m_lampsOn});
        dock.model.switchLamps(m_lampsOn, false);
        dock.model.drench(*m_scans, coatOf(b.route), f.transform);
        dock.lights.update(*m_scene, dock.model, f.transform, dock.model.lamps, eye, boatPool(f.transform[3]));
    }

    void floatHarbour() {
        for (const auto& b : m_moorings) {
            if (b.route == aboard() || b.route == 7) continue;
            // The resident hulls, their glass and lamps move in floatFleet.
            if (b.route == 6 || b.route == CruiserMenu::pilot || b.route == CruiserMenu::angler) continue;
            const auto pose = [&](Floater& f) {
                f.position = b.at;
                f.yaw = glm::radians(b.yaw);
                f.halfLength = b.half.y;
                f.halfWidth = b.half.x;
                place(f);
            };
            if (b.route >= CruiserMenu::jet) {
                floatParked(b);
            } else {
                auto& ship = m_berths[int(b.route == 0 ? Vessel::Cruiser : Vessel::Bowrider)];
                pose(ship.m_boat);
                if (b.route == 0)
                    poseCruiser(ship);
                else
                    driveBowrider(ship);
            }
        }
    }

    bool showingDispatch() const { return m_rescue && !m_rescue->running(); }
    bool onPatrol() const { return m_rescue && m_rescue->patrol(); }
    bool atFinder() const { return m_rescue && (m_rescue->observing() || m_rescue->relaying()); }

    std::optional<glm::vec2> pilotLight(const app::App& app) const {
        for (const auto& a : m_fleet) {
            if (a.route != CruiserMenu::pilot) continue;
            const auto lamp = a.boat.transform * glm::vec4(HarbourBoat::deckLamp(a.type), 1);
            return m_lastView.project(lamp, {float(app.windowWidth()), float(app.windowHeight())});
        }
        return {};
    }

    void surveyControls(const app::App& app, bool active) {
        auto& run = *m_rescue;
        auto& lens = run.lens;
        lens.pan = {};
        if (!active || !run.observing() || !m_lastView.focusFar) return;
        const auto controls = rescue::surveyInput(app);
        const auto f = glm::normalize(lens.aim - m_plane.pos);
        lens.pan = controls.axes.x * rescue::right(f) + controls.axes.y * f;
        if (controls.zoom) lens.magnified = !lens.magnified;
        if (controls.pick) {
            // Use the *displayed* lens and a plane at deck height, even
            // while easing the focal length or banking into the sun.
            glm::vec3 origin, direction;
            m_lastView.ray(*controls.pick, {app.windowWidth(), app.windowHeight()}, origin, direction);
            if (direction.y >= -.08f) return;
            const float distance = (m_desc.level + rescue::Patrol::waterTarget - origin.y) / direction.y;
            const auto p = origin + distance * direction;
            lens.train({p.x, p.z}, run.call().sector);
        }
    }

    void viewFromCay() {
        const auto& job = *m_rescue;
        const auto& lens = job.lens;
        const glm::vec3 centre(m_plane.pos.x, m_desc.level + m_plane.altitude + CayFlight::cg, m_plane.pos.y);
        camera.up = {0, 1, 0};
        if (job.elapsed < rescue::Observer::intro) {
            const float t = float(job.elapsed) / rescue::Observer::intro;
            camera.target = centre;
            camera.yaw = m_plane.yaw + glm::radians(180.f - 48.f * t);
            camera.pitch = glm::radians(15.f + 14.f * t);
            camera.distance = 19.5f - t * 3.f;
            camera.fovY = glm::radians(42.f);
        } else {
            if (!m_lastView.focusFar) cameraCut = true;
            camera.focusFar = true;
            camera.target = {lens.aim.x, m_desc.level + rescue::Patrol::waterTarget, lens.aim.y};
            const auto offset = centre - camera.target;
            camera.yaw = std::atan2(offset.x, offset.z);
            camera.pitch = std::atan2(offset.y, std::hypot(offset.x, offset.z));
            // Start the sightline outside the inside wing and float.
            camera.distance = glm::length(offset) - 7.f;
            const float mag = 1.f + 2.f * glm::smoothstep(0.f, 1.f, lens.zoom);
            camera.minFovX = 2.f * std::atan(.46f / mag);
            camera.fovY = 2.f * std::atan(.32f / mag);
        }
        m_lastView = camera;
    }

    void startRescue(int index) {
        setSail(false);
        cruiseConditions(DepartureWeather{});
        setView(View::Lagoon);
        auto station = harbour::home[harbour::index(0)].at;
        // Departures to the east need the outer berth to clear the piles.
        if (rescue::calls[index].departure > 20.f) station.y = kPierFoot.z - Pier::length - 20.f;
        auto& run = m_rescue.emplace(index, station);
        const auto& call = run.call();
        m_menu->onCall = true;
        m_beforeRescue = m_current;
        m_current = {};
        m_current.speed = glm::length(call.drift);
        m_current.bearing = rescue::heading(call.drift);
        m_current.boat = true;
        updateCurrent();
        m_sea.wind = call.wind;
        m_sea.swell = call.swell;
        m_sea.look = 5;
        applySea();
        setSky(skyIndex(call.sky));
        if (run.blackout())
            setTimeOfDay(92);
        else {
            m_azimuth = 263.f;
            setElevation(call.sun);
        }
        // The first departure leaves room on the port side of the drifting boat.
        run.player.heading = call.departure;
        launch(station, -run.player.heading);
        setLamps(true);
        cameraCut = true;
    }

    void rescueWeather() {
        if (m_rescue->blackout()) return;
        // The last strip of daylight disappears as the rescue window closes.
        const auto& call = m_rescue->call();
        const float u = glm::smoothstep(0.f, 1.f, m_rescue->progress());
        setElevation(glm::mix(call.sun, -5.7f, u));
        m_azimuth = glm::mix(263.f, 282.f, u);
    }

    void dispatchView(float aspect) {
        const float a = glm::radians(-57.f + 5.5f * std::sin(float(m_clock) * .17f));
        const glm::vec2 left(-std::cos(a), std::sin(a));
        const bool portrait = aspect < 1.f / 1.15f;
        const auto pos = m_boat.position + (portrait ? 0.f : 6.6f) * left;
        camera.target = {pos.x, m_desc.level + 1.48f, pos.y};
        camera.yaw = a;
        camera.pitch = glm::radians(10.f + 1.4f * std::sin(float(m_clock) * .31f));
        camera.distance = portrait ? 17.5f : 26.5f;
        camera.fovY = glm::radians(40.f);
        camera.up = {0, 1, 0};
        if (portrait) {
            // Keep the eye on deck and put the live hull above the call sheet.
            camera.pitch += glm::radians(9.f);
            const auto eye = camera.eye();
            camera.pitch += std::atan(.52f*std::tan(camera.fovFor(aspect)*.5f));
            camera.target += eye - camera.eye();
        }
        m_lastView = camera;
    }

    void dispatchInput(const app::App& app) {
        const int current = m_rescue->index, count = int(rescue::calls.size());
        switch (rescue::choose(app, *m_rescue)) {
        case rescue::Choice::Go:
            if (m_rescue->done()) takeHelm(0, current);
            m_rescue->castOff();
            m_logbook.track.begin(*m_rescue);
            chaseView();
            break;
        case rescue::Choice::Chart: m_logbook.show(); break;
        case rescue::Choice::Leave: takeHelm(0); break;
        case rescue::Choice::Next: takeHelm(0, (current + 1) % count); break;
        case rescue::Choice::Previous: takeHelm(0, (current + count - 1) % count); break;
        case rescue::Choice::None: break;
        }
    }

    void moveCasualty() {
        const auto& run = *m_rescue;
        const auto to = run.launch() + run.call().drift * kTick;
        auto& pilot = mooringOf(CruiserMenu::pilot);
        pilot.at = to;
        m_world->bodies().MoveKinematic(m_distressHull, JPH::RVec3(to.x, m_desc.level, to.y),
                                        JPH::Quat::sRotation(JPH::Vec3::sAxisY(), glm::radians(pilot.yaw)), kTick);
    }

    void tickRescue() {
        const auto& bodies = m_world->bodies();
        const auto at = bodies.GetCenterOfMassPosition(m_hull);
        const auto v = bodies.GetLinearVelocity(m_hull);
        const auto pose = bodies.GetRotation(m_hull);
        const auto bow = pose * JPH::Vec3(0, 0, -1);
        const bool relay = m_rescue->relaying();
        m_rescue->tick(kTick, {{float(at.GetX()), float(at.GetZ())}, {v.GetX(), v.GetZ()},
                               rescue::heading({bow.GetX(), bow.GetZ()}), capsized()});
        const auto starboard = pose * JPH::Vec3::sAxisX(), up = pose * JPH::Vec3::sAxisY();
        m_logbook.track.sample(*m_rescue, glm::degrees(std::atan2(-starboard.GetY(), up.GetY())));
        if (onPatrol()) rescue::Patrol::advance(m_plane, m_rescue->call().sector, kTick);
        if (relay && !m_rescue->relaying() && !m_rescue->done()) {
            const auto from = m_lastView;
            chaseView(false);
            m_transfer.begin(from, camera);
        }
        if (m_rescue->done()) {
            m_transfer = {};
            camera.minFovX = OrbitCamera{}.minFovX;
            camera.focusFar = false;
            m_riderView = 0;
            m_throttle = m_rudder = 0.f;
            cameraCut = true;
        }
    }

    void resetHelm() {
        if (m_rescue)
            takeHelm(0, m_rescue->index);
        else if (m_harbour && m_boarded)
            switchHarbour(aboard(), Boarding::Reset);
        else
            takeHelm(m_cruiseIndex);
    }

    void releaseHelm() {
        endFreeFlight();
        m_releaseFlightKeys = false;
        closeHarbour();
        if (m_rescue) {
            m_signal.clear(*m_scene);
            camera.minFovX = OrbitCamera{}.minFovX;
            camera.focusFar = false;
            m_rescue.reset();
            m_logbook = {};
            m_menu->onCall = false;
            m_current = m_beforeRescue;
            updateCurrent();
        }
        if (m_riderView) chaseView();
        leaveDrive();
        if (flying()) leaveFlight();
        camera.clearancePitch = OrbitCamera{}.clearancePitch;
        camera.clearanceReach = 1;
        m_menu->open = false;
        m_helm = false;
        m_keyOff = m_coldBoarding = false;
        m_throttle = m_rudder = 0.f;
    }

    void nightCruise(bool drive) {
        waterfront(true);
        setView(View::Yacht);
        setTimeOfDay(0);
        if (drive) {
            // Light the anchorage from across the bay. Like Storm this route
            // starts at manual angles until the player changes the clock.
            const auto& night = DepartureWeather::profiles[DepartureWeather::Night];
            m_minute = -1;
            m_azimuth = night.azimuth;
            m_elevation = night.elevation;
            launch({-92, -285}, -118.f);
        }
        cameraCut = true;
    }

    void applyDistantScenery() {
        settings.distanceDetail.blur = settings.distanceDetail.stopMotion = m_reduceTrees = m_menu->distanceEnabled();
        // The coastal blur is already at full strength at 110 m. In flight
        // it erases the few pixels covered by a distant island.
        if (m_strategy && archipelago().half && flying()) settings.distanceDetail.blur = false;
    }

    void showLaunch(bool visible) {
        if (!visible) m_launchGear.hide(*m_scene);
    }

    void leaveCraft() {
        if (!m_craft) return;
        if (m_riderView) chaseView();
        for (auto wake : m_craftWakes) m_scene->removeWake(wake);
        m_craftWakes.clear();
        bowSpray().reset(*m_scene);
        m_boostView = 0.f;
        m_craftLights.unload(*m_scene);
        m_craft.unload(*m_scans);
        (void)m_scene->setParticles(m_froth, frothDesc());
        showLaunch(true);
    }

    void prepareCraft() {
        m_boostView = 0.f;
        (void)m_scene->setParticles(m_froth, frothDesc());
        m_craftHull = {m_craft.half, m_craft.dynamics.mass, 0, 0};
        bowSpray().reset(*m_scene);
        resetPropWash();
        m_scene->setWake(m_wake, {}, {0, -1}, 0);
        for (const auto& hull : m_craft.dynamics.hulls) {
            WakeDesc wake{.halfLength = hull.length * .5f,
                          .halfWidth = hull.beam * .5f,
                          .draft = hull.draft,
                          .foam = m_craft.rigged() ? .6f : 1.f,
                          .planing = m_craft.rigged() ? 0.f : 1.f};
            if (m_craft.type == FleetBoat::Spark) {
                // The beam inside the chines.
                wake.halfWidth = .43f;
                wake.foam = .78f;
                wake.planing = .28f;
            }
            if (m_craft.type == FleetBoat::Squall) wake.halfWidth = .90f; // the chines
            if (m_craft.type == FleetBoat::Pilot) wake.draft = PilotDrive::draft;
            m_craftWakes.push_back(m_scene->addWake(wake));
        }
    }

    void startCraft(int cruise) {
        setSail(false);
        cruiseConditions(solo() ? m_menu->weather : DepartureWeather{});
        setView(View::Lagoon);
        selectBoat(Vessel::Bowrider);
        m_craft.load(*m_scans, craftType(cruise));
        if (auto r = m_craftLights.load(*m_scene, m_craft.type); !r) log::error("lamps", "{}", r.error());
        prepareCraft();
        showLaunch(false);
        const auto& berth = home(cruise);
        const bool moored = solo() || m_isles || m_craft.harbourHull() || m_craft.type == FleetBoat::Squall;
        m_boat.position = moored ? berth.at : glm::vec2(-60, -520);
        m_boat.yaw = moored ? glm::radians(berth.yaw) : 0.f;
        m_boat.height = waterAt(m_boat.position);
        setSail(true);
        setLamps(m_night || m_elevation < 9.f);
    }

    void takeHelm(int cruise, int call = -1) {
        m_madeFast = {};
        m_left = {};
        m_sportTrim.place(-TwinDrive::trimIn);
        m_otherPhases = {};
        m_gearDrag = {};
        if (!m_helm && m_menu->startWithRayShadows()) settings.sunShadows = render::SunShadows::RayTraced;
        if (m_helm) releaseHelm();
        applyDistantScenery();
        if (m_craft) {
            setSail(false);
            leaveCraft();
        }
        m_cruiseIndex = cruise;
        if (call >= 0)
            startRescue(call);
        else if (cruise >= CruiserMenu::jet)
            startCraft(cruise);
        else if (cruise == 3)
            nightCruise(true);
        else if (cruise == 2)
            storm(true);
        else
            dayCruise(cruise == 1, true, cruise == 4,
                      cruise == 6   ? Vessel::Yacht
                      : cruise == 5 ? Vessel::Bowrider
                                    : Vessel::Cruiser,
                      cruise == 0 || cruise == 6 || ((solo() || m_isles) && cruise == kBowriderRoute));
        if (cruise == CruiserMenu::fastback) {
            setSail(false);
            startDrive();
        } else if (cruise == CruiserMenu::cay) {
            setSail(false);
            startFlight();
            if (m_isles || solo()) {
                m_moorings.assign(homes().begin(), homes().end());
                if (solo()) mooringOf(CruiserMenu::cay) = home(CruiserMenu::cay);
                parkAircraft();
            }
        }
        m_cruiseShadowDistance = settings.shadowDistance;
        settings.shadowDistance = m_menu->shadowRange(m_cruiseShadowDistance);
        m_helm = true;
        boardEngines();
        if (!m_car) openHarbour();
        m_throttle = m_rudder = 0.f;
        if (m_car) {
            driveView(false);
            // Show the flank while parked. Ease into chase as the car pulls away.
            camera.pitch = glm::radians(7.f);
            camera.yaw = glm::radians(146.f);
            camera.distance = 6.4f;
            m_freeLook = .35f;
            m_lastView = camera;
        } else if (flying())
            planeView(false);
        else
            chaseView();
        if (m_craft) {
            camera.yaw = glm::radians(-48.f);
            if (solo() && m_survey) {
                // Open across the water with some sky above the hills. Chase resumes under way.
                camera.pitch = glm::radians(7.f);
                camera.yaw = glm::radians(harbour::inKeysPass(m_boat.position) ? 281.f : 39.f);
            }
            m_lastView = camera;
            m_freeLook = 3.f;
        }
        if (cruise == 2 || cruise == 3) {
            // Frame the sky above the boat at rest. The usual chase view returns under way.
            camera.pitch = glm::radians(cruise == 2 ? 2.f : 4.f);
            m_lastView = camera;
            m_freeLook = 1.6f;
        } else if (cruise == 4) {
            // Start looking across the deck. Chase takes over once the boat moves.
            camera.pitch = glm::radians(7.f);
            camera.yaw = glm::radians(-177.f);
            m_lastView = camera;
            m_freeLook = 1.6f;
        }
    }

    void enterStorm() {
        m_beforeStorm = m_sea;
        m_sea = kStormCruiseSea;
    }

    // The sea under the sky of a departure, which a storm pushes aside.
    SeaControls fairSea(const DepartureWeather& weather) const {
        const int sea = weather.baseSea();
        return weather.preset == DepartureWeather::Night ? waterfrontSea(sea) : departure::cruisingSea(sea, m_strategy.has_value());
    }

    // The waves of the weather chosen in the menu. The helm brings it after the loading screen, and by then the lee is there.
    water::Waves departureWaves() const {
        if (!solo()) return m_waves;
        water::WaterDesc desc;
        departure::setWaves(desc, m_menu->weather.stormy() ? kStormCruiseSea : fairSea(m_menu->weather));
        return water::Waves(desc.sea, {.cascades = 2, .resolution = 64});
    }

    // Set the sea before placing the hull or floats. The map supplies the starting point independently.
    void cruiseConditions(const DepartureWeather& weather, bool reefFlight = false) {
        const auto& profile = weather.profile();
        m_minute = -1;
        m_freeze = false;
        m_clouds = true;
        m_night = profile.night;
        const bool chartDay = m_strategy && weather.preset == DepartureWeather::Day;
        m_elevation = chartDay ? 38.f : profile.elevation;
        m_azimuth = chartDay ? 115.f : profile.azimuth;
        if (!weather.manual()) setTimeOfDay(float(weather.minute));
        m_beforeStorm.reset();
        const int sea = weather.baseSea();
        m_nightDeparture = weather.preset == DepartureWeather::Night;
        // The western gap between the hills leaves a path of moonlight across Great Bay.
        if (m_survey && m_nightDeparture && weather.manual()) m_azimuth = 263.f;
        m_sea = fairSea(weather);
        if (reefFlight && weather.preset == DepartureWeather::Day && sea == profile.sea) {
            // Light trade winds leave waves resolvable at aircraft distances.
            // Set the same spectrum for floats, glints and wind at every height.
            m_sea.preset = -1;
            m_sea.look = 5;
            m_sea.wind = 5.2f;
            m_sea.swell = .135f;
            m_sea.murk = 1.12f;
        }
        if (weather.stormy()) enterStorm();
        if (settings.water == Water::Off) settings.water = Water::Medium;
        applySea();
        setSky(weather.sky);
    }

    void dayCruise(bool morning = false, bool byTown = false, bool saltbay = false, Vessel vessel = Vessel::Cruiser,
                   bool berth = false) {
        setSail(false);
        const auto preset = morning ? DepartureWeather::Dawn : DepartureWeather::Day;
        const bool reefFlight = byTown && m_cruiseIndex == CruiserMenu::cay;
        cruiseConditions(solo() ? m_menu->weather : DepartureWeather{preset}, reefFlight);
        setView(View::Lagoon);
        camera.distance = morning ? 25.f : 26.f;
        camera.pitch = glm::radians(morning ? 4.f : 12.f);
        camera.yaw = glm::radians(morning ? -112.f : -148.f);
        if (morning) camera.fovY = glm::radians(40.f);
        if (berth) {
            const auto& start = home(vessel == Vessel::Yacht ? 6 : vessel == Vessel::Bowrider ? kBowriderRoute : 0);
            launch(start.at, start.yaw, vessel);
        } else if (saltbay) {
            m_azimuth = 32.f;
            launch({-18.f, -136.f}, -103.f);
        } else if (byTown)
            launch({-119, -184}, -107, vessel);
        else
            launch({-165, -245}, -90);
        if (morning) m_throttle = 0.44f;
        setLamps(m_night || m_elevation < 9.f);
    }

    // Two starting points in the same sea. Leave all the regular controls live.
    void storm(bool boat) {
        setSail(false);
        cruiseConditions(DepartureWeather{DepartureWeather::Storm});
        setView(View::OpenSea);
        camera.distance = boat ? 22.0f : 20.0f;
        camera.pitch = glm::radians(boat ? 4.0f : -5.0f);
        camera.yaw = glm::radians(34.0f);
        camera.target.y = 4.0f;
        if (boat) launch({camera.target.x, camera.target.z}, 0);
        setLamps(true);
    }

    bool setSeaValue(std::string_view name, float number) {
        if (name == "wind")
            m_sea.wind = std::clamp(number, 0.0f, 30.0f);
        else if (name == "wind_from")
            m_sea.windFrom = number;
        else if (name == "swell")
            m_sea.swell = std::max(number, 0.0f);
        else if (name == "swell_period")
            m_sea.swellPeriod = std::clamp(number, 4.0f, 20.0f);
        else if (name == "swell_from")
            m_sea.swellFrom = number;
        else if (name == "choppiness")
            m_sea.choppiness = std::clamp(number, 0.0f, 1.6f);
        else if (name == "alignment")
            m_sea.alignment = std::clamp(number, 0.0f, 1.0f);
        else if (name == "murk")
            m_sea.murk = std::clamp(number, 0.05f, 20.0f);
        else if (name == "whitecaps")
            m_sea.caps = std::max(number, 0.0f);
        else if (name == "foam")
            m_sea.foam = std::max(number, 0.0f);
        else
            return false;
        return true;
    }

    void setSea(int preset) {
        m_sea.fetch = water::SeaState{}.fetch;
        m_sea.setPreset(preset);
        applySea();
    }

    void selectWeather(int preset) {
        setSky(preset);
        if (m_helm && solo()) m_menu->weather.setSky(preset);
        // Keep the sandbox's independent sky and sea controls. In play, both storms use
        // Storm Cruise waves. Switching between them must not reset the running spectrum.
        if (!m_strategy && !m_helm) return;
        if (stormSky() && !m_beforeStorm) {
            enterStorm();
            applySea();
        } else if (!stormSky() && m_beforeStorm) {
            m_sea = *m_beforeStorm;
            m_beforeStorm.reset();
            applySea();
        }
    }

    // The weather over the sea. The wind stays the sea's (applySea); the weather is then as if it had always been
    // this one, so the island is wet or white at once.
    void setSky(int preset) {
        m_sky = preset;
        if (m_mist) m_scene->setParticlesVisible(m_mist, stormSky());
        m_sample = 0;
        m_probeBudget = 0;
        if (m_mist) m_scene->restartParticles(m_mist);
        const SkyPreset& p = kSkies[std::size_t(preset)];
        wx::Settings w = m_weather.settings();
        departure::setClouds(w, p);
        setMarineWind(w);
        m_weather.setTime(m_weather.time());
        m_passing.forget();
    }

    // Seconds until the next flash of lightning within 8 km of the camera's target, looking 10 minutes ahead; -1
    // when there is none.
    double nextFlash() const {
        const double now = m_weather.time();
        std::vector<wx::Strike> strikes;
        for (double from = now; from < now + 600.0; from += 60.0) {
            m_weather.strikes({camera.target.x, camera.target.z}, 8000.0f, from, from + 60.0, strikes);
            if (!strikes.empty()) return strikes.front().time - now;
        }
        return -1.0;
    }

    // The way the air moves when the wind comes from a compass bearing (0: from -z, 90: from +x).
    // The sea specifies the ten-metre wind, the weather the wind at cloud base. Recalibrate on changes
    // of either height or sea state so the same air drives foliage, spray and the wave spectrum.
    void setMarineWind(wx::Settings w) {
        departure::marineWind(w, m_desc.sea);
        m_weather.setSettings(w);
        for (auto& grove : m_groves) grove.next = -1;
    }

    void applyWaterColour(water::WaterDesc& desc) const {
        seaLight().waterColour(desc, m_sea.murk, kSkies[std::size_t(m_sky)]);
        if (m_isles && m_survey) bay::waterPatches(desc.look, m_sea.murk);
    }

    // A cut in time or a new wave spectrum is not a water velocity.
    void resetWaveMotion() {
        m_waterplane.reset();
        m_lastSurface = {};
        m_seaCut = true;
        m_yachtRide = {};
        for (auto& a : m_fleet) a.ride = {};
    }

    template <class Desc>
    void configureCurrent(Desc& desc) {
        if constexpr (hasWaterCurrent<Desc>) {
            auto& flow = desc.current;
            flow.velocity = -blowingFrom(m_current.bearing) * m_current.speed;
            flow.turbulence = m_current.turbulence;
            flow.affectsWakes = m_current.wake;
            flow.affectsParticles = m_current.wash;
            // Strategy orders and station keeping are always in world coordinates.
            flow.affectsBodies = !m_strategy && m_current.boat;
            m_bodyCurrent = flow.bodyVelocity();
            m_washCurrent = flow.particleVelocity();
            m_foamCurrent = flow.wakeVelocity();
        }
    }

    void updateCurrent() {
        configureCurrent(m_desc);
        if (m_scene) m_scene->setWater(m_desc);
    }

    void applySea() {
        water::WaterDesc desc;
        departure::setWaves(desc, m_sea);
        applyWaterColour(desc);
        configureCurrent(desc);
        const bool waves = !m_made || !(desc.sea == m_desc.sea);
        m_desc = desc;
        if (m_scene) m_scene->setWater(desc);
        if (waves) {
            resetWaveMotion();
            // The long waves, for what floats.
            m_waves = water::Waves(desc.sea, {.cascades = 2, .resolution = 64});
            m_made = true;
            setMarineWind(m_weather.settings());
        }
    }

    departure::SeaLight seaLight() const {
        return {.elevation = m_elevation, .azimuth = m_azimuth, .night = m_night, .minute = m_minute,
                .look = m_sea.look, .clearLook = stormSky() && m_beforeStorm ? m_beforeStorm->look : m_sea.look,
                .grading = m_grade, .isles = m_isles, .bay = bool(m_bay), .nightDeparture = m_nightDeparture,
                .eyeHeight = camera.eye().y - m_desc.level, .pitch = camera.pitch, .coastView = coastalView(),
                .strategy = m_strategy.has_value(), .tactical = tacticalView(), .flightView = flying(), .cruiser = m_cruiser,
                .rescue = m_rescue.has_value(), .clearAir = m_clearAir, .shadeExposure = m_shadeExposure, .shade = m_shade};
    }

    // A storm takes the sun and the blue of the sky from those who are under it, a deck the sunset, and sea mist lays its
    // milk over the sky of those who are in it. All of them have a top. How far the camera has come out of them: 0 down
    // there, 1 in the clear.
    float aboveWeather() const {
        if (tacticalView() || m_spit) return 0.f;
        const auto& sky = kSkies[std::size_t(m_sky)];
        const float eye = camera.eye().y - m_desc.level;
        if (sky.id == "mist") return glm::smoothstep(60.f, 600.f, eye);
        // By day it only gets lighter on the way up through a storm: Quench darkens what lies deep in the cloud. The flat
        // layer has no such way: it is a sheet 400 m over the base.
        if (stormy(sky))
            return marchedClouds(settings.clouds) && !flatClouds()
                       ? glm::smoothstep(sky.cloudBase, sky.cloudBase + 1800.f, eye)
                       : glm::smoothstep(sky.cloudBase + 350.f, sky.cloudBase + 700.f, eye);
        return glm::smoothstep(sky.cloudBase + 500.f, sky.cloudBase + 1200.f, eye);
    }

    // From one light to another, by all that a palette sets.
    static Daylight between(Daylight a, const Daylight& b, float t) {
        const auto blend = [&](auto... value) {
            ((a.environment.*value = glm::mix(a.environment.*value, b.environment.*value, t)), ...);
        };
        using E = Environment;
        blend(&E::skyZenith, &E::skyHorizon, &E::skyGround, &E::sunGlow, &E::atmosphere, &E::sunDisc,
              &E::sunAngularRadius, &E::skyAmbient, &E::groundAmbient, &E::twilight, &E::starIntensity);
        blend(&E::fogDensity, &E::fogFalloff, &E::fogMaxAmount, &E::fogSunScatter, &E::fogColor);
        blend(&E::hazeDensity, &E::hazeHeight, &E::hazeForward, &E::hazeColor);
        blend(&E::exposure, &E::whiteBalance, &E::shadowGain, &E::saturation);
        a.sunColor = glm::mix(a.sunColor, b.sunColor, t);
        return a;
    }

    // Scenario controls for comparing the same two sources with Cycles, separately and together.
    enum class PortraitLight { Off, Sun, Sky, Both, Dark };
    PortraitLight m_portraitLight = PortraitLight::Off;

    Daylight portraitLight() const {
        const bool sun = m_portraitLight == PortraitLight::Sun || m_portraitLight == PortraitLight::Both;
        const bool sky = m_portraitLight == PortraitLight::Sky || m_portraitLight == PortraitLight::Both;
        Daylight day{};
        day.sunColor = sun ? 6.1f * glm::vec3(1.f, .861f, .702f) : glm::vec3(0.f);
        auto& e = day.environment;
        e.sunAngularRadius = .009f; // Blender's Sun angle is the full diameter.
        e.sunDisc = e.sunGlow = glm::vec3(0.f);
        e.atmosphere = 0.f;
        // Uniform World in both controls. Cosine-weighted mean of the original
        // portrait sky over an upward hemisphere, in scene-linear RGB.
        const auto world = sky ? glm::vec3(.1351764f, .24856257f, .4448768f) : glm::vec3(0.f);
        e.skyZenith = e.skyHorizon = e.skyGround = e.skyAmbient = e.groundAmbient = world;
        e.fogColor = world / .85f; // Quench's gradient below the horizon starts at 85% of fog colour.
        e.exposure = std::exp2(-.33f);
        return day;
    }

    void applySun() {
        const auto towardSun = skyDirection(m_night ? std::max(m_elevation, 8.f) : m_elevation, m_azimuth);
#if CRUISER_VISIBILITY
        // Conservative until the frame's final camera pose is known.
        settings.shadowCasterPadding = towardSun.y >= 0.f ? deepShadowMargin : 23.f;
#endif
#if CRUISER_SIM_LOD
        m_shadowRay = -towardSun / std::max(towardSun.y, 0.01f);
#endif
        const auto& sky = kSkies[std::size_t(m_sky)];
        const float out = aboveWeather();
        const bool own = stormy(sky) || sky.id == "mist";
        const auto light = seaLight();
        auto day = light.lightOf(sky, towardSun, own ? 0.f : out);
        // Over a storm shines the sun of any other closed deck, over the mist that of a fair morning.
        const Environment below = day.environment;
        if (own && out > 0.f)
            day = between(day, light.lightOf(kSkies[std::size_t(skyIndex(stormy(sky) ? "overcast" : "fair"))], towardSun, 1.f),
                          out);
        if (const float in = inShower() * (1.f - out); in > 0.f)
            day = between(day, inTheRain(light.lightOf(kSkies[std::size_t(skyIndex("rain"))], towardSun, 0.f)), in);
        auto& e = day.environment;
        if (sky.id == "mist") {
            // The bank stays on the water, whoever looks down on it.
            e.fogDensity = below.fogDensity;
            e.fogFalloff = below.fogFalloff;
            e.fogMaxAmount = below.fogMaxAmount;
            e.fogSunScatter = below.fogSunScatter;
            e.fogColor = below.fogColor;
        }
        if (tacticalView()) { e.fogMaxAmount = std::min(e.fogMaxAmount, .14f); }
        if (m_spit) m_spitWeather.lighting(e, day.sunColor, m_weather, camera.eye(), m_elevation, m_night);
        if (m_portraitLight != PortraitLight::Off) day = portraitLight();
        m_scene->setEnvironment(e);
        m_scene->setLight(
            m_sun,
            {.type = LightType::Directional, .color = day.sunColor, .direction = -towardSun, .castsShadows = true});
    }

    // Fit a waterplane to five pairs of points along the actual heading. The narrowing
    // entry carries less weight than the flat run aft. Solve height and trim together
    // since the centroid of the waterplane is behind the middle of the boat.
    Buoyancy::Water planingWater(glm::vec2 centre, glm::vec2 forward, float speed) const {
        const glm::vec2 right(-forward.y, forward.x);
        float area = 0, first = 0, second = 0, level = 0, moment = 0, beamMoment = 0, beamSecond = 0;
        for (int i = -2; i <= 2; ++i) {
            const float x = float(i) * (m_cruiser ? 2.5f : 1.30f);
            const float w = m_cruiser ? (i == 2   ? 0.75f
                                         : i == 1 ? 1.26f
                                                  : 1.44f)
                                      : (i == 2   ? 0.42f
                                         : i == 1 ? 0.73f
                                                  : 0.84f);
            const auto p = centre + forward * x;
            const auto sea = [&](glm::vec2 q) { return seaAt({q.x, 0, q.y}).height - m_desc.level; };
            const float port = sea(p - right * w), starboard = sea(p + right * w);
            const float h = (port + starboard) * 0.5f;
            area += w;
            first += w * x;
            second += w * x * x;
            level += w * h;
            moment += w * x * h;
            beamMoment += w * w * (starboard - port) * 0.5f;
            beamSecond += w * w * w;
        }
        const float trim = (area * moment - first * level) / (area * second - first * first);
        const float run = glm::smoothstep(1.f, 10.f, speed);
        const auto slope =
            forward * trim * (0.96f - 0.25f * run) + right * (beamMoment / beamSecond) * (0.78f - 0.24f * run);
        return {.height = m_desc.level + (level - first * trim) / area,
                .normal = glm::normalize(glm::vec3(-slope.x, 1, -slope.y))};
    }

    void place(Floater& f, yacht::Ride* ride = nullptr) {
        const glm::vec3 forward(-std::sin(f.yaw), 0.0f, -std::cos(f.yaw));
        const glm::vec3 right(std::cos(f.yaw), 0.0f, -std::sin(f.yaw));
        const auto level = [&](float along, float across) {
            const glm::vec3 p = forward * along + right * across;
            return waterAt(f.position + glm::vec2(p.x, p.z));
        };
        glm::vec3 up;
        if (ride) {
            const auto response = ride->moored(yacht::waterplane(level), sectionTime);
            f.height = response.x + yacht::half.y - yacht::draft - kHullCentre;
            up = glm::normalize(glm::vec3(0, 1, 0) - forward * response.y - right * response.z);
        } else if (&f == &m_boat) {
            const auto plane = planingWater(f.position, {forward.x, forward.z}, 0.f);
            f.height = plane.height - m_desc.level + f.ride;
            up = plane.normal;
        } else {
            const float bow = level(f.halfLength, 0.0f), stern = level(-f.halfLength, 0.0f);
            const float port = level(0.0f, -f.halfWidth), starboard = level(0.0f, f.halfWidth);
            f.height = 0.25f * (bow + stern + port + starboard) + f.ride;
            up = glm::normalize(glm::vec3(0.0f, 1.0f, 0.0f) - forward * ((bow - stern) / (2.0f * f.halfLength)) -
                                right * ((starboard - port) / (2.0f * f.halfWidth)));
        }
        f.tilt = glm::degrees(std::acos(std::clamp(up.y, -1.0f, 1.0f)));
        const glm::vec3 ahead = glm::normalize(forward - up * glm::dot(forward, up));
        const glm::vec3 side = glm::cross(ahead, up);
        const glm::mat4 transform(glm::vec4(side, 0.0f), glm::vec4(up, 0.0f), glm::vec4(-ahead, 0.0f),
                                  glm::vec4(f.position.x, m_desc.level + f.height, f.position.y, 1.0f));
        f.transform = transform;
        if (f.instance) m_scene->setTransform(f.instance, transform);
        for (auto id : f.fittings)
            if (id) m_scene->setTransform(id, transform);
    }

    float boatPool(glm::vec3 at) const { return m_survey ? boatlamps::pool(glm::distance(camera.eye(), at)) : 1.f; }

    void placeLamp(const Lamp& l) {
        LightDesc d = l.desc;
        if (l.onBoat) {
            const auto pose = vessel(l.cruiserOnly ? Vessel::Cruiser : Vessel::Bowrider).m_boat.transform;
            d.position = glm::vec3(pose * glm::vec4(l.desc.position, 1.0f));
            d.direction = glm::mat3(pose) * l.desc.direction;
        }
        const auto bank = l.cruiserOnly ? m_sportLamps : m_launchLamps;
        const auto lamps = l.cruiserOnly && l.circuit == boatlamps::WhiteAft ? boatlamps::cruiserWhite(bank) : bank;
        const bool lit = l.onBoat ? lamps.burns(l.circuit) : m_lampsOn;
        if (!lit)
            d.intensity = 0.0f;
        else if (l.onBoat)
            d.intensity *= boatPool(d.position);
        m_scene->setLight(l.light, d);
        if (l.bulb) {
            m_scene->setTransform(l.bulb, placed(d.position, glm::vec3(l.radius)));
            m_scene->setVisible(l.bulb, lit);
        }
    }

    bool coastalView() const {
        return m_spit || m_view == View::Island || m_view == View::Lighthouse || m_view == View::Spit || m_view == View::Cay ||
               m_view == View::Keys || m_view == View::Reef || m_view == View::Sound || m_view == View::Yacht ||
               m_view == View::Palms || m_view == View::Garden || m_view == View::Tubes;
    }

    // A short flash every four seconds, as real channel buoys have it.
    void updateMarks() {
        const bool dark = m_lampsOn && (m_night || m_elevation < 4.f);
        for (const auto& mark : m_markLamps) {
            const float t = std::fmod(float(std::fmod(sectionTime, 4.)) + mark.phase, 4.f);
            const float glow = dark ? glm::smoothstep(0.f, .09f, t) * (1.f - glm::smoothstep(.50f, .74f, t)) : 0.f;
            const glm::vec3 at(m_buoys[mark.buoy].transform * glm::vec4(0, 2.82f, 0, 1));
            m_scene->setVisible(mark.bulb, glow > .05f);
            // From afar a lamp is a point of light, about a pixel wide.
            const float size = std::clamp(.0011f * glm::distance(at, camera.eye()), .19f, 1.1f);
            if (glow > .05f) m_scene->setTransform(mark.bulb, placed(at, glm::vec3(size)));
            m_scene->setLight(mark.light, {.type = LightType::Point,
                                           .color = mark.colour,
                                           .intensity = 5.f * glow,
                                           .position = at + glm::vec3(0, .2f, 0),
                                           .range = 26.f,
                                           .castsShadows = false});
        }
    }

    void updateBeacon() {
        updateMarks();
        if (!m_beam) return;
        const float angle =
            float(std::fmod(sectionTime, LightStation::turn)) * (2 * LightStation::pi / LightStation::turn);
        m_beaconAxis = {std::cos(angle), 0, -std::sin(angle)};
        const bool active = m_lampsOn && (m_night || m_elevation < 11.f);
        m_scene->setVisible(m_beam, active);
        if (active) m_scene->setTransform(m_beam, placed(m_lightBase, glm::vec3(1), angle));
        m_scene->setInstanceColor(m_lens, glm::vec4(1), glm::vec4(m_beaconAxis, active ? 1.f : 0.f));
        m_scene->setLight(m_beacon, {.type = LightType::Spot,
                                     .color = {1, 0.8f, 0.54f},
                                     .intensity = active ? 1600.f : 0.f,
                                     .position = m_lightBase + LightStation::up * LightStation::focus,
                                     .direction = m_beaconAxis,
                                     .range = 165.f,
                                     .innerAngle = 0.024f,
                                     .outerAngle = 0.067f,
                                     .castsShadows = false});
    }

    void setShores(bool on) {
        m_shores = on;
#if CRUISER_PAGES
        if (m_pages) m_pages->shores(on);
#endif
        if (!m_scene) return;
        for (const InstanceId instance : m_bed) m_scene->setWaterBed(instance, on);
        for (auto instance : m_homeKeys.bed) m_scene->setWaterBed(instance, on);
        for (const auto& [id, tile] : m_sectors)
            for (auto instance : tile.bed) m_scene->setWaterBed(instance, on);
    }

    int timeOfDay() const {
        if (m_minute >= 0) return m_minute;
        return departure::clockMinute(m_night, m_elevation, m_azimuth);
    }

    // A scenario may pass a part of a minute, so that a time lapse moves the sun evenly.
    void setTimeOfDay(float minute) {
        m_minute = int(std::round(minute)) % 1440;
        if (m_helm && solo()) m_menu->weather.setMinute(m_minute);
        const auto sun = departure::sunAt(minute);
        m_night = sun.night;
        m_elevation = sun.elevation;
        m_azimuth = sun.azimuth;
        if (!m_spit && m_lampsOn != (sun.altitude < 9.f)) setLamps(sun.altitude < 9.f);
    }

    void setElevation(float elevation) {
        m_minute = -1;
        const bool dusk = elevation < 9.f;
        if (!m_night && dusk != (m_elevation < 9.f)) setLamps(dusk);
        m_elevation = elevation;
    }
    void lightCraft() {
        m_craft.lamps.power = !capsized();
        m_craft.lamps.search = m_craft.lamps.search && !capsized();
        // At anchor the white light that shows all round burns alone, as at a berth.
        const bool moored = madeFast() || m_craft.anchor.set;
        m_craft.switchLamps(m_lampsOn && !capsized(), !moored);
        const float haze = glm::smoothstep(.0001f, .0032f, m_scene->environment().fogDensity);
        m_searchCones = m_craftLights.beams(m_boat.transform, m_craft.lamps, haze, m_desc.level);
        m_craftLights.update(*m_scene, m_craft, m_boat.transform, m_craft.lamps, camera.eye(),
                             boatPool(m_boat.transform[3]));
    }

    void setLamps(bool on) {
        m_lampsOn = on;
        if (m_craft) lightCraft();
        if (m_house) m_scene->setInstanceColor(m_house, glm::vec4(1), glm::vec4(m_houseBase, on ? 1.f : 0.f));
        for (const auto id : m_district)
            m_scene->setInstanceColor(id, glm::vec4(1), glm::vec4(on ? 1.f : 0.f, 0, 0, 0));
        updateRunningLights(true);
        for (const Lamp& l : m_lamps) placeLamp(l);
    }

    // Drop both the lens emission and the matching deck/wash lights
    // when a hull floods. The remaining boats keep their own lights.
    void updateRunningLights(bool reset = false) {
        const auto lit = [this](Vessel model) {
            const bool present = m_strategy || (m_harbour && !solo()) || (!m_craft && !flying() && m_model == model);
            return m_lampsOn && present && !vessel(model).capsized();
        };
        const auto sport = lit(Vessel::Cruiser), launch = lit(Vessel::Bowrider);
        const bool sides = m_sportLamps.burns(boatlamps::Side), wash = m_sportLamps.burns(boatlamps::Underwater);
        switchLamps(m_sportLamps, m_sportUnderway, Vessel::Cruiser, sport);
        if (m_washLens && (reset || wash != m_sportLamps.burns(boatlamps::Underwater)))
            m_scene->setMaterial(m_washLens, washLens(m_sportLamps.burns(boatlamps::Underwater)));
        if (reset || sport != m_sportLit || sides != m_sportLamps.burns(boatlamps::Side)) {
            m_sportLit = sport;
            if (!sport) m_sportRig.strips.hide(*m_scene);
            for (std::size_t i = 0; i < m_cruiserLenses.size(); ++i)
                if (m_cruiserLenses[i])
                    m_scene->setMaterial(m_cruiserLenses[i], navigationLens(i, m_sportLamps.burns(boatlamps::Side)));
        }
        if (reset || launch != m_launchLit) {
            m_launchLit = launch;
            if (m_launchDials) {
                m_scene->setMaterial(m_launchDials, loungeDials(launch));
                m_scene->setMaterial(m_launchPointers, loungePointers(launch));
            }
        }
        switchLamps(m_launchLamps, m_launchUnderway, Vessel::Bowrider, launch);
        const auto lenses = boatlamps::custom(glm::vec4(0), m_launchLamps,
                                              boatlamps::turn(vessel(Vessel::Bowrider).m_boat.yaw));
        if (reset || lenses != m_launchLensState) {
            m_launchLensState = lenses;
            m_launchGear.hull.set(*m_scene, m_launchLenses, lenses);
        }
        m_launchGlares.shine(*m_scene, vessel(Vessel::Bowrider).m_boat.transform, camera.eye(), m_launchLamps);
    }

    bool atHelm(Vessel model) const {
        return m_strategy ? m_strategy->driving() && m_strategy->selected == model
                          : !m_craft && !flying() && m_model == model;
    }

    bool radioOn(Vessel model, const VesselMotion& ship) const {
        return atHelm(model) && (m_strategy || (m_helm && !m_car)) && !ship.capsized();
    }

    // Which lamps of the Sport Cruiser and the Bowrider burn. In Strategy a boat without a driver is under way as soon
    // as she moves.
    void switchLamps(boatlamps::Switches& lamps, bool& underway, Vessel model, bool lit) {
        const float speed = vessel(model).m_boatSpeed;
        underway = (atHelm(model) && !madeFast()) || (m_strategy && std::abs(speed) > (underway ? .3f : .8f));
        lamps.update(boatlamps::Rig::Motor, {.lit = lit, .manned = underway});
    }

    // The share of the waves left at a place, as the renderer has it over the water's bed, and the water's height
    // there over its level.
    // What the island's bed leaves of each cascade's waves at a place: as the renderer draws them there.
    float bottomAt(glm::vec2 p) const {
        const float bed = openSea() ? openSeaFloor(p) : seaFloor(p);
        return m_survey ? m_docks.sounding(p, m_yard.sounding(p, bed, m_desc.level), m_desc.level) : bed;
    }
    water::BandShares shoalsAt(glm::vec2 p) const {
        return m_shores ? m_waves.shoals(m_desc.level - bottomAt(p)) : m_waves.shoals(1e6f);
    }
    float waterAt(glm::vec2 p) const { return m_surface.height(p, shoalsAt(p)); }

    void evaluateWaves() {
        if (m_surface.time() != sectionTime && !m_seaCut) std::swap(m_surface, m_lastSurface);
        m_seaCut = false;
        m_surface.evaluate(m_waves, sectionTime);
        m_surface.setShelter(leeField());
    }
    // How much the land and the moles leave of the sea (BayShelter.h), for the hulls and for the picture. It goes on behind
    // the pause menu, where the weather is chosen. Other waters have no such field, and an empty one changes nothing.
    void updateLee(Context& c, double dt) {
        if (!m_survey) return;
        m_lee.update(m_waves, dt, c.app.jobs(), c.app.scripted() && !m_leeLive);
        m_scene->setWaterShelter(leeField());
    }
    // The waves that strike rock, moles and quays around the eye (BaySurf.h). After the camera's last move, for the shores
    // are followed from there.
    void breakWaves() {
        if (!m_survey) return;
        if (m_surfOff) return m_scene->clearWaterSurf();
        m_surf.update(m_waves, m_surface, camera.eye());
        m_scene->setWaterSurf(m_surf);
    }
    // What of it is heard (SurfSound.h), in every view of Free cruise.
    void hearSurf(Context& c) {
        if (!m_survey) return;
        const glm::vec3 eye = camera.eye();
        m_surfSound.update(c.app.audio(), c.app.jobs(),
                           {.surf = &m_surf,
                            .waves = &m_waves,
                            .surface = &m_surface,
                            .eye = eye,
                            .forward = glm::normalize(camera.target - eye),
                            .up = camera.up,
                            .cabin = earEnclosure(),
                            .night = m_night ? 1.f : 1.f - glm::smoothstep(-6.f, 5.f, m_elevation),
                            .height = eye.y - seaLevel(eye)},
                           m_surfOff || m_strategy || m_rescue || m_freeze || m_menu->open || m_logbook.opened, c.app.scripted() || c.app.deterministic());
    }
    water::ShelterField leeField() const { return m_leeOff ? water::ShelterField{} : m_lee.field(); }
    // The share of the height that is left at a place, and what it makes of the significant height of the open sea.
    float leeAt(glm::vec2 p) const {
        const auto& lee = m_surface.shelter();
        const float open = lee.empty() ? 0.f : m_waves.heightFrom(0);
        return open > 0.f ? m_waves.heightFrom(0, lee.at(p)) / open : 1.f;
    }
    float seaHeightAt(glm::vec2 p) const { return m_waves.significantHeight() * leeAt(p); }
    // The sea a tick meets, on its way from the last frame's waves to this one's, and how fast it rises there.
    // Waves that stand still for a frame and then jump would throw a hull about at low frame rates.
    Buoyancy::Water seaAt(glm::vec3 at) const {
        const glm::vec2 p(at.x, at.z);
        const auto left = shoalsAt(p);
        const float now = m_surface.height(p, left);
        const float change = m_tick.rate > 0.f ? now - m_lastSurface.height(p, left) : 0.f;
        return {.height = m_desc.level + now - (1.f - m_tick.share) * change,
                .velocity = m_bodyCurrent + glm::vec3(0, m_tick.rate * change, 0)};
    }

    // Sample a disc upwind of the lens in small batches. Only high, convex ridges shed
    // drops. The scene's wind carries them away, including when the boat turns.
    void spindrift(double dt) {
        const glm::vec2 along = m_desc.sea.windDirection;
        const glm::vec2 across(-along.y, along.x);
        const auto eye = camera.eye();
        const glm::vec2 centre = glm::vec2(eye.x, eye.z) - along * 4.0f;
        const float high = m_waves.significantHeight() * 0.23f;
        m_drops.clear();
        m_probeBudget += 4000 * std::min(dt, 0.1);
        const int probes = int(m_probeBudget);
        m_probeBudget -= probes;
        for (int j = 0; j < probes; ++j) {
            const int index = int(m_sample++ % 1048576u);
            const float distance = 4 + gridNoise({index, 13}) * 61;
            const float angle = 6.283185f * gridNoise({index, 59});
            const glm::vec2 p = centre + distance * glm::vec2(std::cos(angle), std::sin(angle));
#if CRUISER_SIM_LOD
            // Keep the sample sequence. Allow drift during a drop's lifetime, and let live drops finish.
            if (m_simulationLod && !m_simView.relevant({p.x, m_desc.level, p.y}, 24.f)) {
                ++m_skippedMist;
                continue;
            }
#endif
            const float height = m_surface.height(p);
            if (height < high || height < 0.12f) continue;
            const float curvature =
                2 * height - m_surface.height(p - along * 2.0f) - m_surface.height(p + along * 2.0f);
            if (curvature < 0.18f || (m_shores && bottomAt(p) > -8)) continue;
            // The broad crests persist through a lull. The amount stripped off them follows local wind.
            const glm::vec3 air = windAt({p.x, m_desc.level + 2.f, p.y});
            const float speed = glm::dot(glm::vec2(air.x, air.z), along);
            const float gust = glm::smoothstep(5.f, 20.f, speed);
            const int count = int(gust * (9.f + 29.f * gridNoise({index, 81})));
            // Broken patches along the crest. Resample the surface at each
            // origin so neither end floats in a line above a falling ridge.
            const float span = 0.47f + 1.3f * gridNoise({index, 121});
            for (int k = 0; k < count; ++k) {
                const int key = index * 41 + k;
                const float side = gridNoise({key, 43}) + gridNoise({key, 109}) - 1.f;
                const float down = 0.47f * (gridNoise({key, 71}) - 0.42f);
                const glm::vec2 pos = p + across * (span * side) + along * down;
                const float here = m_surface.height(pos);
                if (here < height - 0.27f) continue;
                m_drops.emplace_back(pos.x, m_desc.level + here + 0.03f + 0.11f * gridNoise({key, 97}), pos.y);
            }
        }
        if (!m_drops.empty()) m_scene->emitParticles(m_mist, m_drops, {along.x * 3, 0, along.y * 3});
    }

    float radarAngle() const { return float(std::fmod(sectionTime, 2.5) / 2.5 * glm::two_pi<double>()); }
    // The water on the boats. Only the one under way throws spray, the others dry at their moorings. Rain falls on all.
    boatwater::Finishes m_wetFinishes;
    std::array<boatwater::Coat, CruiserMenu::routeCount> m_coats;
    boatwater::Coat m_ashore; // the launches without a route
    // mm: how deep it lies on the foredeck.
    void seaOver(float mm, std::size_t blow, glm::vec3 from, float met) {
        // The glass gets it when the front of the house does (boatSheet in BoatWater.hlsli).
        const float delay = .04f + m_panes.bow / std::max(1.6f * m_seas.air, 8.f);
        m_splashes.add(delay, mm, blow, from, met);
        m_seas.strike(sectionTime, mm);
        if (takesSeas()) m_coats[std::size_t(screenRoute())].flood(mm);
    }
    const boatwater::Coat& coatOf(int route) const {
        return route >= 0 && route < int(m_coats.size()) ? m_coats[std::size_t(route)] : m_ashore;
    }
    float rainAt(glm::vec2 p) const { return m_weather.precipitation({p.x, m_desc.level + 1.f, p.y}); }
    void wetBoats(float dt) {
        const float rain = m_showering ? 0.f : stormSky() ? 1.f : float(settings.rain) / float(Rain::High);
        const float sea = seaHeightAt(m_boat.position); // for the one that throws spray
        for (int route = 0; route < int(m_coats.size()); ++route) {
            const bool sailing = route == aboard() && !flying() && settings.water != Water::Off;
            auto& coat = m_coats[std::size_t(route)];
            if (m_showering)
                coat.rained(dt, rainAt(route == aboard() || !m_harbour ? m_boat.position : mooringOf(route).at));
            coat.update(dt, sailing ? m_boatSpeed : 0.f, sea, rain);
        }
        if (m_showering) m_ashore.rained(dt, rainAt(mooring()));
        m_ashore.update(dt, 0.f, sea, rain);
    }

    float screenRain() const {
        return m_showering ? rainAt(m_boat.position) : stormSky() ? 1.f : float(settings.rain) / float(Rain::High);
    }

    // What meets the aircraft at her height. Rain falls out of the base of the clouds, a closed deck holds a mist that settles
    // on the glass in fine drops, and over the weather there is nothing.
    float aircraftRain() const {
        const float base = m_weather.settings().cloudBase, high = m_plane.altitude;
        const float under = 1.f - glm::smoothstep(base, base + 150.f, high);
        if (!m_showering) return screenRain() * under;
        return m_weather.precipitation({m_plane.pos.x, m_desc.level + std::min(high, base - 10.f), m_plane.pos.y}) * under;
    }
    float aircraftMist() const {
        if (!stormy(kSkies[std::size_t(m_sky)]) && (m_showering || settings.rain == Rain::Off)) return 0.f;
        const float base = m_weather.settings().cloudBase;
        return glm::smoothstep(base - 60.f, base + 60.f, m_plane.altitude) * std::sqrt(1.f - aboveWeather());
    }
    // The airframe goes by the same water. What her floats throw up wets her too, and in the wind of the flight she dries
    // faster than a boat.
    void wetAirframe(float dt) {
        const auto& f = m_plane;
        const float rain = aircraftRain(), mist = aircraftMist();
        if (m_airCoat.soaked < 0.f) m_airCoat.soaked = glm::smoothstep(0.f, .22f, rain); // she has stood in it
        m_airCoat.update(dt, f.afloat ? f.speed : 0.f, seaHeightAt(f.pos), 0.f);
        m_airCoat.rained(dt, std::max(rain, .08f * mist));
        if (rain <= 0.f && mist <= 0.f) m_airCoat.soaked *= std::exp(-dt * f.speed / (50.f * 140.f));
    }

    // Rain on the glass of the Cay 172. Like the real one she has no wipers: the slipstream takes the drops off, and the
    // faster she flies the fewer and finer are those that stay, and the flatter they lie (CayGlass.h).
    void wetAircraft(float dt) {
        const auto& f = m_plane;
        const float rain = aircraftRain(), mist = aircraftMist();
        m_liveGlass = m_craft.liveGlass = false;
        const bool boards = m_glassRoute != airRoute;
        if (boards) {
            m_glassRoute = airRoute;
            m_wiperWater = m_roofWater = 0.f;
            m_glassWay.reset();
            m_glassPush = {};
            m_splashes.clear();
            m_seas.clear();
            if (m_glassOf != airRoute) {
                m_glassOf = airRoute;
                m_panes = CayGlass::get();
                m_glass.fit(m_panes);
            }
        }
        if (dt > 1e-4f) {
            const auto push = m_glassWay ? glm::clamp((f.velocity - *m_glassWay) / dt, -30.f, 30.f) : glm::vec3(0);
            m_glassPush += (push - m_glassPush) * (1.f - std::exp(-dt / .06f));
            m_glassWay = f.velocity;
        }
        const auto cabin = PilotHead::cabin(f.pose(m_desc.level));
        const glm::vec3 before(cabin * glm::vec4(m_panes.front, 1));
        m_glass.shows = glm::smoothstep(26.f, 18.f, glm::distance(camera.eye(), before));
        m_airGlass = m_glass.ready() && m_glass.shows > 0.f;
        m_glass.clock = float(std::fmod(sectionTime, 600.));

        const auto turned = glm::mat3(cabin);
        const glm::vec3 pull = (glm::vec3(0, -9.81f, 0) - m_glassPush) * turned;
        const glm::vec3 air = (windAt(before) - f.velocity) * turned;
        const CayGlass::Flow flow{.air = air, .down = glm::vec3(0, -6.5f, 0) * turned,
                                  .wash = CayGlass::slipstream(f.rpm, air.z)};
        for (std::size_t i = 0; boards && i < m_panes.panes.size(); ++i) {
            // The doors under her wing have stayed dry.
            const float open = std::min(CayGlass::exposed(m_glassAir[i], i, m_panes.panes[i], flow, pull), 1.f);
            m_glass.pane[i].water.dry();
            m_glass.pane[i].water.scatter(.05f * std::max(m_airCoat.soaked * open, .3f * m_airCoat.wet));
        }
        const float falls = .0097f * std::pow(std::clamp(rain, 0.f, 1.f), 1.5f); // mm/s on level ground, as on a boat
        const float fast = std::max(air.z, 0.f);
        // Of the finest drops of a cloud few leave the air that flows round her: half a gram in the cubic metre, a
        // twentieth of it (an estimate). Out on the water she takes a little spray of her own.
        const float fog = 5e-4f * mist * fast * .05f;
        const float thrown = f.afloat ? .0012f * glm::smoothstep(4.f, 14.f, f.speed) *
                                            std::clamp(seaHeightAt(f.pos) / .5f, 0.f, 1.2f)
                                      : 0.f;
        // In damp air a drop of a millimetre lasts for minutes, also in the wind of the flight. In the sun over the
        // clouds it dries sooner. From the evaporation of a sphere in moving air, halved for the glass under it.
        const float dries = rain > 0.f || mist > 0.f ? .02f : glm::mix(.05f, .07f, aboveWeather());
        const auto runs = [=, this](std::size_t i) {
            const auto& pane = m_panes.panes[i];
            WetPane::Air on{.spray = fog + thrown, .dries = dries, .flies = true, .fastest = 1.6f + .02f * fast,
                            .draws = 1.f + 7.f * glm::smoothstep(14.f, 50.f, fast), .thins = CayGlass::thins(fast)};
            on.rain = falls * CayGlass::exposed(m_glassAir[i], i, pane, flow, pull);
            if (pane.still) on.still = *pane.still, on.half = pane.half;
            on.field = &m_glassAir[i];
            m_glass.pane[i].water.step(dt, on);
        };
        ++m_glassTurn;
        const auto rests = [this](std::size_t i) { return !m_glass.seen[i] && (m_glassTurn + i) % 4 != 0; };
        m_glassWork.jobs = m_jobs;
        m_glassWork.job =
            m_jobs->parallelFor("wet glass", unsigned(m_panes.panes.size()), 1, [runs, rests](unsigned first, unsigned end) {
                for (std::size_t i = first; i < end; ++i)
                    if (!rests(i)) runs(i);
            });
    }

    // What falls on her windscreen, runs down it and is wiped off. Under way the air drives the rain into the glass and
    // the drops up it. What each blow sends over the bow as spray, and its share that meets the glass, are estimates.
    void wetScreen(float dt) {
        m_glassWork.wait();
        m_airGlass = false;
        if (flying() && m_planeReady && settings.water != Water::Off) return wetAircraft(dt);
        const bool fitted = takesSeas() && settings.water != Water::Off;
        m_liveGlass = m_craft.liveGlass = false;
        m_glass.shows = 0.f;
        const int route = fitted ? screenRoute() : -1;
        if (!fitted || m_glassRoute != route) {
            m_glassRoute = route;
            m_wiperWater = 0;
            m_glassWay.reset();
            m_splashes.clear();
            m_seas.clear();
            m_roofWater = 0.f;
            if (!fitted) return;
            if (m_glassOf != route) {
                m_glassOf = route;
                m_panes = m_craft.type == FleetBoat::Jet      ? BoatGlass::open(ScreenGate::jet, OpenScreen::jet)
                          : m_craft.type == FleetBoat::Angler ? BoatGlass::angler()
                          : m_craft.type == FleetBoat::Pilot  ? BoatGlass::pilot()
                          : m_craft                           ? BoatGlass::squall()
                          : hasSternDrives()                  ? BoatGlass::express()
                                                              : BoatGlass::open(ScreenGate::bowrider, OpenScreen::bowrider);
                m_glass.fit(m_panes);
            }
            // What her coat holds. In steady rain that says nothing of the rain, which has fallen on her all along.
            const auto& coat = coatOf(route);
            const float steady = m_showering ? 0.f : stormSky() ? 1.f : float(settings.rain) / float(Rain::High);
            for (std::size_t i = 0; i < m_panes.panes.size(); ++i) {
                m_glass.pane[i].water.dry();
                if (!m_panes.panes[i].eave)
                    m_glass.pane[i].water.scatter(.05f * std::max({coat.soaked, .6f * coat.wet, steady}));
                else
                    m_glass.pane[i].water.scatter(.05f * std::max(coat.soaked, .6f * coat.wet));
            }
            m_wiperPhase.fill(wipers().shown);
        }
        // Only read the finished job. At park, estimate the first pass from the water on the wiped
        // panes. Under way use what the rubber actually carries, holding it over each reversal.
        if (hasWipers()) {
            float collected = 0;
            for (std::size_t i = 0; i < m_panes.panes.size(); ++i) {
                if (!m_panes.panes[i].wipes()) continue;
                const auto& pane = m_glass.pane[i].water;
                float volume = 0; // cubic millimetres
                if (wipers().parked())
                    volume = .4f * float(pane.landed() - pane.drained() - pane.dried());
                else
                    for (const float v : pane.carried()) volume += v;
                collected = std::max(collected, std::max(volume, pane.sheet() * 1e4f));
            }
            // Estimated mix. About half a millilitre gives the full wet pass.
            m_wiperWater = std::max(std::clamp(collected / 500.f, 0.f, 1.f), m_wiperWater * std::exp(-dt / 2.f));
        }
        const auto& hull = m_boat.transform;
        glm::vec3 way(0);
        if (m_world && !m_hull.IsInvalid() && m_sail) {
            const auto v = m_world->bodies().GetLinearVelocity(m_hull);
            way = {v.GetX(), v.GetY(), v.GetZ()};
        }
        if (dt > 1e-4f) {
            const auto push = m_glassWay ? glm::clamp((way - *m_glassWay) / dt, -30.f, 30.f) : glm::vec3(0);
            m_glassPush += (push - m_glassPush) * (1.f - std::exp(-dt / .06f));
            m_glassWay = way;
        }
        const glm::vec3 before(hull * glm::vec4(m_panes.front, 1));
        const float far = glm::distance(camera.eye(), before);
        m_glass.shows = glm::smoothstep(26.f, 18.f, far);
        m_liveGlass = m_craft.liveGlass = m_glass.ready() && m_glass.shows > 0.f;
        m_glass.clock = float(std::fmod(sectionTime, 600.));

        const float rain = screenRain();
        const float falls = .0097f * std::pow(std::clamp(rain, 0.f, 1.f), 1.5f); // mm/s on level ground, 35 mm an hour at most
        const float sea = std::clamp(seaHeightAt(m_boat.position) / .8f, 0.f, 1.2f);
        float spray = .0022f * glm::smoothstep(4.f, 14.f, std::abs(m_boatSpeed)) * sea * std::sqrt(sea);
        const auto& blow = m_bowWater.blow();
        if (blow.count != m_glassBlow) m_glassSpray = 0.f;
        m_glassBlow = blow.count;
        const float litres = 1e3f * blow.volume;
        if (litres > m_glassSpray) {
            const float over = glm::smoothstep(1.5f, 4.5f, blow.speed) * glm::smoothstep(2.f, 11.f, m_boatSpeed);
            const auto from = (blow.place - glm::vec3(hull[3])) * glm::mat3(hull);
            seaOver(.007f * over * (litres - m_glassSpray), blow.count, from, blow.speed);
            m_glassSpray = litres;
        }
        const glm::vec3 air = windAt(before) - way, drops = air + glm::vec3(0, -6.5f, 0);
        const auto turned = glm::mat3(hull);
        const auto gate = m_panes.gate ? paneOf(0) : BoatGlass::Pane{};
        m_splashes.step(dt, m_glassSurge, m_panes, m_boatSpeed, air * turned, glm::vec3(0, -9.81f, 0) * turned,
                        m_roofWater, spray, [this](std::size_t i, const WetPane::Jet& jet) {
                            m_glass.pane[i].water.splash(jet);
                        }, m_panes.gate ? &gate : nullptr);

        const glm::vec3 pull = glm::vec3(0, -9.81f, 0) - m_glassPush;
        m_seas.air = std::max(0.f, glm::dot(air, glm::normalize(glm::vec3(hull[2]))));
        const float shown = wipers().shown;
        // The roof sheds the sea that came over it for some seconds, and the rain for as long as it falls (estimates).
        const float sheds = 260.f * m_roofWater + 9.f * std::pow(std::clamp(rain, 0.f, 1.f), 1.5f);
        m_roofWater *= std::exp(-dt / 2.f);
        m_seas.gate = m_panes.gate ? ScreenGate::swing(screenGate().share) : 0.f;
        // On an open boat rain falls on both faces of the glass, and only her folding top keeps it off.
        constexpr BoatGlass::Top jetTop{-BiminiTop::fore, -BiminiTop::aft, 1.f, BiminiTop::top};
        const auto* top = m_craft.type == FleetBoat::Jet && m_craft.bimini.share > .9f ? &jetTop : nullptr;
        const auto runs = [=, this](std::size_t i) {
            const auto& pane = i == 0 && m_panes.gate ? gate : m_panes.panes[i];
            auto& water = m_glass.pane[i].water;
            const glm::vec3 x = turned * pane.x, y = turned * pane.y, out = turned * pane.out;
            WetPane::Air on{.pull = pane.along(pull * turned),
                            .wind = pane.lee * pane.along(air * turned),
                            .rain = falls * std::max(0.f, -glm::dot(drops, out)) / 6.5f,
                            .spray = pane.takes * spray,
                            .runoff = pane.runoff * sheds,
                            .under = pane.under(drops * turned)};
            if (pane.still) {
                on.into = -glm::dot(air, out);
                on.still = *pane.still;
                on.half = pane.half;
            }
            if (pane.bent) {
                on.pullTurns = pane.turns(pull * turned);
                on.windTurns = pane.turns(pane.lee * air * turned);
            }
            if (pane.exposes) {
                on.rain = falls * BoatGlass::exposed(m_glassAir[i], pane, air * turned, drops * turned, pull * turned, top);
                on.field = &m_glassAir[i];
            }
            if (!pane.wipes()) return water.step(dt, on);
            const float from = std::exchange(m_wiperPhase[i], shown), to = shown < from ? shown + 1.f : shown;
            water.step(dt, on, [&](float share) {
                const auto edge = pane.edge(ScreenWipers::share(glm::mix(from, to, share)));
                return WetPane::Edge{edge.low, edge.high};
            });
        };
        // On a pane that is out of sight the time runs at a quarter, unless a sea stands on it. What is on it stays the
        // same mixture, so nothing gives it away when the view turns there.
        ++m_glassTurn;
        const auto rests = [this, spray](std::size_t i) {
            const auto& water = m_glass.pane[i].water;
            return !m_glass.seen[i] && spray < .05f && !water.incoming() && water.sheet() <= 0.f &&
                   (m_glassTurn + i) % 4 != 0;
        };
        // No pane knows of another, and nothing else needs them until they are drawn. So the frame goes on meanwhile.
        m_glassWork.jobs = m_jobs;
        m_glassWork.job =
            m_jobs->parallelFor("wet glass", unsigned(m_panes.panes.size()), 1, [runs, rests](unsigned first, unsigned end) {
                for (std::size_t i = first; i < end; ++i)
                    if (!rests(i)) runs(i);
            });
    }

    void shadeBoats() {
        // The hull picks up the colour of the current water. Keep the wash on the
        // lower strakes as the boat heaves, including on the physics-driven ride.
        const float light = settings.water == Water::Off ? 0.f : 1.f;
        if (m_island) m_scene->setInstanceColor(m_island, glm::vec4(1), glm::vec4(light, 0, 0, 0));
        if (m_strategy || m_harbour || m_cruiser) {
            const auto& sport = vessel(Vessel::Cruiser);
            const auto& coat = coatOf(0);
            const auto sea = coat.custom(hullBounce(sport.m_boat.position), m_desc.level + sport.m_boat.height);
            if (m_locker.lod >= 0)
                for (auto part : m_locker.cuts[m_locker.lod])
                    if (part.surface == m_lidPaint || part.surface == m_landingTeak)
                        m_scene->setInstanceColor(part.instance, glm::vec4(1), sea);
            const bool live = hasSternDrives() && takesSeas();
            const auto* seas = live ? &m_seas : nullptr;
            wetSport(live ? m_seas.apart(sectionTime) : glm::vec2(0));
            m_wetFinishes.pour(*m_scene, m_locker, coat, seas, sectionTime);
            m_sportRig.spray(*m_scene, m_wetFinishes, coat, sea, seas, sectionTime);
        }
        floatFleet();
        if (m_survey) {
            floatYardFleet();
            yardLines();
        }
        // Launches without a route take rain only.
        const auto rained = [&](LaunchGear& gear, const glm::mat4& at) {
            const float range = glm::distance(camera.eye(), glm::vec3(at[3]));
            gear.pose(*m_scene, at, range);
            if ((m_ashore.clock <= 0.f && m_ashore.soaked < 0.f) || range > 24.f) return;
            for (const auto* member : gear.members()) m_wetFinishes.pour(*m_scene, *member, m_ashore);
        };
        for (auto& stand : m_yardLaunches) rained(stand.gear, stand.transform);
        for (std::size_t berth = 0; berth < m_tenders.size(); ++berth) {
            auto& tender = m_tenders[berth];
#if CRUISER_SIM_LOD
            if (!sampleMoored(tender)) continue;
#endif
            place(tender);
            rained(tender.gear, tender.transform);
        }
        if (m_lampsOn) {
            updateRunningLights();
            for (const Lamp& l : m_lamps)
                if (l.onBoat && (m_strategy || m_harbour || (!isYacht() && m_cruiser == l.cruiserOnly))) placeLamp(l);
        }
    }

    // How high the sea stands over the crest of the Squall's collar where it is deepest, below zero while all of it is dry.
    std::optional<double> collarSea() const {
        if (m_craft.type != FleetBoat::Squall) return std::nullopt;
        float most = -10.f;
        for (const auto& tube : Rib::tubes)
            for (const float side : {-1.f, 1.f})
                for (const float along : {-.5f, 0.f, .5f}) {
                    const glm::vec3 p(m_boat.transform * glm::vec4(side * tube.centre.x, tube.centre.y + kHullCentre + Rib::tubeRadius,
                                                                   tube.centre.z + along * tube.length, 1));
                    most = std::max(most, m_desc.level + waterAt({p.x, p.z}) - p.y);
                }
        return double(most);
    }

    void fitDryHull(water::WaterDesc& desc) const {
        // Leave the cat's tunnel, outside footwells and flooded boats wet.
        desc.dryHull = {};
        if (isYacht() || flying() || capsized()) return;
        const auto apply = [&](const cockpit::Cut& cut) { desc.dryHull = cut.fit(m_boat.transform); };
        switch (m_craft.type) {
        case FleetBoat::Thunder: return apply(cockpit::thunder);
        case FleetBoat::Pilot:
            desc.dryHull = cockpit::pilotHull(m_boat.transform, [&](glm::vec3 p) { return seaLevel(p); });
            return;
        case FleetBoat::Angler: return apply(cockpit::angler);
        case FleetBoat::Jet: return apply(cockpit::jet);
        case FleetBoat::Sloop: return apply(cockpit::sloop);
        case FleetBoat::Squall: {
            const glm::vec3 eye(glm::inverse(m_boat.transform) * glm::vec4(camera.eye(), 1));
            return apply(cockpit::inSquall(eye) ? cockpit::squallCabin : cockpit::squall);
        }
        case FleetBoat::None: return apply(m_cruiser ? cockpit::sport : cockpit::launch);
        case FleetBoat::Tiki:
        case FleetBoat::Spark: return;
        }
    }

    // Squall's cut depends on the eye, and only now has the camera moved with the hull. The eye of the last
    // frame lies behind by the way of a frame: at 32 knots and 30 frames a second it was out of her wheelhouse, and the
    // sea stood on the sole.
    void refitDryHull() {
        if (m_craft.type != FleetBoat::Squall) return;
        fitDryHull(m_desc);
        m_scene->setWater(m_desc);
    }

    void floatThings() {
        const float t = float(sectionTime);
        if (m_poolRing) {
            const auto drift = m_poolAnchor + glm::vec3(0.29f * std::sin(0.38f * t), 0.013f * std::sin(2.78f * t),
                                                        0.19f * std::sin(t * 0.57f));
            m_scene->setTransform(m_poolRing,
                                  glm::rotate(placed(drift, glm::vec3(1), 0.22f + 0.37f * std::sin(0.32f * t)),
                                              0.036f * std::sin(2.14f * t), glm::vec3(1, 0, 0)));
        }
        evaluateWaves();
        if (m_sail)
            sail();
        else if (!m_harbour || !flying())
            place(m_boat, isYacht() ? &m_yachtRide : nullptr);
        if (m_harbour && !solo()) {
            swingAtAnchor();
            floatHarbour();
        }
        if (m_strategy && m_strategy->mission)
            for (int i = 0; i < int(lifelineRoutes.size()); ++i) floatParked(distressBerth(i));
        fitDryHull(m_desc);
        m_scene->setWater(m_desc);
#if CRUISER_SIM_LOD
        if (!m_simulationLod) {
#endif
            for (Floater& buoy : m_buoys) place(buoy);
            shadeBoats();
#if CRUISER_SIM_LOD
        }
#endif

        if (!m_harbour || !flying()) eachVessel([&] { vesselWake(); });
    }

    float washSize() const { return isYacht() ? 3.65f : m_cruiser ? 1.22f : 1.f; }

    float immersedDepth(glm::vec3 local) const {
        const glm::vec3 p(m_boat.transform * glm::vec4(local, 1));
        return m_desc.level + waterAt({p.x, p.z}) - p.y;
    }

    float pilotSprayRetreat() const {
        return cockpit::pilotRetreat(-immersedDepth(cockpit::pilotSprayDatum));
    }

    float keelClearance() const {
        float gap = std::numeric_limits<float>::max();
        if (m_craft.type == FleetBoat::Pilot) {
            for (auto keel : PilotDrive::keel) gap = std::min(gap, -immersedDepth(keel));
            return gap;
        }
        for (const auto& h : m_craft.dynamics.hulls)
            for (float station : {-.35f, 0.f, .35f}) {
                const auto keel = h.centre + glm::vec3(0, kHullCentre - h.draft, station * h.length);
                gap = std::min(gap, -immersedDepth(keel));
            }
        return gap;
    }

    // 0..1: how firmly the forward half of the keel lies in the sea. A bow in the air pushes no wave ahead of it.
    float bowPress() const {
        float depth = -1.f, draft = .5f;
        if (m_craft.type == FleetBoat::Pilot) {
            draft = PilotDrive::draft;
            for (auto keel : PilotDrive::keel)
                if (keel.z > -3.5f && keel.z < 1.f) depth = std::max(depth, immersedDepth(keel));
        } else if (m_craft) {
            for (const auto& h : m_craft.dynamics.hulls)
                for (float station : {-.30f, -.12f, .06f}) {
                    draft = h.draft;
                    depth = std::max(depth, immersedDepth(h.centre + glm::vec3(0, kHullCentre - draft, station * h.length)));
                }
        } else {
            draft = hullSpec().draft();
            for (float station : {-.60f, -.24f, .12f})
                depth = std::max(depth, immersedDepth({0, -draft, station * hullSpec().half.z}));
        }
        return glm::smoothstep(0.f, .4f * draft, depth);
    }
    float m_bowPress = 1.f;
    glm::vec2 bowPits() const {
        const auto& s = m_slam.sides();
        return {BowFan::pit(s[0].age, s[0].count ? s[0].speed : 0.f), BowFan::pit(s[1].age, s[1].count ? s[1].speed : 0.f)};
    }

    // The most water over the design waterline at the bow, the middle and the stern. A hull in the air reads less than
    // minus its draft.
    float rideDepth() const {
        const float reach = m_craft ? m_craft.dynamics.hulls.front().length * .35f : hullSpec().half.z * .7f;
        return std::max({immersedDepth({0, 0, -reach}), immersedDepth({0, 0, 0}), immersedDepth({0, 0, reach})});
    }

    // On the plane the water leaves the lower edge of the transom. `edge`: its middle, from the design waterline.
    void setTransom(int index, WakeId wake, glm::vec3 edge, float halfWidth, bool planing, float dt) {
        const auto& hull = m_boat.transform;
        const glm::vec3 p(hull * glm::vec4(edge, 1));
        const float immersed = planing ? std::max(immersedDepth(edge), 0.f) : 0.f;
        // Without a dry transom the wake solver takes her for a hull that floats, and presses her whole draught aside. A
        // stern that has left the sea at speed raised a hill of water a metre high under the flying boat. A sliver of an
        // edge tells it that she carries herself.
        const bool flies = planing && immersed <= 0.f && m_boatSpeed > 3.f;
        const quench::render::WakeTransom transom{
            .edge = {p.x, p.z},
            .halfWidth = halfWidth,
            .depth = m_dryTransoms[index].depth(immersed, planing ? m_boatSpeed : 0.f, flies, dt, dt < 0.f)};
        m_scene->setWakeTransom(wake, flies ? quench::render::WakeTransom{.edge = {p.x, p.z}, .halfWidth = .05f, .depth = .01f}
                                            : transom);
        const glm::vec3 ahead = -glm::normalize(glm::vec3(hull[2]));
        const float held = !flies && transom.depth > 0.f ? m_scene->wakeHollow(transom.edge) / transom.depth : 0.f;
        const float dry = glm::clamp(held, 0.f, 1.f);
        if (index == 0) {
            m_transomDry = dry;
            m_transomDepth = transom.depth;
        }
        m_wash.stern(index, {.edge = p,
                             .side = glm::vec3(hull[0]) * halfWidth,
                             .velocity = ahead * m_boatSpeed,
                             .dry = dry,
                             .depth = transom.depth,
                             .loads = m_wakeLoads});
    }
    std::array<DryTransom, 4> m_dryTransoms; // a hull each
    float m_transomDry = 0.f;   // 0..1: how far the sea has left the first hull's transom
    float m_transomDepth = 0.f; // m: how deep its lower edge runs
    // Behind a dry transom the screws' water runs astern on the bottom of a hollow instead of boiling up.
    float boilLift() const { return glm::mix(1.f, .15f, m_transomDry); }

    // The bow spray probe can lift clear on the high side of a turn.
    // Surface froth also peels off the wetted bottom farther aft. Approximate
    // each half of the V with two inboard samples of the running surface.
    glm::vec2 surfaceLoads(glm::vec2 bow, float halfBeam, float halfLength, float draft) const {
        if (m_boatSpeed <= 1.f) return bow;
        const auto side = [&](float sign, float spray) {
            constexpr float aftStrength = .46f;
            if (spray >= aftStrength) return spray;
            const auto wet = [&](float station) {
                const float depth = immersedDepth({sign * .5f * halfBeam, -.8f * draft, station * halfLength});
                return glm::smoothstep(0.f, .45f * draft, depth);
            };
            const float aft = .35f * wet(.25f) + .65f * wet(.78f);
            return std::max(spray, aftStrength * aft);
        };
        return {side(-1.f, bow.x), side(1.f, bow.y)};
    }

    void setVesselWake(Scene& scene, WakeId wake, glm::vec3 centre, glm::vec2 heading, float bowContact = 1.f,
                       glm::vec2 loads = glm::vec2(1.f), float fill = 1.f) {
        if (settings.waterWakes && settings.water != Water::Off && m_sail && !capsized()) {
            const auto& hull = m_boat.transform;
            const bool twin = m_model != Vessel::Bowrider;
            const float size = washSize();
            const float demand = std::abs(engineDemand());
            const float thrust = demand < 0.01f ? 0.f : demand;
            for (int j = 0; j < (twin ? 2 : 1); ++j) {
                auto& s = m_screws[j];
                s.pose = twin ? TwinDrive::hub(hull, isYacht(), j ? 1.f : -1.f, m_rudder, sportTrim()) : m_propPose;
                const glm::vec3 hub(s.pose[3]);
                s.axis = (m_throttle < 0.f ? -1.f : 1.f) * glm::vec3(s.pose[2]);
                // Start at the downstream rotor of each steerable drive. In reverse
                // the inboard screw is downstream. The yacht has a long platform.
                s.outlet = hub;
                if (m_model == Vessel::Cruiser && m_throttle > 0.f)
                    s.outlet += s.axis * TwinDrive::rotorSpacing;
                s.depth = thrust > 0.f ? m_desc.level + waterAt({s.outlet.x, s.outlet.z}) - s.outlet.y : 0.f;
                if (isYacht()) s.outlet += glm::vec3(hull[2]) * 5.3f;
                const float load = m_starters.pending(j) ? 0.f : thrust * glm::smoothstep(-0.15f, 0.18f, s.depth / size);
                // The bubble stream takes a moment to fill. Cut it immediately if the drive lifts clear.
                s.drive = load > s.drive ? glm::mix(s.drive, load, fill) : load;
            }
            const auto xz = [](glm::vec3 v) { return glm::vec2(v.x, v.z); };
            auto axis = m_screws[0].axis;
            if (isYacht() && m_throttle > 0.f) axis += glm::vec3(hull[0]) * (0.32f * m_rudder);
            scene.setWakeWithLoads(wake, centre, heading, m_boatSpeed, bowContact, loads,
                                   {.port = xz(m_screws[0].outlet),
                                    .starboard = xz(m_screws[1].outlet),
                                    .direction = xz(axis),
                                    .thrust = {m_screws[0].drive, twin ? m_screws[1].drive : 0.f},
                                    // Keep the shaft boils distinct at the yacht's 3.96 m spacing.
                                    .radius = isYacht() ? 1.22f : 0.44f * size,
                                    .rotorY = {m_screws[0].outlet.y, m_screws[1].outlet.y},
                                    .run = m_model == Vessel::Cruiser ? 1.30f : 0.f,
                                    .lift = boilLift()});
            return;
        } else {
            for (auto& s : m_screws) s.drive = 0.f;
        }
        scene.setWakeWithLoads(wake, centre, heading, capsized() ? 0.f : m_boatSpeed, bowContact, loads);
    }

    void vesselWake() {
        // The boat's wake and its spray follow its speed through the water: the body's when it is one, else what its
        // place changed by over the section's clock (a script that moves it).
        const glm::vec2 heading(-std::sin(m_boat.yaw), -std::cos(m_boat.yaw));
        const double passed = sectionTime - m_trailTime;
        const bool jumped =
            passed < -1e-5 || passed > 0.5 || m_trailTime < 0.0 || glm::distance(m_boat.position, m_trailFrom) > 3.0f;
        const bool selected = !m_strategy || m_strategy->selected == m_model;
        if (selected) m_mistDt = stormSky() && settings.water != Water::Off && passed > 0 && !jumped ? passed : 0;
        if (!m_sail && (passed > 1e-5 || jumped))
            m_boatSpeed = jumped ? 0.0f : glm::dot(m_boat.position - m_trailFrom, heading) / float(passed);
        m_trailTime = sectionTime;
        m_trailFrom = m_boat.position;
        // Selection and graphics changes clear particles but leave the
        // physical history of each Strategy hull and its falling water intact.
        if (jumped) {
            m_slam.reset();
            if (selected) m_bowWater.reset();
            if (selected) resetPropWash();
        }
        if (selected) m_sprayDt = jumped ? 0.f : glm::clamp(float(passed), 0.f, 0.1f);
        if (m_sail && !jumped && passed > 0.0) {
            const bool pilot = m_craft.type == FleetBoat::Pilot;
            const unsigned bank = craftOutboards(m_model);
            const float dt = float(passed);
            const unsigned screws = pilot ? PilotDrive::count : bank ? bank : hasSternDrives() ? 2u : 1u;
            for (unsigned i = 0; i < screws; ++i) {
                auto& phase = i ? m_otherPhases[i - 1] : m_propPhase;
                const float rpm = pilot || bank ? m_craft.dynamics.drives[i].rpm : m_starters.pending(i) ? 0.f : engineDemand();
                float step = dt * rpm * propSpeed();
                if (pilot || bank) {
                    // Stay below half a blade interval even on long frames. The Squall's have four blades too.
                    const float limit = pilot || bank == 2 ? .72f : .94f;
                    const float rate = pilot ? pilotShaftRate(i) : rpm * outboardPropSpeed;
                    step = limit * std::tanh(dt * rate / limit);
                }
                if (!capsized() && (hasOutboards() || (!m_craft && m_cruiser)) && std::abs(rpm) < .02f) {
                    const float wet = driveImmersion(*this, m_model, i);
                    const bool running = m_revs.crank[i] > 0;
                    const float beat = float(sectionTime) * 2 + i;
                    m_gearDrag[i] = IdleWater::drag(m_gearDrag[i], wet, running, beat, i, dt);
                    const float slip = IdleWater::slip(wet, m_boatSpeed, running, beat) + m_gearDrag[i];
                    step = glm::mix(dt * slip, step, glm::smoothstep(.0f, .02f, std::abs(rpm)));
                } else {
                    m_gearDrag[i] = 0.f;
                }
                phase = std::fmod(phase + step, glm::two_pi<float>());
            }
        }
        m_squallPanel.live = false;
        if (m_craft) {
            const auto pose = m_boat.transform;
            if (m_craft.rigged() && m_sail) {
                const auto wind = windAt(glm::vec3(pose[3]) + glm::vec3(0, 3.5f, 0));
                const auto v = m_world->bodies().GetLinearVelocity(m_hull);
                const auto apparent = wind - glm::vec3(v.GetX(), v.GetY(), v.GetZ());
                m_craft.trimCloth(sectionTime, glm::transpose(glm::mat3(pose)) * apparent);
            }
#ifdef CRUISER_STUDIO
            const float detailDistance = 0.f; // Keep the subject at its authored close level across cuts.
#else
            const float detailDistance = glm::distance(camera.eye(), glm::vec3(pose[3]));
#endif
            if (m_craft.aerials) bendAerials(*m_craft.aerials, pose, true);
            m_craft.place(*m_scans, pose, detailDistance, jumped ? 0.f : float(passed),
                          jumped || cameraCut, {m_displaySurface, m_throttle, m_boatSpeed, capsized(), m_sailSurface,
                                                m_bulkheadSurface, m_lampsOn, m_keyOff ? 0.f : m_revs.ratio(0),
                                                {m_propPhase, m_otherPhases[0]}});
            m_craft.layChain(*m_scans, pose, camera.eye(), coatOf(aboard()), jumped || cameraCut);
            lightCraft();
            runSquallDisplays();
            m_craft.drench(*m_scans, coatOf(aboard()), pose, &m_seas, sectionTime);
            const auto body = glm::translate(pose, glm::vec3(0, kHullCentre, 0));
            m_propPose = glm::translate(body, m_craft.dynamics.drives.front().outlet);
            const bool ski = m_craft.type == FleetBoat::Spark;
            const bool enabled = settings.waterWakes && settings.water != Water::Off && m_sail && !capsized();
            const bool jet = m_craft.type == FleetBoat::Jet;
            const bool pilot = m_craft.type == FleetBoat::Pilot;
            const bool touching = enabled && ((!ski && !jet && !pilot) || keelClearance() < 0.f);
            const float wakeSpeed = touching ? m_boatSpeed : 0.f;
            float bowContact = 1.f;
            glm::vec2 contact(1.f);
            float retreat = 0.f;
            if (!m_craft.rigged()) {
                if (jet && touching) {
                    // The Jet 190 waterline retreats on plane. Measure contact at
                    // the Saltwind forefoot and move only the pressure source aft.
                    const float stem = immersedDepth({0.f, -.182f, -1.69f});
                    bowContact = glm::smoothstep(0.f, .182f, stem);
                    retreat = glm::smoothstep(3.f, 9.f, m_boatSpeed) * (.31f + .47f * (1.f - bowContact));
                }
                if (ski && touching) {
                    // Saltwind Skipper sections, relative to the design waterline.
                    // Probe the rising keel and both lifting strakes against the
                    // incident sea. A dry bow can still leave an aft sheet on plane.
                    bowContact = glm::smoothstep(0.f, .108f, immersedDepth({0.f, -.108f, -.785f}));
                    const auto rail = [&](float sign) {
                        const auto wet = [&](float x, float y, float z) {
                            return glm::smoothstep(0.f, .07f, immersedDepth({sign * x, y, z}));
                        };
                        const float fore = wet(.28f, -.14f, -.344f);
                        const float aft = wet(.29f, -.174f, .553f);
                        // The inner edge by the intake stays wet deeper into a turn.
                        const float inner = wet(.18f, -.21f, .902f);
                        return std::max(.35f * fore + .65f * aft, .32f * inner);
                    };
                    contact = {rail(-1.f), rail(1.f)};
                    retreat = glm::smoothstep(3.f, 10.f, m_boatSpeed) * (.16f + .24f * (1.f - bowContact));
                }
                const auto scale = m_craft.type == FleetBoat::Thunder ? glm::vec3(1.10f, 1.15f, 1.94f)
                                   : pilot                            ? cockpit::pilotSprayScale
                                   : m_craft.harbourHull()            ? glm::vec3(1.23f, 1.1f, 1.26f)
                                   : m_craft.type == FleetBoat::Squall  ? glm::vec3(1.06f, 1.f, 1.32f)
                                   : ski                              ? glm::vec3(.49f, .39f, .34f)
                                                                      : glm::vec3(1.05f, .89f, .9f);
                const float sprayRetreat = pilot ? pilotSprayRetreat() : ski ? retreat : 0.f;
                // Zero feed in flight without resetting the particles already in the air.
                const auto spray = bowSpray().update(
                    *m_scene,
                    {.profile = pilot ? BowSprayProfile::Planing : BowSprayProfile::Runabout,
                     .hull = glm::translate(pose, glm::vec3(0, 0, sprayRetreat)),
                     .speed = wakeSpeed,
                     .dt = float(passed),
                     .density = settings.particleDensity,
                     .enabled = enabled,
                     .jumped = jumped,
                     .scale = scale},
                    pose, shelter(), bowPits(), [this](glm::vec2 p) { return m_desc.level + waterAt(p); });
                if (ski) {
                    // The runabout's forward probes may already be clear while the
                    // stern still cuts water. Retain the strake spray on that side.
                    contact *= glm::clamp(spray, glm::vec2(.55f), glm::vec2(.82f));
                    bowContact *= .55f;
                } else {
                    const auto& h = m_craft.dynamics.hulls.front();
                    // The Squall runs on her bottom between the chines. Her hull in the physics is a little wider.
                    const float beam = m_craft.type == FleetBoat::Squall ? 1.80f : h.beam;
                    contact = surfaceLoads(spray, .5f * beam, .5f * h.length, h.draft);
                }
            }
            if (!ski && !jet) bowContact = bowPress();
            m_bowPress = bowContact;
            m_wakeLoads = touching ? contact : glm::vec2(0.f);
            const float full = ski ? 4250.f : m_craft.rigged() ? 850.f : m_craft.type == FleetBoat::Squall ? 11000.f
                              : pilot ? 14500.f : 8200.f;
            const float radius = ski ? .19f : m_craft.rigged() ? .23f : .38f;
            m_craftWash = DriveWash::measure(body, m_craft.dynamics.drives, m_craft.control.helm,
                                             touching ? 1.f / full : 0.f, radius, m_craft.shaftAngle());
            if (pilot) {
                // Steer only the forward flow downstream of each fixed screw.
                // The initial direction at the disc stays on the shaft line.
                auto& wash = m_craftWash.surface;
                glm::vec2 along{};
                for (unsigned i = 0; i < PilotDrive::count; ++i) {
                    const auto& s = m_craftWash.streams[i];
                    const float throwAngle = m_craft.control.helm * m_craft.dynamics.foils[i].helm;
                    const float turn = m_craft.dynamics.drives[i].load > 0 ? PilotDrive::deflection(throwAngle) : 0.f;
                    const auto trail = s.axis + glm::vec3(pose[0]) * turn;
                    along += glm::vec2(trail.x, trail.z) * s.strength;
                }
                if (glm::length(along) > .0001f) wash.direction = glm::normalize(along);
            }
            // Once the pump throws a free jet, its moving volume supplies much of the white water.
            // Estimate only the residual foam to leave in the surface map after it lands.
            if (!m_craft.dynamics.drives.empty() &&
                m_craft.dynamics.drives.front().type == BoatDynamics::Propulsion::Waterjet)
                m_craftWash.surface.foam *= 1.f - .58f * glm::smoothstep(3.f, 10.f, wakeSpeed);
            for (size_t i = 0; i < m_craftWakes.size(); ++i) {
                const auto& h = m_craft.dynamics.hulls[i];
                glm::vec3 centre(pose * glm::vec4(h.centre + glm::vec3(0, kHullCentre, 0), 1));
                centre -= glm::vec3(heading.x, 0, heading.y) * retreat;
                // The cat has two hulls and a single auxiliary on the bridge.
                auto wash = m_craftWash.surface;
                wash.lift = std::min(wash.lift, boilLift());
                if (i != 0) wash.thrust = {};
                m_scene->setWakeWithLoads(m_craftWakes[i], centre, heading, wakeSpeed, bowContact, m_wakeLoads, wash);
                setTransom(int(i), m_craftWakes[i], m_craft.transomEdge(h), .5f * h.beam,
                           touching && h.planingSpeed > 0.f, jumped ? -1.f : float(passed));
            }
            return;
        }
        if (m_model == Vessel::Bowrider) driveBowrider(*this);
        const bool active = settings.waterWakes && settings.water != Water::Off && !capsized();
        const auto profile = isYacht()   ? BowSprayProfile::Displacement
                             : m_cruiser ? BowSprayProfile::Planing
                                         : BowSprayProfile::Runabout;
        // The Bowrider's fine entry only fills out by the middle of the bow. Under way the engine's profile meets it there.
        const float entry = m_cruiser || isYacht() ? 0.f : .8f * (1.f - glm::smoothstep(3.f, 8.f, m_boatSpeed));
        const auto spray = bowSpray().update(*m_scene,
                                             {.profile = profile,
                                              .hull = glm::translate(m_boat.transform, glm::vec3(0, 0, entry)),
                                              .speed = m_boatSpeed,
                                              .dt = float(passed),
                                              .density = settings.particleDensity,
                                              .enabled = active,
                                              .jumped = jumped},
                                             m_boat.transform, shelter(), bowPits(), [this](glm::vec2 p) { return m_desc.level + waterAt(p); });
        const auto& hull = hullSpec();
        m_wakeLoads = active ? surfaceLoads(spray, hull.half.x, hull.half.z, hull.draft()) : glm::vec2(0.f);
        float bowContact = bowPress();
        if (m_cruiser && m_boatSpeed > 1.f && active) {
            // At the raked stem, sample nearer the keel than the spray roots.
            // A rising bow can clear a trough while the propellers keep churning.
            const float depth = immersedDepth({0, -0.65f, -5.55f});
            bowContact = glm::smoothstep(-0.02f, 0.56f, depth);
        }
        m_bowPress = bowContact;
        const glm::vec3 wakeAt(m_boat.position.x, m_desc.level, m_boat.position.y);
        if (strategyFoam() && passed > 0 && !capsized()) {
            const float length = isYacht() ? 15.f : m_cruiser ? 6.f : 2.4f;
            const float width = isYacht() ? 4.3f : m_cruiser ? 2.65f : 1.45f;
            m_trails.emit(int(m_model), m_boat.position - length * heading, heading, width, jumped ? 0.f : m_boatSpeed);
        }

        if (isYacht()) {
            setVesselWake(*m_scene, m_yachtWake, wakeAt, heading, 1.f, m_wakeLoads);
            return;
        }
        if (m_cruiser) {
            poseCruiser(*this);
            const float dt = jumped || passed <= 1e-5 ? 0.f : std::min(float(passed), 0.1f);
            // The stern moved aft while the bow spray roots stayed fixed.
            const auto centre = wakeAt - glm::vec3(heading.x, 0, heading.y) * (Cruiser::aftExtension * 0.5f);
            setVesselWake(*m_scene, m_cruiserWake, centre, heading, bowContact, m_wakeLoads,
                          jumped ? 1.f : -std::expm1(-10.f * dt));
            setTransom(0, m_cruiserWake, {0, -.68f, Cruiser::transom}, 1.62f, active, jumped ? -1.f : float(passed));
            return;
        }
        setVesselWake(*m_scene, m_wake, wakeAt, heading, bowContact, m_wakeLoads);
        setTransom(0, m_wake, {0, Bowrider::hullOrigin.y, 2.57f}, 1.07f, active, jumped ? -1.f : float(passed));
    }

    WashStreams m_wash;
    IdleWater m_idleWater;
    AnchorWater m_anchorWater;
    SandCloud m_sand;
    SlamBurst m_burst;
    BowWater m_bowWater;
    bool m_showBowWater = true, m_showBowFan = true, m_showBurst = true;
    BoatGlass m_panes; // of the boat at hand
    WetGlass m_glass;  // the water on them
    std::array<WetPane::Air::Field, BoatGlass::most> m_glassAir; // round the corners of those that have some
    int m_glassOf = -1;                                          // the boat by her route
    float m_roofWater = 0.f; // mm of a sea that still runs off it
    std::array<float, BoatGlass::most> m_wiperPhase{}; // as each pane has last seen it
    float m_glassSpray = 0.f; // m_glassSpray: litres of the blow that have been counted
    int m_glassRoute = -1;
    static constexpr int airRoute = 1000;         // that of the aircraft: no boat has it
    boatwater::Coat m_airCoat;                    // the water on her, not known yet while `soaked` is below 0
    bool m_airGlass = false;                      // WetGlass.h draws that on her panes
    bool m_liveGlass = false; // WetGlass.h draws the water on the panes of the boat at hand
    std::size_t m_glassBlow = 0;
    GlassSurge::Pattern m_glassSurge = GlassSurge::Pattern::Fan;
    std::optional<glm::vec3> m_glassWay;
    glm::vec3 m_glassPush{};
    GlassSurge m_splashes;
    boatwater::Seas m_seas; // over all that lies outside
    const HullSlam::Impact& hardest() const {
        const auto& s = m_slam.sides();
        return s[0].speed * s[0].volume > s[1].speed * s[1].volume ? s[0] : s[1];
    }
    // The bottom of the boat as the blows of the sea find it.
    HullSlam::Hull slamHull() const {
        if (m_craft && !m_craft.dynamics.hulls.empty()) {
            const auto& first = m_craft.dynamics.hulls.front();
            HullSlam::Hull bottom{first.centre, first.length, first.beam, first.draft};
            if (m_craft.dynamics.hulls.size() > 1) { // the cat: a side is a hull
                bottom.beam += 2.f * std::abs(first.centre.x);
                bottom.centre.x = 0;
            }
            return bottom;
        }
        const auto& h = hullSpec();
        return {{0, h.draft() - h.half.y, 0}, 2.f * h.half.z, 2.f * h.half.x, h.draft()};
    }
    PassId m_streamPass{};
    DriveWash m_craftWash;
    float seaLevel(glm::vec3 at) const { return m_desc.level + waterAt({at.x, at.z}); }
    // As the sea is drawn, with the hollow behind a hull on the plane.
    float washLevel(glm::vec3 at) const { return seaLevel(at) - m_scene->wakeHollow({at.x, at.z}); }
    WashPlume::Medium washMedium() const {
        // The surface at the lens, as a plane.
        const glm::vec3 eye = camera.eye();
        constexpr float step = .12f;
        const float base = seaLevel(eye);
        const auto local = waterMedium(m_boat.position);
        return {.absorption = glm::vec3(local.absorption),
                .scattering = glm::vec3(local.scattering),
                .eye = eye,
                .lens = {base, (seaLevel(eye + glm::vec3(step, 0, 0)) - base) / step,
                         (seaLevel(eye + glm::vec3(0, 0, step)) - base) / step},
                .bed = bottomAt(m_boat.position),
                .segments = settings.water == Water::Low ? 2 : settings.water == Water::High ? 4 : 3};
    }
    particles::ParticleDesc frothDesc() const { return WashStreams::dropDesc(isYacht() ? 2.2f : 1.f); }

    void resetPropWash() {
        m_idleWater.clear(*m_scene);
        m_anchorWater.clear(*m_scene);
        m_sand.clear(*m_scene);
        m_burst.clear(*m_scene);
        for (auto id : {m_froth, m_crestSpray, m_bubbles, m_anchorDrops}) m_scene->restartParticles(id);
        m_wash.clear(*m_scene);
    }

    // The Jet 190 splits its flow at the reversing gate. The other pumps turn it down and forward.
    void feedWaterjet(int index, const BoatDynamics::Drive& d) {
        const auto& hull = m_boat.transform;
        const float full = 1025.f * glm::quarter_pi<float>() * d.diameter * d.diameter * d.jetSpeed;
        const float pump = glm::smoothstep(.03f, .52f, d.rpm) * std::sqrt(glm::clamp(d.massFlow / full, 0.f, 1.f));
        const auto level = [this](glm::vec3 p) { return washLevel(p); };
        const float helm = m_craft.control.helm * d.helm;
        if (m_craft.type != FleetBoat::Jet) {
            const float turn = 2.5f * glm::smoothstep(0.f, 1.f, d.bucket);
            const glm::vec3 aft(std::sin(helm) * std::cos(turn), -std::sin(turn), std::cos(helm) * std::cos(turn));
            m_wash.nozzle(index,
                          {.mouth = m_craftWash.streams[std::size_t(index)].hub, .axis = glm::normalize(glm::mat3(hull) * aft),
                           .radius = .5f * d.diameter, .speed = d.exitSpeed * (1.f - .3f * d.bucket), .strength = pump},
                          level);
            return;
        }
        using Boat = FleetBoat;
        const auto nozzle = hull * Boat::nozzlePose(Boat::singleJet, helm);
        const float diverted = glm::smoothstep(.36f, .94f, d.bucket);
        m_wash.nozzle(0,
                      {.mouth = glm::vec3(nozzle * glm::vec4(Boat::singleJet + Boat::singleScale * Boat::throat, 1)),
                       .axis = glm::vec3(nozzle[2]), .radius = Boat::singleBore, .speed = d.exitSpeed,
                       .strength = pump * (1.f - diverted)},
                      level);
        // The two lips belong to the moving gate. Their axes rotate past
        // vertical as the gate deploys and send water clear of the keel.
        const auto hinge = Boat::singleJet + Boat::singleScale * Boat::scoopPin;
        const auto gate =
            glm::rotate(glm::translate(nozzle, hinge), d.bucket * Boat::deflectorTravel, glm::vec3(1, 0, 0));
        for (int i : {1, 2}) {
            const float sign = i == 1 ? -1.f : 1.f;
            m_wash.nozzle(i,
                          {.mouth = glm::vec3(gate * glm::vec4(Boat::singleScale * glm::vec3(.11f * sign, .04f, .344f), 1)),
                           .axis = glm::mat3(gate) * glm::normalize(glm::vec3(.49f * sign, -.77f, .44f)),
                           .radius = Boat::singleBore * .72f, .speed = d.exitSpeed * .71f,
                           .strength = pump * diverted * .7f},
                          level);
        }
    }

    void feedPropeller(int index, glm::vec3 hub, glm::vec3 axis, float size, float load, float rate, float hand,
                       float push = 0.f) {
        // Air is drawn from the surface when the blades run shallow.
        const float depth = (seaLevel(hub) - hub.y) / size;
        const glm::vec3 side(m_boat.transform[0]);
        const float off = glm::dot(hub - glm::vec3(m_boat.transform[3]), side);
        m_wash.rotor(index,
                     {.hub = hub,
                      .axis = axis,
                      .size = size,
                      .load = load * glm::smoothstep(-.15f, .18f, depth),
                      .rate = rate,
                      .push = push,
                      .hand = hand,
                      .vent = 1.f - glm::smoothstep(.52f, 1.24f, depth),
                      .plane = isYacht() ? 0.f : m_transomDry,
                      .gather = side * (-.49f * off)},
                     [this](glm::vec3 p) { return washLevel(p); });
    }

    void feedWash() {
        if (!m_sail) return;
        if (m_craft) {
            const auto& drives = m_craft.dynamics.drives;
            for (std::size_t i = 0; i < std::min(drives.size(), m_craftWash.streams.size()); ++i) {
                // DriveWash keeps port, starboard, centre.
                const int j = i == 0 ? 0 : i + 1 == drives.size() ? 1 : 2;
                const auto& d = drives[i];
                const auto& s = m_craftWash.streams[std::size_t(j)];
                if (d.type == BoatDynamics::Propulsion::Waterjet) feedWaterjet(j, d);
                else {
                    const bool pilot = m_craft.type == FleetBoat::Pilot;
                    const float rate = pilot ? pilotShaftRate(i) : d.rpm * outboardPropSpeed;
                    const float hand = pilot ? -PilotDrive::side(i) : j == 0 && drives.size() > 1 ? -1.f : 1.f;
                    // The diesels exhaust above water. Their screws make an
                    // aerated trail only while transferring momentum to water.
                    const float load = pilot ? std::sqrt(s.strength) : std::min(std::abs(d.rpm), 1.f);
                    feedPropeller(j, s.hub, s.axis, d.diameter / .36f, load, std::abs(rate), hand, DriveWash::push(d));
                }
            }
            return;
        }
        const bool twin = m_model != Vessel::Bowrider;
        for (int j = 0; j < (twin ? 2 : 1); ++j) {
            const auto& s = m_screws[std::size_t(j)];
            auto axis = s.axis;
            // The rudder behind the yacht's fixed shaft turns the slipstream.
            if (isYacht() && m_throttle > 0.f)
                axis = glm::normalize(axis + glm::vec3(m_boat.transform[0]) * (.32f * m_rudder));
            feedPropeller(j, m_model == Vessel::Cruiser ? s.outlet : glm::vec3(s.pose[3]), axis, washSize(), s.drive,
                          std::abs(engineDemand()) * propSpeed(), twin && !j ? -1.f : 1.f);
        }
    }

    void idleWater(float away, float density) {
        const bool jet = m_craft.type == FleetBoat::Jet || m_craft.type == FleetBoat::Spark;
        const bool pilot = m_craft.type == FleetBoat::Pilot;
        const float amount = (1.f - glm::smoothstep(.6f, 3.2f, std::abs(m_boatSpeed))) *
                             (1.f - glm::smoothstep(24.f, 46.f, away));
        if (!m_sail || !amount || flying() || m_car || (!hasOutboards() && !hasSternDrives() && !jet && !pilot)) {
            m_idleWater.clear(*m_scene);
            return;
        }
        m_idleWater.count = 0;
        const auto count = jet ? m_craft.dynamics.drives.size() : engineCount(m_model);
        for (auto i = count; i < m_idleWater.sources.size(); ++i) m_idleWater.sources[i].clear(*m_scene);
        for (unsigned i = 0; i < count; ++i) {
            IdleWater::Outlet out{};
            if (pilot) {
                // A wave can submerge a transom outlet. Never add hub
                // exhaust or propeller thrust in neutral on the fixed shafts.
                out.at = glm::vec3(m_boat.transform * glm::vec4(PilotDrive::exhaust(i), 1));
                out.axis = glm::mat3(m_boat.transform) * PilotDrive::exhaustAxis(i);
                out.wet = glm::smoothstep(-.073f, .073f, washLevel(out.at) - out.at.y);
                out.load = std::abs(m_craft.dynamics.drives[i].rpm);
            } else if (jet) {
                // Jet 190 already models idle momentum. Spark approximates the balanced gate
                // visually at idle without adding a force to the boat.
                const auto& d = m_craft.dynamics.drives[i];
                out.jet = true;
                out.at = m_craftWash.streams[i].hub;
                out.axis = glm::mat3(m_boat.transform) * glm::vec3(std::sin(d.helm * m_craft.control.helm), 0,
                                                                   std::cos(d.helm * m_craft.control.helm));
                out.wet = driveImmersion(*this, m_model, i);
                out.load = std::abs(d.rpm);
            } else {
                const auto hub = driveHub(*this, m_model, i);
                out.axis = hub[2];
                out.at = glm::vec3(hub[3]) + out.axis * (m_cruiser ? TwinDrive::rotorSpacing + .1f : .09f);
                out.wet = glm::smoothstep(0.f, .075f, washLevel(out.at) - out.at.y);
                out.load = m_craft ? std::abs(m_craft.dynamics.drives[i].rpm) : std::abs(engineDemand());
            }
            out.running = !m_keyOff && m_revs.crank[jet ? 0 : i] > (pilot ? .5f * PilotDrive::idle : 0.f);
            m_idleWater.update(*m_scene, i, out, float(sectionTime), m_sprayDt, amount, m_bubbles, density,
                               m_washCurrent);
        }
    }

    // m: half her greatest beam, where thrown water passes her. The box that floats her is narrower. The boats of the
    // great bay as Yard::fenders has them, measured on the models.
    float slamBeam() const {
        switch (m_craft.type) {
        case FleetBoat::Squall: {
            float most = 0;
            for (const auto& tube : Rib::tubes) most = std::max(most, std::abs(tube.centre.x) + Rib::tubeRadius);
            return most;
        }
        case FleetBoat::Angler: return 1.40f;
        case FleetBoat::Pilot: return PilotDrive::halfBeam;
        case FleetBoat::Jet: return 1.21f;
        case FleetBoat::None: return isYacht() ? 3.04f : m_cruiser ? 2.10f : 1.31f;
        default: return m_boat.halfWidth + .10f; // the flare, an estimate
        }
    }

    // What keeps the water of the bow off the people on board, measured on the models in the frame of the waterline.
    BowWater::Shelter shelter() const {
        BowWater::Shelter s{.beam = slamBeam() - .10f, .stem = m_boat.halfLength};
        const auto house = [&](float stem, float deck, float width, float foot, float front, float rake, float top, float aft) {
            s.stem = stem;
            s.deck = deck;
            s.width = width;
            s.foot = foot;
            s.front = front;
            s.rake = rake;
            s.top = top;
            s.aft = aft;
        };
        switch (m_craft.type) {
        // Her pack lies .74 m further aft than her body (RibFrame::aft). The middle of her glass stands foremost.
        case FleetBoat::Squall: house(5.89f, 1.20f, 1.02f, 1.27f, -2.77f, .90f, 2.02f, 1.f); break;
        case FleetBoat::Jet: house(2.90f, .86f, 1.11f, .83f, -.91f, .45f, 1.33f, 1.7f); break;
        case FleetBoat::Angler: house(4.31f, 1.15f, .74f, 1.51f, -.83f, .42f, 2.34f, 1.2f); break;
        case FleetBoat::Pilot: return cockpit::pilotBow;
        case FleetBoat::Thunder: house(7.05f, .95f, 1.05f, .95f, -1.60f, 1.4f, 1.68f, 3.0f); break;
        case FleetBoat::Spark: s.stem = 1.39f, s.deck = .52f; break;
        case FleetBoat::Sloop: s.stem = 3.45f, s.deck = .95f; break;
        case FleetBoat::Tiki: s.stem = 3.96f, s.deck = .85f; break;
        case FleetBoat::None:
            if (isYacht())
                house(19.6f, 3.0f, 2.9f, 3.2f, -9.2f, 5.f, 7.4f, 14.f);
            else if (m_cruiser)
                house(7.38f, 1.45f, 1.52f, 1.62f, -2.95f, 2.2f, 2.67f, 3.9f);
            else
                house(3.28f, .98f, 1.13f, 1.045f, -1.28f, .48f, 1.415f, 1.7f);
        }
        if (hasScreenGate() && ScreenGate::swing(screenGate().share) > .3f) s.gate = ScreenGate::joint;
        return s;
    }
    // What the hull throws up where it lands and what comes over the bow.
    void slamSpray(float density, bool submerged, float away) {
        if (m_strategy || !m_world || m_hull.IsInvalid()) return;
        const auto v = m_world->bodies().GetLinearVelocity(m_hull);
        const glm::vec3 ahead(-std::sin(m_boat.yaw), 0, -std::cos(m_boat.yaw));
        // The wind close over the waves is about half of what the weather has at 10 m.
        const glm::vec3 wind = .55f * windAt(glm::vec3(m_boat.transform[3]) + glm::vec3(0, 2.f, 0));
        const auto shape = shelter();
        m_bowWater.update({.hull = m_boat.transform,
                           .velocity = m_sail ? glm::vec3(v.GetX(), v.GetY(), v.GetZ()) : glm::vec3(0),
                           .wind = glm::vec3(wind.x, 0, wind.z),
                           .dt = m_sprayDt,
                           .density = density,
                           .drawn = !submerged && away < 90.f},
                          shape);
        m_burst.update(*m_scene, m_slam.sides(),
                       {.velocity = m_sail ? glm::vec3(v.GetX(), v.GetY(), v.GetZ()) : glm::vec3(0),
                        .ahead = ahead,
                        .starboard = glm::vec3(-ahead.z, 0, ahead.x),
                        .up = glm::vec3(m_boat.transform[1]),
                        .middle = glm::vec3(m_boat.transform[3]),
                        .half = {slamBeam(), shape.stem},
                        .wind = glm::vec3(wind.x, 0, wind.z),
                        .absorption = glm::vec3(waterMedium(m_boat.position).absorption),
                        .dt = m_sprayDt,
                        .density = density,
                        .looks = settings.water == Water::Low ? 12 : settings.water == Water::High ? 20 : 16,
                        .mist = glm::mix(.38f, 1.f, glm::smoothstep(2.5f, 13.f, away)),
                        .drawn = m_showBurst && !submerged && away < 260.f});
    }

    void vesselSpray() {
        const auto eye = camera.eye();
        const bool submerged = eye.y < seaLevel(eye);
        const bool active = settings.water != Water::Off && settings.waterWakes && !capsized();
        if (active != m_washEnabled)
            resetPropWash();
        else if (submerged != m_lensWet)
            // Particles composite after the water pass. Never draw the air layer through the interface.
            for (auto id : {m_froth, m_crestSpray, m_bubbles, m_anchorDrops}) m_scene->restartParticles(id);
        if (submerged && !m_lensWet && stormSky()) m_scene->restartParticles(m_mist);
        m_lensWet = submerged;
        m_washEnabled = active;
        if (!m_craft)
            for (auto& spray : m_bowSprays) spray.finishFrame(*m_scene, submerged);
        else if (!m_craft.rigged())
            bowSpray().finishFrame(*m_scene, submerged || !m_showBowFan);
        m_scene->setParticlesVisible(m_froth, active && !submerged);
        m_scene->setParticlesVisible(m_crestSpray, active && !submerged);
        m_scene->setParticlesVisible(m_anchorDrops, active && !submerged);
        m_scene->setParticlesVisible(m_bubbles, active && submerged);
        if (!active) return;
        const float away = glm::distance(eye, glm::vec3(m_boat.transform[3]));
        const float density = glm::clamp(settings.particleDensity, 0.f, 1.f);
        idleWater(away, submerged ? density : 0.f);
        const auto level = [this](glm::vec3 p) { return washLevel(p); };
        m_anchorWater.update(*m_scene, m_craft.anchor,
                             {m_sprayDt, density * (1.f - glm::smoothstep(50.f, 90.f, away)), submerged, m_bodyCurrent, m_anchorDrops,
                              m_bubbles}, m_sprayRandom, level);
        slamSpray(density, submerged, away);
        m_sand.update(*m_scene, m_craft.anchor, washMedium(), m_bodyCurrent,
                      submerged ? 1.f - glm::smoothstep(14.f, 22.f, away) : 0.f, m_sprayDt);
        m_wash.begin({.medium = washMedium(), .current = m_washCurrent, .dt = m_sprayDt,
                      .amount = 1.f - glm::smoothstep(70.f, 130.f, away)});
        feedWash();
        m_wash.finish(*m_scene, level);
        if (submerged)
            m_wash.bubbles(*m_scene, m_bubbles, m_sprayRandom, density, level);
        else {
            m_wash.drops(*m_scene, m_froth, m_sprayRandom, density, level);
            m_wash.crests(*m_scene, m_crestSpray, m_sprayRandom, density, level);
        }
    }

    // ---- the boat under way

    void setSail(bool on) {
        if (!m_scene) return;
        if (!on && m_helm) releaseHelm();
        if (on == m_sail) return;
        m_sail = on;
        m_flood = 0.f;
        if (on) {
            const bool createWorld = !m_world;
            // Every wall, box and house of the port is a body of its own: some 2,300, and more than Jolt's usual 2,048.
            if (createWorld) m_world = std::make_unique<PhysicsWorld>(m_jobs, PhysicsWorld::Settings{.maxBodies = 8192});
            if (createWorld && m_survey) m_yard.build(*m_world, m_desc.level), m_docks.build(*m_world, m_desc.level);
            if (createWorld && !openSea()) {
                // The pier, one block down into the bed: the boat does not pass through it.
                const JPH::BodyCreationSettings pier(
                    new JPH::BoxShape(JPH::Vec3(Pier::halfWidth + 0.25f, 4.0f, Pier::length * 0.5f + 0.12f)),
                    JPH::RVec3(kPierFoot.x, kPierFoot.y - 4.0f, kPierFoot.z - Pier::length * 0.5f - 0.12f),
                    JPH::Quat::sIdentity(), JPH::EMotionType::Static, PhysicsLayers::kStatic);
                m_world->bodies().CreateAndAddBody(pier, JPH::EActivation::DontActivate);
            }
            if (isYacht()) trimYacht();
            JPH::BodyCreationSettings hull(
                new JPH::BoxShape(JPH::Vec3(hullSpec().half.x, hullSpec().half.y, hullSpec().half.z)),
                JPH::RVec3(m_boat.position.x, m_desc.level + m_boat.height + kHullCentre, m_boat.position.y),
                launchRotation(), JPH::EMotionType::Dynamic, PhysicsLayers::kMoving);
            hull.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            m_yard.takeHelm(), m_docks.takeHelm();
            m_ships.closest = 1.f;
            hull.mMassPropertiesOverride.mMass = hullSpec().mass;
            // The water's own drag is quadratic and leaves a slow bobbing for long: some damping calms it.
            hull.mLinearDamping = hullDamping();
            hull.mAngularDamping = kTurnDamping;
            hull.mAllowSleeping = false;
            m_hull = m_world->bodies().CreateAndAddBody(hull, JPH::EActivation::Activate);
            m_owed = 0.0;
            m_sailTime = sectionTime;
            m_waterplane.reset();
            readHull(1.0f);
        } else {
            m_world->bodies().RemoveBody(m_hull);
            m_world->bodies().DestroyBody(m_hull);
            m_buoyancy.clear();
            m_hull = JPH::BodyID();
            m_throttle = m_rudder = 0.0f;
            m_boatSpeed = 0.0f;
            m_yachtRide = {};
            m_boat.position = mooring();
            m_boat.yaw = isYacht() ? glm::radians(kYachtYaw) : kMooredYaw;
            m_trailTime = -1.0;
        }
    }

    void trimYacht() {
        m_yachtRide = {};
        place(m_boat, &m_yachtRide);
    }

    JPH::Quat launchRotation() const {
        if (!isYacht()) return JPH::Quat::sRotation(JPH::Vec3::sAxisY(), m_boat.yaw);
        const auto q = glm::quat_cast(glm::mat3(m_boat.transform));
        return {q.x, q.y, q.z, q.w};
    }

    // A script put the boat somewhere else: the body goes there, at rest.
    void moveHull() {
        m_yard.takeHelm(), m_docks.takeHelm();
        if (madeFast()) m_madeFast[aboard()].reset();
        m_deckCamera = {};
        m_lanyard = {};
        m_lanyardPace.reset();
        m_flood = 0.f;
        m_trailTime = -1.0;
        if (!m_sail) {
            m_yachtRide = {};
            return;
        }
        JPH::BodyInterface& bodies = m_world->bodies();
        if (isYacht()) trimYacht();
        const float height = isYacht() ? m_boat.height : waterAt(m_boat.position) + 0.02f;
        bodies.SetPositionAndRotation(
            m_hull, JPH::RVec3(m_boat.position.x, m_desc.level + height + kHullCentre, m_boat.position.y),
            launchRotation(), JPH::EActivation::Activate);
        bodies.SetLinearAndAngularVelocity(m_hull, JPH::Vec3::sZero(), JPH::Vec3::sZero());
        m_owed = 0.0;
        m_sailTime = sectionTime;
        m_waterplane.reset();
        readHull(1.0f);
    }

    // The physics follows the section's clock in ticks of 1/120 s: the water pushes the hull (Buoyancy), the engine
    // and the keel move it, the bed stops it.
    void prepareWater() {
        if (m_strategy) updatePilotHull();
        m_waveRate = {};
        m_support = {};
        m_support.velocity = m_bodyCurrent;
        if (isYacht() && m_owed >= kTick) {
            // The wave field advances once per frame. Sample it once, even
            // when Jolt takes several substeps to catch up.
            const glm::vec2 forward(-std::sin(m_boat.yaw), -std::cos(m_boat.yaw));
            const glm::vec2 right(-forward.y, forward.x);
            const auto plane =
                yacht::waterplane([&](float x, float z) { return waterAt(m_boat.position + forward * x + right * z); });
            const auto elapsed = sectionTime - m_yachtRide.time;
            if (m_yachtRide.time >= 0 && elapsed > 1e-5 && elapsed <= 0.1)
                m_waveRate = (plane - m_yachtRide.target) / float(elapsed);
            m_yachtRide.target = plane;
            m_yachtRide.time = sectionTime;
            const auto slope = forward * plane.y + right * plane.z;
            m_support.height = m_desc.level + plane.x;
            m_support.normal = glm::normalize(glm::vec3(-slope.x, 1, -slope.y));
        }
    }

    float hullDamping() const { return m_craft ? .017f : .12f; } // of the body's velocity (1/s)
    static constexpr float kTurnDamping = .9f;                   // of its angular velocity (1/s)

    void applyHullForces() {
        auto& bodies = m_world->bodies();
        m_from = {bodies.GetCenterOfMassPosition(m_hull), bodies.GetRotation(m_hull)};
        // The solver damps the hull against the ground. In a current the water is what it comes to rest in: without
        // this a boat adrift lagged behind the foam around it, most of all along its keel.
        bodies.AddForce(m_hull, hullSpec().mass * hullDamping() * JPH::Vec3(m_bodyCurrent.x, 0, m_bodyCurrent.z));
        // Buoyancy applies an impulse before Jolt integrates gravity.
        // Damping that intermediate velocity would increase the static draft.
        const auto velocity = bodies.GetLinearVelocity(m_hull);
        const auto bow = m_from.rotation * JPH::Vec3(0, 0, -1);
        const auto ahead = JPH::Vec3(bow.GetX(), 0, bow.GetZ()).NormalizedOr(JPH::Vec3(0, 0, -1));
        const float speed = (velocity - JPH::Vec3(m_bodyCurrent.x, 0, m_bodyCurrent.z)).Dot(ahead);
        const auto water = [&](glm::vec3 p) {
            if (isYacht()) return m_support;
            const glm::vec2 xz(p.x, p.z);
            const glm::vec2 forward(ahead.GetX(), ahead.GetZ()), right(-forward.y, forward.x);
            auto plane = planingWater(xz, forward, speed);
            plane.velocity = m_bodyCurrent;
            // How fast the sea rises and tilts under the hull as the waves pass and it runs up them: height, pitch,
            // roll. Follow the plane a little behind instead of differentiating individual wave samples.
            const glm::vec2 slope = -glm::vec2(plane.normal.x, plane.normal.z) / plane.normal.y;
            const glm::vec3 now(plane.height, glm::dot(slope, forward), glm::dot(slope, right));
            const glm::vec3 previous = m_waterplane.value_or(now);
            m_waveRate = (now - previous) / (0.08f + kTick);
            m_waterplane = previous + m_waveRate * kTick;
            return plane;
        };
        const float buoyancy = floodBuoyancy();
        m_trimLoads = {};
        const auto v3 = [](auto v) { return glm::vec3(float(v.GetX()), float(v.GetY()), float(v.GetZ())); };
        const auto motion = [&] {
            const auto q = m_from.rotation;
            return quench::BoatDynamics::Motion{v3(m_from.position),
                                                {q.GetW(), q.GetX(), q.GetY(), q.GetZ()},
                                                v3(velocity),
                                                v3(bodies.GetAngularVelocity(m_hull))};
        };
        if (!m_keyOff && !capsized() && m_craft.type != FleetBoat::Pilot) m_starters.advance(kTick);
        if (!m_craft && m_model == Vessel::Bowrider && !m_strategy) swingLanyard(motion());
        if (!m_strategy) swingAerials(motion());
        if (m_craft.harbourHull() && !m_strategy && m_sail) {
            for (auto& a : m_fleet) {
                if (a.route != aboard()) continue;
                if (a.angler) a.angler->handset.swing(motion(), glm::vec3(0), sectionTime);
                if (a.pilot)
                    for (std::size_t i = 0; i < a.pilot->radios.size(); ++i)
                        a.pilot->radios[i].swing(motion(), PilotGear::mounts[i], sectionTime);
                break;
            }
        }
        catchWind(motion());
        if (!capsized()) {
            const auto sea = [&](glm::vec3 p) { return seaAt(p); };
            m_slam.step(kTick, slamHull(), motion(), sea);
            if (!m_strategy) m_bowWater.step(kTick, slamHull(), motion(), shelter(), sea);
        }
        if (const auto mount = riderMount(); (m_craft || mount) && !capsized()) {
            const auto body = motion();
            if (mount) m_deckCamera.step(*mount, body, kHullCentre, kTick);
            if (m_stand) m_stand->body.step(m_stand->mount, body, kHullCentre, kTick);
            if (m_craft) {
                const float heel = -std::asin(std::clamp((body.rotation * glm::vec3(1, 0, 0)).y, -1.f, 1.f));
                m_craft.setControls(kTick, m_keyOff ? 0.f : m_throttle, m_rudder, speed, body.angular.y, heel, !m_keyOff);
                for (unsigned i = 0; i < m_craft.outboardCount(); ++i)
                    if (m_starters.pending(i)) m_craft.dynamics.drives[i].command = 0.f;
                // Use each hub and the water height of this physics tick, as BoatDynamics does.
                if (m_craft.tilt.angle > OutboardTilt::trimRange) {
                    for (unsigned i = 0; i < m_craft.outboardCount(); ++i) {
                        auto& drive = m_craft.dynamics.drives[i];
                        const auto hub = body.position + body.rotation * drive.outlet;
                        if (seaAt(hub).height - hub.y <= -.5f * drive.diameter) drive.command = drive.rpm = 0.f;
                    }
                }
                const auto wind = windAt(body.position + glm::vec3(0, 3.5f, 0));
                const auto sea = [&](glm::vec3 p) { return seaAt(p); };
                m_craft.loads = m_craft.dynamics.step(kTick, body, m_craft.control, wind, sea);
                m_trimLoads = m_craft.tiltThrust(body, v3(ahead), speed);
                m_craft.headSea(kTick, body, v3(ahead), speed, sea);
                m_craft.swingCord(body, kTick);
                m_craft.runningTrim(v3(ahead), speed);
                m_craft.collarLoads(body, sea);
                m_craft.waterjetRide(body, m_bodyCurrent, v3(ahead), speed, sea);
                m_craft.crestGivesWay(body);
                m_craft.turnFreely(body, speed, kTurnDamping);
                const auto f = m_craft.loads.force, t = m_craft.loads.torque;
                bodies.AddForce(m_hull, JPH::Vec3(f.x, f.y, f.z));
                bodies.AddTorque(m_hull, JPH::Vec3(t.x, t.y, t.z));
                groundHull(bow);
                return;
            }
        }
        if (m_craft) {
            m_craft.loads = {};
            m_craft.boost = 0.f;
            m_craft.boostHeld = false;
            m_craft.control = {.canvas = 0};
            for (auto& d : m_craft.dynamics.drives) d.load = d.command = d.rpm = 0;
        }
        const auto loads = capsized() ? RunningLoads{} : runningLoads(speed);
        m_buoyancy.add(m_hull, {.linearDrag = loads.drag, .angularDrag = 0.3f, .buoyancy = buoyancy});
        m_buoyancy.apply(*m_world, water, kTick);
        if (!capsized()) drive(ahead, velocity.GetY(), loads);
        groundHull(bow);
    }

    void sail() {
        // Advance the clock even while the hull is held, so there is no catch-up on return.
        const double passed = m_freeFlight ? 0.0 : sectionTime - m_sailTime;
        m_sailTime = sectionTime;
        const double frame = passed > 0.0 && passed <= 0.5 ? std::min(passed, longestFrame) : 0.0;
        m_owed += frame;
        m_anchorRefused = std::max(0.f, m_anchorRefused - float(frame));
        const bool moving = frame > 0.0 && !m_lastSurface.empty();
        eachVessel([&] { prepareWater(); });
        if (m_bayBodies) m_bayBodies->follow(*m_world, m_boat.position, m_desc.level);
        m_ships.follow(*m_world, m_boat.position, kTick * std::floor(float(m_owed / kTick)));
        while (m_owed >= double(kTick)) {
            m_owed -= double(kTick);
            m_tick = moving ? Tick{std::clamp(1.f - float(m_owed / frame), 0.f, 1.f), float(1.0 / passed)} : Tick{};
            if (showingDispatch()) continue;
            if (m_rescue) moveCasualty();
            eachVessel([&] { applyHullForces(); });
            if (madeFast()) tendLines();
            if (!m_craft.anchor.stowed() || m_craft.anchor.down) tendAnchor();
            m_world->step(kTick);
            if (m_rescue) tickRescue();
        }
        m_tick = {};
        eachVessel([&] {
            readHull(float(m_owed / double(kTick)));
            if (m_strategy) m_strategy->report(m_model, strategyPose());
        });
    }

    // A submerged box floats just as well upside down. Once the deck passes
    // vertical, cut power and let the hull fill even if waves roll it back.
    float floodBuoyancy() {
        const auto up = m_from.rotation * JPH::Vec3::sAxisY();
        if (!capsized()) {
            if (up.GetY() >= 0.f) return 0.f; // automatic displacement
            if (m_strategy) m_strategy->pilots[int(m_model)].stop();
        }
        m_throttle = m_rudder = 0.f;
        m_flood = std::min(1.f, m_flood + kTick / 6.f);
        const auto& h = hullSpec();
        const float intact = 2.f * h.half.y / h.draft();
        return glm::mix(intact, 0.88f, glm::smoothstep(0.f, 1.f, m_flood));
    }

    // The model of these three boats holds them on a rail across and turns them by the helm alone. In the wind they have to
    // let go as they lose their way, or they would neither drift nor turn. An estimate.
    float keelHolds(float along) const {
        return windCarries() ? glm::smoothstep(.15f, 1.2f, std::abs(along)) : 1.f;
    }

    // One tick's forces on the hull.
    void drive(JPH::Vec3 ahead, float heave, RunningLoads loads) {
        JPH::BodyInterface& bodies = m_world->bodies();
        const JPH::RVec3 at = m_from.position;
        const JPH::Vec3 starboard(-ahead.GetZ(), 0.0f, ahead.GetX());
        const JPH::Vec3 v = bodies.GetLinearVelocity(m_hull);
        // Lift, keel drag and steering respond to water speed. Seabed contact still uses ground speed.
        const auto relative = v - JPH::Vec3(m_bodyCurrent.x, 0, m_bodyCurrent.z);
        const float along = relative.Dot(ahead), across = relative.Dot(starboard);
        if (m_strategy && (!m_strategy->driving() || m_strategy->selected != m_model)) {
            // Handing the helm back to the automatic pilot also hands it the key.
            m_keyOff = false;
            const strategy::Pose pose{
                {float(at.GetX()), float(at.GetZ())}, std::atan2(ahead.GetX(), -ahead.GetZ()), along};
            const auto& limit = m_strategy->traffic.limits[int(m_model)];
            auto& pilot = m_strategy->pilots[int(m_model)];
            const auto command = pilot.steer(pose, -bodies.GetAngularVelocity(m_hull).GetY(), limit.speed,
                                             limit.aim(pose.position, pilot.dimensions().turnRadius));
            setHelmInput(command.throttle, command.rudder, kTick);
        }
        // Along the keel only the forward component of thrust accelerates
        // the boat. Model the transverse component through the helm below.
        const bool outboard = m_model == Vessel::Bowrider;
        const float angle = outboard ? outboardAngle() : m_cruiser ? TwinDrive::lock * m_rudder : 0.f;
        // As the wetted length shrinks, the stern can still carry the drive.
        // Release all water loads when the hull clears a crest.
        const float grip = glm::clamp(m_buoyancy.submerged(m_hull) / (0.25f - 0.19f * loads.support), 0.f, 1.f);
        // The loop below applies immersion at the current hub, which can move between frames.
        const float demand = limitedThrottle(*this, outboard ? launchPower() : 1.f);
        const float push = demand * hullSpec().thrust * std::cos(angle) * grip;
        const float held = keelHolds(along);
        // Without way on her nothing but the drag of her own side holds her against the wind.
        const float side = 2.f * hullSpec().draft() * hullSpec().half.z;
        const float broadside = .5f * Buoyancy::kWaterDensity * side * std::abs(across);
        bodies.AddForce(m_hull, -starboard * (across * glm::mix(broadside, hullSpec().mass * 3.f, held) * grip));
        if (isYacht()) {
            // The yacht uses a combined thrust estimate. One shaft contributes half.
            bodies.AddForce(m_hull, ahead * (m_starters.pending(1) ? .5f * push : push));
        } else {
            // The same pivot, propeller centre and axis as the visible leg and its wash.
            // Steering supplies the transverse response below. Resolve the remaining thrust
            // along the tilted shaft at each hub, including the full vertical component.
            const float up = outboard ? m_launchTilt.angle : sportTrim();
            const auto line = m_from.rotation * JPH::Vec3(0, -std::sin(up), -std::cos(up));
            const unsigned count = outboard ? 1 : 2;
            float moment = 0;
            for (unsigned i = 0; i < count && push != 0; ++i) {
                if (m_starters.pending(i)) continue;
                const glm::mat4 hull(1);
                const auto hub = outboard ? Bowrider::hubFrame(hull, up, m_rudder)
                                          : TwinDrive::hub(hull, false, i ? 1.f : -1.f, m_rudder, up);
                const glm::vec3 arm = glm::vec3(hub[3]) - glm::vec3(0, kHullCentre, 0);
                const auto point = at + m_from.rotation * JPH::Vec3(arm.x, arm.y, arm.z);
                const glm::vec3 centre(float(point.GetX()), float(point.GetY()), float(point.GetZ()));
                const float load = push * wetPropeller(m_model, centre) / float(count);
                bodies.AddForce(m_hull, line * load, point);
                moment += load * std::sin(up) * arm.z;
            }
            const auto& h = hullSpec();
            const float weight = 9.81f * h.mass;
            m_trimLoads = PlaningTrim::estimate(along, loads.support * grip, weight, 2 * h.half.z, 2 * h.half.x,
                                                h.draft(), moment);
            bodies.AddForce(m_hull, JPH::Vec3(0, weight * grip * loads.support + m_trimLoads.lift, 0) -
                                        ahead * m_trimLoads.drag);
            bodies.AddTorque(m_hull, starboard * (weight * (grip * loads.trimArm + m_trimLoads.arm)));
        }
        JPH::Vec3 spin = bodies.GetAngularVelocity(m_hull);
        if (isYacht()) {
            // Damping relative to the moving waterplane, with the box's
            // pitch and roll inertia. Leave yaw to the helm.
            const auto rate = m_waveRate;
            const float mass = kYacht.mass * grip;
            const auto h = kYacht.half;
            const float pitch = (h.y * h.y + h.z * h.z) / 3.f, roll = (h.x * h.x + h.y * h.y) / 3.f;
            bodies.AddForce(m_hull, JPH::Vec3(0, mass * 4.9f * (0.78f * rate.x - heave), 0));
            bodies.AddTorque(m_hull, mass * (starboard * (pitch * 4.1f * (0.78f * rate.y - spin.Dot(starboard))) +
                                             ahead * (roll * 3.2f * (-0.45f * rate.z - spin.Dot(ahead)))));
        } else if (m_cruiser) {
            // Damp heave and both rocking modes independently of yaw.
            const float mass = kCruiser.mass * grip;
            const auto rate = m_waveRate; // of the sea under the hull: held against still water it cuts the crests
            bodies.AddForce(m_hull, JPH::Vec3(0, mass * 3.1f * (rate.x - heave), 0));
            const glm::vec3 h = kCruiser.half;
            const float pitch = (h.y * h.y + h.z * h.z) / 3.f, roll = (h.x * h.x + h.y * h.y) / 3.f;
            // Turn load sets a target heel. A constant banking torque can
            // overpower the shrinking righting arm as the hull planes.
            const auto up = m_from.rotation * JPH::Vec3::sAxisY();
            const float heel = std::atan2(up.Dot(starboard), up.GetY());
            constexpr float maxBank = 0.24f; // target in radians, the hull can still roll with the waves
            const float bank = glm::clamp(-along * spin.GetY() * 0.060f, -maxBank, maxBank);
            const float underway = glm::smoothstep(0.f, 4.f, std::abs(along));
            const float rollAccel = 24.f * underway * (bank - heel) - (3.95f + 3.f * underway) * spin.Dot(ahead);
            bodies.AddTorque(m_hull, mass * (ahead * (roll * rollAccel) +
                                             starboard * (pitch * 3.35f * (rate.y - spin.Dot(starboard)))));
        } else {
            // The short launch used to resonate with the chop. Damp heave, pitch
            // and roll in proportion to the mass and the two moments of inertia.
            // Release the forces as the chines clear the wave. Yaw stays free.
            const float mass = kLaunch.mass * grip;
            const auto h = kLaunch.half;
            const float pitch = (h.y * h.y + h.z * h.z) / 3.f, roll = (h.x * h.x + h.y * h.y) / 3.f;
            const auto rate = m_waveRate;
            // She lies into a turn for as long as it lasts, 34 degrees of heel per g like the Angler and the Sport
            // Cruiser, and no further than her vee allows. On a straight course the waves alone roll her.
            const auto upright = m_from.rotation * JPH::Vec3::sAxisY();
            const float heel = std::atan2(upright.Dot(starboard), upright.GetY());
            constexpr float maxBank = 0.30f;
            const float bank = glm::clamp(-along * spin.GetY() * 0.060f, -maxBank, maxBank);
            const float turning = glm::smoothstep(0.f, 4.f, std::abs(along)) * glm::smoothstep(0.f, .06f, std::abs(bank));
            // The turn also has to hold her against the righting moment of her buoyancy.
            const float draft = kLaunch.draft();
            const float righting = 9.81f * (h.x * h.x / (3.f * draft) - (h.y - .5f * draft)) / roll;
            const float lean = turning * (24.f * (bank - heel) + righting * bank - 3.f * spin.Dot(ahead));
            bodies.AddForce(m_hull, JPH::Vec3(0, mass * 7.2f * (rate.x - heave), 0));
            bodies.AddTorque(m_hull, mass * (starboard * (pitch * 7.f * (rate.y - spin.Dot(starboard))) +
                                             ahead * (roll * (lean - 5.2f * (rate.z + spin.Dot(ahead))))));
        }
        // The rudder turns the boat by the water that flows past it.
        const float helm = outboard ? std::sin(angle) / std::sin(Bowrider::lock) : m_rudder;
        // Both cruiser drives share one throttle. Steering needs way through the water,
        // reverses with sternway and cannot pivot the hull at rest.
        float radius = hullSpec().turnRadius;
        if (m_cruiser) radius = glm::mix(9.f, radius, glm::smoothstep(4.f, 8.f, std::abs(along)));
        // Widen high-speed turns without changing the low-speed turning circle.
        constexpr float maxCruiserLateral = 5.2f; // target lateral acceleration (m/s²) at full helm
        if (m_cruiser) radius = std::max(radius, along * along / maxCruiserLateral);
        const float turn = -helm * along / radius;
        const float response = (m_cruiser ? 4.2f : 2.5f) * keelHolds(along);
        spin.SetY(spin.GetY() + (turn - spin.GetY()) * (1.f - std::exp(-response * kTick)) * grip);
        bodies.SetAngularVelocity(m_hull, spin);
    }

    void groundHull(JPH::Vec3 bow) {
        if (m_survey && m_harbour && std::abs(m_boat.position.x - bay::Yard::quay.x) < 100.f &&
            std::abs(m_boat.position.y - bay::Yard::quay.y) < 66.f)
            m_yard.fenders(*m_world, m_hull, yardHull(aboard()), hullSpec().mass);
        if (m_survey && m_harbour)
            for (auto& dock : m_docks.all())
                if (dock.near(m_boat.position)) dock.fenders(*m_world, m_hull, yardHull(aboard()), hullSpec().mass);
        if (m_survey && m_harbour) m_ships.fenders(*m_world, m_hull, yardHull(aboard()), hullSpec().mass);
        auto& bodies = m_world->bodies();
        const auto at = m_from.position;
        const auto v = bodies.GetLinearVelocity(m_hull);
        if (m_craft && !capsized()) {
            auto support = [&](JPH::Vec3 local, float share) {
                const auto p = at + m_from.rotation * local;
                const float into = bottomAt({float(p.GetX()), float(p.GetZ())}) - float(p.GetY());
                if (into <= 0.f) return;
                float lift = std::max(0.f, 60.f * std::min(into, 1.f) - 8.f * v.GetY());
                bodies.AddForce(m_hull, JPH::Vec3(-4.f * v.GetX(), lift, -4.f * v.GetZ()) * share, p);
            };
            if (m_craft.type == FleetBoat::Pilot) {
                for (auto keel : PilotDrive::keel)
                    support({keel.x, keel.y - kHullCentre, keel.z}, m_craftHull.mass / float(PilotDrive::keel.size()));
                return;
            }
            const auto& hulls = m_craft.dynamics.hulls;
            for (const auto& h : hulls)
                for (float station : {-.4f, 0.f, .4f})
                    support({h.centre.x, h.centre.y - h.draft, h.centre.z + h.length * station},
                            m_craftHull.mass / (3.f * float(hulls.size())));
            if (m_craft.type == FleetBoat::Sloop) support({0, -1.62f, .89f}, m_craftHull.mass * .55f);
            return;
        }
        // The bed under the bow, the middle and the stern holds the hull up and brakes it: the boat runs aground on
        // the beach instead of sailing through the island.
        for (const float station : {-0.8f, 0.0f, 0.8f}) {
            const JPH::RVec3 p = at + bow * (station * hullSpec().half.z);
            const float bed = bottomAt({float(p.GetX()), float(p.GetZ())});
            const float into = bed - (float(p.GetY()) - hullSpec().half.y);
            if (into <= 0.0f) continue;
            const float share = hullSpec().mass / 3.0f;
            bodies.AddForce(
                m_hull,
                JPH::Vec3(-4.0f * v.GetX(), 60.0f * std::min(into, 1.0f) - 8.0f * v.GetY(), -4.0f * v.GetZ()) * share,
                p);
        }
    }

    // The boat's place from its body, between the last two ticks.
    void readHull(float between) {
        JPH::BodyInterface& bodies = m_world->bodies();
        const Pose now{bodies.GetCenterOfMassPosition(m_hull), bodies.GetRotation(m_hull)};
        if (between >= 1.0f) m_from = now;
        const JPH::RVec3 p = m_from.position + (now.position - m_from.position) * between;
        const JPH::Quat q = m_from.rotation.SLERP(now.rotation, between);
        const glm::mat4 body =
            glm::translate(glm::mat4(1.0f), glm::vec3(float(p.GetX()), float(p.GetY()), float(p.GetZ()))) *
            glm::mat4_cast(glm::quat(q.GetW(), q.GetX(), q.GetY(), q.GetZ()));
        m_boat.transform = glm::translate(body, glm::vec3(0.0f, -kHullCentre, 0.0f));
        const glm::vec3 origin(m_boat.transform[3]), up(m_boat.transform[1]), bow(-m_boat.transform[2]);
        m_boat.position = {origin.x, origin.z};
        m_boat.height = origin.y - m_desc.level;
        m_boat.yaw = std::atan2(-bow.x, -bow.z);
        m_boat.tilt = glm::degrees(std::acos(std::clamp(up.y, -1.0f, 1.0f)));
        const JPH::Vec3 v = bodies.GetLinearVelocity(m_hull);
        m_boatSpeed =
            (v.GetX() - m_bodyCurrent.x) * -std::sin(m_boat.yaw) + (v.GetZ() - m_bodyCurrent.z) * -std::cos(m_boat.yaw);
    }

    void setView(View view) {
        followBoat(false);
        m_view = view;
        waterOrbitLimits();
        settings.shadowDistance = 220.0f;
        camera.fovY = glm::radians(coastalView() ? 33.f : 50.f);
        switch (view) {
        case View::Eelgrass:
            camera.target = {18.f, strandHeight({18, -162}) + 0.44f, -162.f};
            camera.distance = 3.2f;
            camera.pitch = glm::radians(10.f);
            camera.yaw = glm::radians(160.f);
            settings.shadowDistance = 55.f;
            break;
        case View::Palms:
            camera.target = {-131, 3.f, -449};
            camera.distance = 171.f;
            camera.pitch = glm::radians(-0.7f);
            camera.yaw = glm::radians(-5.f);
            settings.shadowDistance = 250.f;
            break;
        case View::Yacht:
            camera.target = {84, 2.45f, -352};
            camera.distance = 40.f;
            camera.pitch = glm::radians(14.f);
            camera.yaw = glm::radians(-153.f);
            settings.shadowDistance = 70.f;
            break;
        case View::Quay:
            camera.target = {-20.f, 3.26f, -74.85f};
            camera.distance = 10.f;
            camera.pitch = glm::radians(0.3f);
            camera.yaw = glm::radians(-98.f);
            camera.fovY = glm::radians(42.f);
            settings.shadowDistance = 108;
            break;
        case View::Street:
            camera.target = {5, 3.13f, -29};
            camera.distance = 16;
            camera.pitch = glm::radians(1.f);
            camera.yaw = glm::radians(153.f);
            camera.fovY = glm::radians(39.f);
            settings.shadowDistance = 108;
            break;
        case View::Sound:
            camera.target = {405, 5.f, -255};
            camera.distance = 437;
            camera.pitch = glm::radians(1.f);
            camera.yaw = glm::radians(-95.f);
            settings.shadowDistance = 570;
            break;
        case View::Lighthouse:
            camera.target = {kHill.x, 18, kHill.y};
            camera.distance = 53;
            camera.pitch = glm::radians(8.f);
            camera.yaw = glm::radians(152.f);
            settings.shadowDistance = 92;
            break;
        case View::Cay:
            camera.target = {141, 0, -106};
            camera.distance = 12;
            camera.pitch = glm::radians(14.f);
            camera.yaw = glm::radians(115.f);
            settings.shadowDistance = 74;
            break;
        case View::Garden:
            camera.target = {215.8f, -1.32f, -216.22f};
            camera.distance = 10.1f;
            camera.pitch = glm::radians(62.f);
            camera.yaw = glm::radians(132.f);
            camera.fovY = glm::radians(48.f);
            settings.shadowDistance = 70.f;
            break;
        case View::Tubes:
            camera.target = {207.52f, -2.37f, -212.24f};
            camera.distance = 2.45f;
            camera.pitch = glm::radians(26.f);
            camera.yaw = glm::radians(118.f);
            camera.fovY = glm::radians(48.f);
            settings.shadowDistance = 55.f;
            break;
        case View::Reef:
            camera.target = {-110, 0, 373};
            camera.distance = 207;
            camera.pitch = glm::radians(49.f);
            camera.yaw = glm::radians(-39.f);
            settings.shadowDistance = 290;
            break;
        case View::Keys:
            camera.target = {-48, 0, 515};
            camera.distance = 434;
            camera.pitch = glm::radians(18.f);
            camera.yaw = glm::radians(-31.f);
            settings.shadowDistance = 540;
            break;
        case View::Spit:
            camera.target = {133, 1.7f, -97};
            camera.distance = 107;
            camera.pitch = glm::radians(38.f);
            camera.yaw = glm::radians(146.f);
            settings.shadowDistance = 192;
            break;
        case View::Island:
            camera.target = {-32.f, 9.5f, -100.f};
            camera.distance = 76;
            camera.pitch = glm::radians(11.f);
            camera.yaw = glm::radians(-147.f);
            settings.shadowDistance = 250;
            break;
        case View::Lagoon:
            // From over the beach out across the lagoon: the pier, the boat, the reef's lighter rim, the deep beyond.
            camera.target = glm::vec3(8.0f, 2.0f, -175.0f);
            camera.distance = 72.0f;
            camera.yaw = glm::radians(14.0f);
            camera.pitch = glm::radians(13.0f);
            break;
        case View::Beach:
            // At eye height where the water meets the sand.
            camera.target = glm::vec3(-6.0f, 0.8f, -140.0f);
            camera.distance = 22.0f;
            camera.yaw = glm::radians(-35.0f);
            camera.pitch = glm::radians(3.0f);
            break;
        case View::Air:
            // The island and its shoals from above.
            camera.target = glm::vec3(0.0f, 0.0f, -60.0f);
            camera.distance = 760.0f;
            camera.yaw = glm::radians(24.0f);
            camera.pitch = glm::radians(38.0f);
            settings.shadowDistance = 1200.0f;
            break;
        case View::Pier:
            // Beside the boat at the pier's end, looking down into the water.
            camera.target = glm::vec3(kPierFoot.x + 3.0f, 0.4f, kPierFoot.z - Pier::length + 7.0f);
            camera.distance = 13.0f;
            camera.yaw = glm::radians(118.0f);
            camera.pitch = glm::radians(24.0f);
            settings.shadowDistance = 90.0f;
            break;
        case View::OpenSea:
            // Far outside the reef, over deep water, the sun on the right.
            camera.target = glm::vec3(-300.0f, 3.0f, -1500.0f);
            camera.distance = 40.0f;
            camera.yaw = glm::radians(-20.0f);
            camera.pitch = glm::radians(9.0f);
            break;
        case View::Low:
            // Two metres over the deep water, into the sun's path on it.
            camera.target = glm::vec3(-300.0f, 1.6f, -1500.0f);
            camera.distance = 12.0f;
            camera.yaw = glm::radians(-107.0f);
            camera.pitch = glm::radians(3.0f);
            break;
        case View::Under:
            // Two metres under the lagoon beside the pier: its posts, the boat's hull from below, the sun's lines on
            // the sand and the sky in Snell's window overhead.
            camera.target = glm::vec3(kPierFoot.x + 3.0f, -1.0f, kPierFoot.z - Pier::length + 11.0f);
            camera.distance = 9.0f;
            camera.yaw = glm::radians(150.0f);
            camera.pitch = glm::radians(-6.0f);
            settings.shadowDistance = 90.0f;
            break;
        case View::Count: break;
        }
        cameraCut = true;
    }

    std::optional<Scene> m_scene;
    std::unique_ptr<assets::AssetManager> m_manager;
    std::optional<SceneAssets> m_scans;
    // After the manager: a start that ends half way has only the destructors.
    std::vector<assets::AssetRef<TextureAsset>> m_groveMaps;
    assets::AssetRef<TextureAsset> m_anglerWrap, m_wheelhouse;
    std::shared_ptr<const bay::Survey> m_survey;
    assets::AssetRef<TextureAsset> m_bayPatterns;
    std::optional<bay::GreatBay> m_bay;
    bay::Summits m_summits;
    std::array<assets::AssetRef<TextureAsset>, 2> m_bayPictures;
    std::optional<bay::Woods> m_bayWoods;
    std::optional<bay::Stands> m_bayStands;
    bay::Yard m_yard;
    bay::Docks m_docks;
    bay::Ships m_ships;
    std::vector<bay::Wharf> m_wharves, m_quays; // of all places for the displays, and without the yard
    std::vector<hornfield::Wall> m_soundWalls;
    mutable std::vector<hornfield::Wall> m_heardWalls;
    std::optional<bay::BayGulls> m_gulls;
    std::optional<bay::Bodies> m_bayBodies;
    // An aircraft that has struck a tree or a stone comes down where it was last clear of it.
    bool m_planeStruck = false;
    float m_planeFall = 0; // m/s
    std::optional<bay::Sward> m_baySward;
    std::optional<OrbitCamera> m_drone; // a scripted eye over the whole map
    struct Stand {
        DeckCamera::Mount mount;
        DeckCamera body;
        float heading = 0.f, field = 1.f; // Radians.
    };
    std::optional<Stand> m_stand; // the eyes of someone on her deck, for films
    float m_bayModels = 1;
    float m_coarseTime = 0; // s with a texture too coarse for the view, for the scenarios
    Fastback::Road m_road;
    SurfaceId m_displaySurface{};
    SurfaceId m_sailSurface{};
    SurfaceId m_bulkheadSurface{};
    FleetLights m_craftLights;
    LampGlares m_launchGlares;
    FleetBoat m_craft;
    Hull m_craftHull{};
    std::vector<WakeId> m_craftWakes;
    FastbackModel m_fastback;
    Fastback::Controls m_driveInput;
    std::unique_ptr<Fastback> m_car;
    bool m_hood = false;
    int m_riderView = 0; // Chase, then the driver and overview of each station.
    DeckCamera m_deckCamera;
    DeckLook m_deckLook;
    CayFlight m_plane;
    CayVapour m_vapour;
    CayRig m_rig;
    CayDials m_dials;
    InstanceId m_propellerExposure{};
    float m_shutterTime = 0.f;
    std::array<ModelInstanceId, 4> m_aircraft{};
    int m_planeLod = 0;
    std::array<LightId, 5> m_aircraftLights{};
    std::array<WakeId, 4> m_aircraftWakes{};
    bool m_cockpit = false, m_cabinOverview = false, m_planeReady = false;
    PilotHead m_pilotHead;
    ModelInstanceId m_saltbay{};
    bool m_manualGraphics = false;
    enum class TreePass { Normal, NoCaster, Hidden, Reduced };
    TreePass m_treePass = TreePass::Normal, m_appliedTreePass = TreePass::Normal;
    enum class HousePass { Full, NoCaster, Hidden };
    HousePass m_housePass = HousePass::Full;
    bool m_houseReady = false;
    glm::vec3 m_saltbayBase{};
    bool m_clusterPilot = false;
#if CRUISER_CLUSTER_LOD
#if CRUISER_PAGES
    std::optional<CoastPages> m_pages;
#if CRUISER_GPU_PAGE_FEEDBACK
    std::uint64_t m_pageGpu = 0, m_pageZ = 0, m_pageRead = 0, m_pageHidden = 0, m_pageCpu = 0;
#endif
    std::size_t m_pageHouse = 0;
#endif
    // Script-only stress test. Duplicate transforms, not asset uploads, so the
    // regular renderer can still batch the same submesh across the whole grid.
    struct StressCell {
        ModelInstanceId house;
        InstanceId dense, coarse;
        glm::vec3 centre;
#if CRUISER_PAGES
        std::size_t houseSite = 0, rockSite = 0;
#endif
    };
    MaterialId m_stressStone{};
    MeshId m_denseRock{}, m_coarseRock{};
    std::size_t m_denseTriangles = 0, m_coarseTriangles = 0;
    std::vector<StressCell> m_stress;

    void clearStressGrid() {
#if CRUISER_PAGES
        if (m_pages && !m_stress.empty()) m_pages->truncate(m_stress.front().houseSite);
#endif
        for (const auto& cell : m_stress) {
            if (cell.house) m_scans->removeModel(cell.house);
            if (cell.dense) m_scene->removeInstance(cell.dense);
            m_scene->removeInstance(cell.coarse);
        }
        m_stress.clear();
    }

    bool buildStressGrid(int count) {
        clearStressGrid();
        if (!count) return true;
#if CRUISER_PAGES
        if (m_pages && !m_coarseRock) {
            if (!m_pages->load(CoastPages::Dense, "dense", *m_scans)) return false;
            const auto coarse = rockMesh(2.3f, 44);
            const auto small = addMesh(*m_scene, coarse);
            if (!small) return false;
            m_coarseRock = *small;
            m_coarseTriangles = coarse.indices.size() / 3;
            m_denseTriangles = m_pages->triangles(CoastPages::Dense);
        }
#endif
        if (!m_coarseRock) {
            const auto dense = rockMesh(2.3f, 176), coarse = rockMesh(2.3f, 44);
            const auto big = staticScenery(*m_scene, dense, true);
            if (!big) return false;
            const auto small = addMesh(*m_scene, coarse);
            if (!small) {
                m_scene->removeMesh(*big);
                return false;
            }
            m_denseRock = *big;
            m_coarseRock = *small;
            m_denseTriangles = dense.indices.size() / 3;
            m_coarseTriangles = coarse.indices.size() / 3;
        }
        const auto model = m_scans->model(m_saltbay);
        const auto centre = (model->boundsMin() + model->boundsMax()) * 0.5f;
        const int cols = std::min(10, count), rows = (count + cols - 1) / cols;
        for (int i = 0; i < count; ++i) {
            const glm::vec3 at{1150.f + (i % cols - .5f * (cols - 1)) * 29.f, 0.f,
                               -900.f + (i / cols - .5f * (rows - 1)) * 25.f};
            const auto base = at - glm::vec3(centre.x, model->boundsMin().y + .2f, centre.z);
            const auto rock = placed(at + glm::vec3(9.f, .6f, -9.f), {4.f, 3.f, 3.f}, 1.3f * i);
            const auto add = [&](MeshId mesh) {
                return m_scene->addInstance(
                    {.mesh = mesh, .material = m_stressStone, .transform = rock, .waterBed = true});
            };
#if CRUISER_PAGES
            if (m_pages) {
                const auto h = m_pages->place(CoastPages::House, 0, placed(base));
                const auto r = m_pages->place(CoastPages::Dense, 0, rock, m_stressStone, true);
                m_stress.push_back({{}, {}, add(m_coarseRock), base + centre, h, r});
            } else
#endif
            {
                const auto house = m_scans->addModel(model, placed(base));
                m_stress.push_back({house, add(m_denseRock), add(m_coarseRock), base + centre});
            }
            m_scene->setVisible(m_stress.back().coarse, false);
        }
        return true;
    }

    bool m_canCompact = false;
    bool m_readList = false;
    std::uint64_t m_listTriangles = 0;
    struct RockSite {
        MeshStream::Id recipe;
        std::size_t slot;
        MeshId fallback;
        MaterialId material;
        glm::mat4 transform;
        float range;
        bool detailed = false;
    };
    std::vector<RockSite> m_rockSites;
    std::optional<MeshStream> m_rockStream;
    unsigned m_rockDetail = 0;
    void updateRocks() {
        const auto eye = camera.eye();
        const float zoom = std::tan(.5f * camera.fovY) / .5f;
        const auto distance = [&](const RockSite& site) {
            return glm::distance(eye, glm::vec3(site.transform[3])) * zoom - site.range;
        };
        for (const auto& site : m_rockSites) m_rockStream->request(site.recipe, distance(site));
        m_rockStream->update();
        m_rockDetail = 0;
        for (auto& site : m_rockSites) {
            const auto parts = m_rockStream->meshes(site.recipe);
            const bool detailed = !parts.empty() && distance(site) < (site.detailed ? 15.f : 0.f);
            if (detailed) ++m_rockDetail;
            if (detailed == site.detailed) continue;
            auto& handle = m_bed[site.slot];
            m_scene->removeInstance(handle);
            handle = m_scene->addInstance({.mesh = detailed ? parts.front() : site.fallback,
                                           .material = site.material,
                                           .transform = site.transform,
                                           .waterBed = m_shores});
            site.detailed = detailed;
        }
    }
#endif
    int m_houseLod = -1; // automatic, or a fixed level for a capture
    int m_requestedHouseLod = -1;
    std::array<assets::AssetRef<TextureAsset>, int(ShowModel::Count)> m_liveries;
    std::array<assets::AssetRef<TextureAsset>, 5> m_cruiserMaps;
    std::array<assets::AssetRef<TextureAsset>, 2> m_teakRelief; // the planks and the swim step
    // The Bowrider's cockpit: printed trim and its relief, the instruments, the wheel's leather and its relief.
    std::array<assets::AssetRef<TextureAsset>, 5> m_loungeMaps;
    std::array<assets::AssetRef<TextureAsset>, 2> m_braid; // the cover of a cord, colour and relief
    assets::AssetRef<TextureAsset> m_registrations, m_gelcoat, m_embossing, m_console, m_outboardArt, m_rivaroArt;
    assets::AssetRef<TextureAsset> m_pilotTach, m_pilotChart, m_pilotDash;
    std::array<std::array<assets::AssetRef<TextureAsset>, 3>, pilotfinish::charts.size()> m_pilotMaps;
    std::array<assets::AssetRef<TextureAsset>, 2> m_pilotSole, m_pilotBelting, m_pilotBoarding,
        m_pilotUpholstery;
    std::vector<assets::AssetRef<TextureAsset>> m_maps;
    std::array<assets::AssetRef<TextureAsset>, 3> m_poleMaps, m_plasterMaps, m_pavingMaps, m_rockMaps;
    struct TreeDetail {
        TreeParts full, reduced;
        glm::vec3 crown;
        float scale;
        bool distant = false, automaticDistant = false;
        float motion = 1.f;
        TreeParts middle{};
        float reach = 1.f;
        bool intermediate = false, automaticMiddle = false;
        std::size_t placement = 0; // one-based, zero for permanent geometry
        float casterArm = 0;
        TreeParts active() const { return distant ? reduced : intermediate ? middle : full; }
    };
#if CRUISER_TREE_STREAM
    struct TreePlacement {
        MeshStream::Id closeId;
        std::array<MeshId, 2> middle;
        MaterialId bark, leaf;
        glm::mat4 model;
        glm::vec4 sway, tint;
    };
    std::vector<TreePlacement> m_treePlacements;
    std::optional<MeshStream> m_treeStream;
    int m_missingTrees = 0;

    // The resident intermediate mesh covers camera cuts and pending uploads. Only the displayed
    // level owns instances, so a hidden tree cannot pin its previous mesh in the pool.
    void displayTree(TreeDetail& tree, bool distant, bool mid, bool passChanged) {
        const auto& site = m_treePlacements[tree.placement - 1];
        std::span<const MeshId> parts;
        if (!distant) {
            if (!mid) {
                parts = m_treeStream->meshes(site.closeId);
                if (parts.empty()) {
                    ++m_missingTrees;
                    mid = true;
                }
            }
            if (mid) parts = site.middle;
        }
        if (distant) ++m_reducedTrees;
        if (mid) ++m_middleTrees;
        const bool changed = distant != tree.distant || mid != tree.intermediate;
        if (!changed && !passChanged) return;
        const bool visible = m_treePass != TreePass::Hidden;
        const bool casts = m_treePass != TreePass::NoCaster;
        if (changed && !tree.distant) {
            auto& old = tree.intermediate ? tree.middle : tree.full;
            m_scene->removeInstance(old.stem);
            m_scene->removeInstance(old.leaves);
            old = {};
        }
        if (changed && !distant) {
            auto& next = mid ? tree.middle : tree.full;
            next.stem = m_scene->addInstance(
                {.mesh = parts[0], .material = site.bark, .transform = site.model, .custom = site.sway});
            next.leaves = m_scene->addInstance({.mesh = parts[1],
                                                .material = site.leaf,
                                                .transform = site.model,
                                                .color = site.tint,
                                                .custom = site.sway});
        }
        tree.distant = distant;
        tree.intermediate = mid;
        for (auto part : {tree.reduced.stem, tree.reduced.leaves}) m_scene->setVisible(part, visible && distant);
        for (auto part : {tree.active().stem, tree.active().leaves}) {
            m_scene->setCastsShadows(part, casts);
            if (!distant) m_scene->setVisible(part, visible);
        }
    }
#endif
    bool treeStreamingBusy() const {
#if CRUISER_TREE_STREAM
        return m_treeStream && m_treeStream->stats().pending;
#else
        return false;
#endif
    }
    bool m_mobileTrees = false;
    int m_middleTrees = 0;
    bool m_reduceTrees = true;
    int m_reducedTrees = 0, m_restingPalms = 0;
    std::vector<TreeDetail> m_trees;
    // Use projected size with a dead band and staggered thresholds. A boat
    // rocking on the boundary should not change an entire row every frame.
    void updateTreeDetail(float dt = 0) {
        auto& detail = settings.distanceDetail;
        const float scale = m_reduceTrees ? 0.90f : 1.f;
        // Toggling the bias should restore the baseline even in the hysteresis band.
        const bool passChanged = m_treePass != m_appliedTreePass;
        if (passChanged)
            for (const auto& plant : m_homeKeys.props)
                for (auto parts : {plant.full, plant.reduced, plant.foreground})
                    for (auto id : {parts.stem, parts.leaves})
                        if (id) m_scene->setCastsShadows(id, m_treePass != TreePass::NoCaster && !plant.inner);
        resetGroveStats();
        m_canopyMotion.cayShift = 0;
        cayWind(m_homeKeys, m_treePass == TreePass::Hidden ? 0.f : 1.f, m_freeze ? 0.f : dt);
        // Starting another cruise must not inherit the last shore's hysteresis.
        const bool resetLod = (m_helm && cameraCut) || scale != detail.lodScale;
#if CRUISER_TREE_STREAM
        // At rest keep a short buffer around the camera. Under way allow up to
        // 1.25 seconds of travel for building the next group, in either direction.
        const float lead = m_follow ? std::min(20.f, 1.25f * std::abs(m_boatSpeed)) : 0.f;
#endif
        const bool visible = m_treePass != TreePass::Hidden;
        detail.lodScale = scale;
        m_reducedTrees = m_middleTrees = 0;
        const auto eye = camera.eye();
        const auto forward = glm::normalize(camera.target - eye);
        // Below 75% scale fewer individual leaves resolve. Keep the existing half-scale
        // thresholds, then grow the detailed band smoothly as the pixel budget increases.
        const float extra = glm::smoothstep(0.5f, 0.75f, settings.renderScale);
        const float range =
            78.f * std::sqrt(glm::clamp(settings.renderScale, 0.25f, 1.5f)) / std::tan(0.5f * camera.fovY);
        for (auto& tree : m_trees) {
            const auto offset = tree.crown - eye;
            const float depth = glm::dot(offset, forward);
            tree.motion = detail.motion(depth);
            if (!tree.reduced.leaves) continue;
            const float limit = range * tree.scale;
            // Forced LOD must leave the normal hysteresis history intact when the probe ends.
            const float distance = glm::length(offset);
            // Keep the full desktop range. Beyond it, narrow palm pinnae need a longer
            // transition than broad crowns before their silhouette can carry the whole frond.
            float farLimit = limit * glm::mix(1.f, tree.reach, extra);
#if CRUISER_TREE_STREAM
            // Broadleaf crowns keep their outline in the last level and change over where the cays' groves do.
            if (tree.placement && !m_mobileTrees)
                if (const auto& sway = m_treePlacements[tree.placement - 1].sway; sway.w <= -1.9f)
                    farLimit = std::min(farLimit, glm::clamp(8.f * sway.x, 36.f, 96.f) * range / 167.f);
#endif
            tree.automaticDistant = detail.reduced(depth, distance, farLimit, !resetLod && tree.automaticDistant);
            if (tree.placement || tree.middle.leaves) {
                const float nearLimit =
                    m_mobileTrees ? std::max(14.f + 4.f * extra, limit * (0.31f + 0.11f * extra)) : limit * 0.27f;
                tree.automaticMiddle = detail.reduced(depth, distance, nearLimit, !resetLod && tree.automaticMiddle);
#if CRUISER_TREE_STREAM
                if (tree.placement) {
                    const auto& site = m_treePlacements[tree.placement - 1];
                    // Prioritise the selected level over speculative loads at the next boundary.
                    const float close = m_reduceTrees ? nearLimit : farLimit;
                    const bool required = !tree.automaticDistant && !(m_reduceTrees && tree.automaticMiddle);
                    m_treeStream->request(site.closeId,
                                          required ? -1.f / (1.f + distance) : std::max(0.f, distance - close - lead));
                }
#endif
            }
        }
#if CRUISER_TREE_STREAM
        m_missingTrees = 0;
        if (m_treeStream) m_treeStream->update();
#endif
        for (auto& tree : m_trees) {
            if (!tree.reduced.leaves) continue;
            const bool distant = m_treePass == TreePass::Reduced || tree.automaticDistant;
            const bool mid = !distant && m_reduceTrees && tree.automaticMiddle;
#if CRUISER_TREE_STREAM
            if (tree.placement) {
                displayTree(tree, distant, mid, passChanged);
                continue;
            }
#endif
            if (distant) ++m_reducedTrees;
            if (mid) ++m_middleTrees;
            if (!passChanged && distant == tree.distant && mid == tree.intermediate) continue;
            if (passChanged) {
                for (auto part : {tree.full.stem, tree.full.leaves, tree.reduced.stem, tree.reduced.leaves,
                                  tree.middle.stem, tree.middle.leaves})
                    if (part) m_scene->setCastsShadows(part, m_treePass != TreePass::NoCaster);
            }
            const auto show = [&](TreeParts parts, bool on) {
                // Scrub shares a single stem mesh across both crowns.
                m_scene->setVisible(parts.stem ? parts.stem : tree.full.stem, on);
                m_scene->setVisible(parts.leaves, on);
            };
            show(tree.active(), false);
            tree.distant = distant;
            tree.intermediate = mid;
            if (visible) show(tree.active(), true);
        }
        m_appliedTreePass = m_treePass;
        updateHardwoodWind();
    }
    // Gusts are sampled at the same crown point by every vertex and cascade.
    // Share that sample, keeping the per-leaf phases and deformation in plants.hlsl.
    struct HardwoodWind {
        std::size_t tree;
        glm::vec3 base, tint;
        glm::vec4 sway;
    };
    std::vector<HardwoodWind> m_hardwoods;

    void updateHardwoodWind() {
        const auto eye = camera.eye();
        for (const auto& wood : m_hardwoods) {
            const auto delta = wood.base - eye;
            const float distance2 = glm::dot(delta, delta);
            // The shader uses no gust beyond the existing 140 m blend.
            if (distance2 >= 19600.f) continue;
            const auto at = wood.base + glm::vec3(0, wood.sway.x, 0);
#if CRUISER_SIM_LOD
            if (m_simulationLod && !m_freeze && !affectsView(at, std::max(5.f, wood.sway.x))) {
                ++m_heldWind;
                continue;
            }
#endif
            auto flow = windAt(at);
            if (distance2 > 6400.f)
                flow = glm::mix(flow, m_weather.meanWindAt(at), glm::smoothstep(6400.f, 19600.f, distance2));
            const auto& tree = m_trees[wood.tree];
            const auto parts = tree.active();
            auto load = wood.sway;
            load.z = glm::length(glm::vec2(flow.x, flow.z));
            m_scene->setInstanceColor(parts.stem, glm::vec4(1), load);
            m_scene->setInstanceColor(parts.leaves, glm::vec4(wood.tint, 1), load);
        }
    }

    struct PalmWind {
        std::size_t tree;
        glm::vec3 at, tint;
        glm::vec4 sway;
        float windLimit = 32;
        bool first = true, resting = false, initialized = false;
        InstanceId activeLeaves{};
        std::size_t grove = 0;
        float shadowShift = 0;
    };
    std::vector<PalmWind> m_palmWind;
    CanopyMotion m_canopyMotion;
    struct Grove {
        glm::vec3 at;
        double next = -1;
        float speed = 0;
    };
    std::vector<Grove> m_groves;
    void groupPalms() {
        std::map<std::pair<int, int>, std::size_t> indices;
        for (auto& palm : m_palmWind) {
            const auto key = std::pair{int(std::floor(palm.at.x / 24.f)), int(std::floor(palm.at.z / 24.f))};
            const auto [it, added] = indices.try_emplace(key, m_groves.size());
            if (added) m_groves.push_back({palm.at});
            palm.grove = it->second;
        }
    }
    // Only distant palms share a gust. Retain the individual response filters
    // and vertex phases between samples and on the approach to a grove.
    float palmSpeed(const PalmWind& palm, bool distant) {
        const auto speedAt = [&](glm::vec3 at) {
            const auto v = windAt(at);
            return glm::length(glm::vec2(v.x, v.z));
        };
        if (!distant) return speedAt(palm.at);
        auto& grove = m_groves[palm.grove];
        const double now = m_weather.time();
        if (now >= grove.next) {
            grove.speed = speedAt(grove.at);
            grove.next = now + 0.095 + 0.007 * double(palm.grove % 7);
        }
        return grove.speed;
    }
    // Serein Baths' two response times, applied to the load at each crown.
    // The shader takes the heading from the same wind field as the sea.
    void updatePalmWind(float dt) {
        m_restingPalms = 0;
        m_canopyMotion.palmShift = 0;
        const wx::TreeWindResponse response(m_weather, dt);
        for (auto& palm : m_palmWind) {
            const auto& tree = m_trees[palm.tree];
            const auto parts = tree.active();
            const bool changed = palm.activeLeaves != parts.leaves;
            palm.activeLeaves = parts.leaves;
            // Also initialise a newly selected mesh when crossing a LOD boundary at rest.
            if (tree.motion == 0.f) {
                ++m_restingPalms;
                if (!palm.resting || changed) {
                    auto still = palm.sway;
                    still.y = still.z = 0.f;
                    m_scene->setInstanceColor(parts.stem, glm::vec4(1), still);
                    m_scene->setInstanceColor(parts.leaves, glm::vec4(palm.tint, 1), still);
                }
                palm.first = palm.resting = true;
                continue;
            }
#if CRUISER_SIM_LOD
            // Initialise every level even behind the camera. Resume from the current wind on re-entry.
            if (m_simulationLod && !m_freeze && !changed && !palm.resting && palm.initialized &&
                !affectsView(palm.at, 10.f)) {
                m_canopyMotion.palmShift = std::max(m_canopyMotion.palmShift, palm.shadowShift);
                ++m_heldWind;
                palm.first = true;
                continue;
            }
#endif
            palm.resting = false;
            const float speed = std::min(palm.windLimit, palmSpeed(palm, tree.distant));
            auto& sway = palm.sway;
            const auto loads = response.filterLoads({sway.y, sway.z}, speed, palm.first);
            sway.y = loads.x;
            sway.z = loads.y;
            palm.initialized = true;
            palm.first = false;
            auto filtered = sway;
            filtered.y = response.palmBend(sway.y) * tree.motion;
            filtered.z *= tree.motion * (tree.distant ? 0.44f : 1.f);
            palm.shadowShift = CanopyMotion::filtered(tree.casterArm, sway.x, filtered.y, filtered.z);
            m_canopyMotion.palmShift = std::max(m_canopyMotion.palmShift, palm.shadowShift);
            m_scene->setInstanceColor(parts.stem, glm::vec4(1), filtered);
            m_scene->setInstanceColor(parts.leaves, glm::vec4(palm.tint, 1), filtered);
        }
    }
    LightId m_sun;
    // The showers over the great bay, and the cells that stand for them in the weather.
    BayShowers m_passing;
    std::array<wx::CellId, BayShowers::slots> m_shower{};
    static constexpr glm::vec2 kShowersCross{300, -2600}; // the middle of the bay's water
    BayShowers::Frequency m_showers = BayShowers::usual;
    bool m_showering = false;
    wx::Weather m_weather{wx::Settings{.seed = 7, .coverage = 0.09f, .evolution = 1.0f}};
    water::WaterDesc m_desc{};
    water::Waves m_waves;
    water::Surface m_surface, m_lastSurface; // this frame's waves and the last one's
    bay::BayShelter m_lee; // of the great bay
    water::Surf m_surf; // of the great bay
    bool m_surfOff = false;
    surf::SurfSound m_surfSound;
    bool m_leeOff = false, m_leeLive = false; // for checks: without it, and solved beside the frames as in play
    bool m_made = false;
    struct Tender : Floater {
        LaunchGear gear;
    };
    std::vector<Tender> m_tenders;
    std::vector<Floater> m_buoys;
    struct MarkLamp { // of a buoy in the great bay
        std::size_t buoy = 0;
        InstanceId bulb{};
        LightId light{};
        glm::vec3 colour{0.f};
        float phase = 0.f;
    };
    std::vector<MarkLamp> m_markLamps;
    RenderStats m_stats{};
    glm::vec3 m_poolAnchor{};
    InstanceId m_poolRing, m_island;
    InstanceId m_lens, m_beam, m_house;
    std::vector<InstanceId> m_district;
    LightId m_beacon;
    glm::vec3 m_lightBase{}, m_houseBase{}, m_beaconAxis{};
    std::size_t m_sconceCount = 0;
    std::size_t m_jettyLights = 0;
    int m_mangroves = 0;
    int m_bankRocks = 0, m_specimens = 0;
    int m_blocks = 0, m_fanPalms = 0, m_datePalms = 0, m_turnarounds = 0;
    float m_streetRun = 0;
    int m_palms = 0, m_thickets = 0, m_homes = 0;
    View m_view = View::Lagoon;
    SeaControls m_sea;
    std::optional<SeaControls> m_beforeStorm;
    int m_sky = 0;
    float m_grade = 0.5f;
    CurrentSettings m_current;
    glm::vec3 m_bodyCurrent{0}, m_washCurrent{0};
    BoatModule m_locker;
    HelmStation m_sportHelm;
    MaterialId m_lidPaint{}, m_landingTeak{};
    assets::AssetRef<TextureAsset> m_swimSheet;
    Cruiser m_sportRig;
    std::array<MaterialId, 2> m_cruiserLenses{};
    MaterialId m_washLens{}, m_yachtLens{}, m_pilotLens{};
    WakeId m_cruiserWake;
    int m_minute = -1; // Manual angles outside the time slider.
    float m_elevation = 40.0f;
    float m_azimuth = 105.0f;
    bool m_clouds = true;
    float m_flickerFilter = 1.f; // RenderSettings::flickerFilter, scenario setting flicker_filter
    float m_sunGlare = 1.f; // RenderSettings::sunGlare, scenario setting sun_glare
    std::optional<float> m_eyeAdaptation, m_eyeHighlights; // Fixed scenario overrides for visual comparisons.
    float m_shade = 0.f;         // the eye under closed crowns, 0 to 1 (openToShade)
    float m_shadeExposure = 3.0f; // the exposure there by day, scenario setting shade_exposure
    bool m_hullRays = true;  // traced reflections on hulls and glass where the device can, scenario setting hull_rays
    bool m_night = false;
    bool m_nightDeparture = false; // The anchorage palette and water travel with the Night preset.
    bool m_lampsOn = false;
    bool m_sportLit = false, m_launchLit = false;
    bool m_sportUnderway = false, m_launchUnderway = false;
    boatlamps::Switches m_sportLamps, m_launchLamps;
    glm::vec4 m_launchLensState{0}; // what the lenses of the Bowrider were last told
    std::array<bool, Count> m_pressedPads{};
    std::shared_ptr<CruiserMenu> m_menu;
    std::optional<strategy::Controls> m_strategy;
    SectorMesh m_homeKeys;
    mutable std::vector<strategy::Shelf> m_shelves;
    std::vector<glm::vec2> m_channel;
    float m_cruiseShadowDistance = 220.f;
    OrbitCamera m_lastView, m_pauseView;
    TurboBlur m_turboBlur;
    PassId m_marinePass{};
    float m_freeLook = 0, m_runView = 0, m_turnView = 0, m_boostView = 0;
    bool m_helm = false;
    bool m_helmHud = true;
    bool m_detailHud = false;
    int m_cruiseIndex = 0;
    app::ActionId m_ahead = 0, m_astern = 0, m_port = 0, m_starboard = 0, m_relaunch = 0, m_chase = 0, m_nextCruise = 0;
    bool m_follow = false;
    std::vector<Lamp> m_lamps;
    std::vector<InstanceId> m_bed; // the island and its rocks
    bool m_shores = true;
    // The boat's wake and spray, and the boat under way (a body, an engine, a rudder).
    WakeId m_wake, m_yachtWake;
    ParticleSystemId m_froth, m_crestSpray, m_bubbles, m_anchorDrops;
    glm::mat4 m_propPose{1.f};
    Random m_sprayRandom{5749};
    float m_sprayDt = 0.f;
    bool m_lensWet = false, m_washEnabled = false;
    double m_mistDt = 0;
    ParticleSystemId m_mist;
    std::vector<glm::vec3> m_drops;
    double m_probeBudget = 0;
    std::uint32_t m_sample = 0;
    JobSystem* m_jobs = nullptr;
    std::unique_ptr<PhysicsWorld> m_world;
    double m_sailTime = 0.0; // the section's clock the physics has reached, and what is left of it for a tick
    double m_owed = 0.0;
    struct Tick {
        float share = 1.f, rate = 0.f; // its place between the two frames' waves, and frames per second of it
    } m_tick;
    bool m_seaCut = true; // the next waves do not follow from the last ones
    bool m_freeze = false, m_surveyCamera = false;
    double m_clock = 0.0;
    // Frames since the waves were held and anything was last set: a script waits for a number of them, so that a
    // capture is the same frame after the view's cut whatever ran before (a wait in seconds ends a frame sooner
    // or later).
    int m_stillFrames = 0;
    const bool m_spit;
    // Free cruise in the great bay and the archipelago of the strategy chart: a short fleet, no town.
    const bool m_isles;
    strategy::Archipelago m_islesSea;
    unsigned m_spitCamera = 0;
    SpitChart m_chart;
    SpitWeather m_spitWeather;
    bool m_spitGroundCover = true;
    bool m_clearAir = false; // scenarios: no haze or fog
    std::size_t m_glassTurn = 0;
    // The step of the wet panes that is under way (wetScreen). Last, so that it ends before what it works on goes.
    struct GlassWork {
        JobSystem* jobs = nullptr;
        Job job;
        ~GlassWork() { wait(); }
        void wait() const {
            if (jobs) jobs->wait(job);
        }
    } m_glassWork;
};

} // namespace

// Keep the initial hull clear of installations which do not appear in the depth grid.
bool clearDeparture(glm::vec2 at, int scene) {
    if (scene == 0) {
        for (const auto& ship : bay::Ships::roadstead)
            if (glm::distance(at, ship.at) < ship.swing + 18.f) return false;
        return glm::distance(at, bay::Yard::quay) > 230.f; // outside the moles too
    }
    if (scene != 2) return true;
    const auto pier = WaterSection::kPierFoot;
    if (glm::distance(at, glm::vec2(pier.x, glm::clamp(at.y, pier.z - Pier::length, pier.z))) < 20.f) return false;
    for (auto p : {glm::vec2(-52, -196), glm::vec2(-68, -199), glm::vec2(86, -168), glm::vec2(-34, -205),
                   glm::vec2(58, -262), glm::vec2(-95, -318)})
        if (glm::distance(p, at) < 24.f) return false;
    for (int i = 1; i < island::Crossing::spans; ++i) {
        auto p = island::Crossing::at(i);
        if (glm::distance(at, glm::vec2(p.x, p.z)) < 30.f) return false;
    }
    return true;
}

// Use the same height queries as the boats. A survey needs no graphics, physics world or live player.
void sampleHarbour(MenuSurvey& grid, bool islands) {
    grid.side = islands ? 768 : 512;
    grid.cell = islands ? 1.5f : 3.f;
    grid.origin = islands ? glm::vec2(-576) : glm::vec2(-768, -900);
    std::unique_ptr<WaterSection> keys;
    if (islands) {
        keys = std::make_unique<WaterSection>(WaterSection::Level::Isles);
        keys->m_shelves.resize(strategy::keys.size());
        keys->channelCells = 148;
        keys->m_channel = keys->channelGrid(glm::vec2(-592), keys->channelCells);
        for (int i = 0; i < int(strategy::strandIndex); ++i) keys->bankAt(i);
        auto model = strategy::strandModel("strand-key", 0);
        if (!model) return;
        const auto centre = strategy::keys[strategy::strandIndex].centre;
        for (const auto& mesh : model->meshes) {
            if (model->materials[mesh.material].name != "Strand sand") continue;
            quench::render::MeshData bed;
            for (const auto& v : mesh.vertices)
                bed.vertices.push_back({glm::vec3(centre.x, -16, centre.y) + v.position});
            if (!strategy::strandShelf(keys->m_shelves[strategy::strandIndex], bed)) return;
        }
    }
    grid.heights.resize(grid.side * grid.side);
    for (int y = 0; y < grid.side; ++y)
        for (int x = 0; x < grid.side; ++x) {
            const auto p = grid.origin + glm::vec2(x, y) * grid.cell;
            const float h = keys ? keys->openSeaFloor(p) : seaFloor(p);
            grid.heights[y * grid.side + x] = std::int16_t(std::round(32.f * std::clamp(h, -100.f, 1000.f)));
        }
}

std::unique_ptr<Section> makeWaterSection() { return std::make_unique<WaterSection>(); }

std::unique_ptr<Section> makeStrategySection() { return std::make_unique<WaterSection>(WaterSection::Level::Strategy); }

std::unique_ptr<Section> makeIslesSection() { return std::make_unique<WaterSection>(WaterSection::Level::Isles); }

std::unique_ptr<Section> makeSpitSection() { return std::make_unique<WaterSection>(WaterSection::Level::Spit); }

} // namespace demo
