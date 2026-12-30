#pragma once

#include "DepartureWeather.h"
#include "Livery.h"
#include "TextureSizes.h"

#include <quench/app/App.h>
#include <quench/app/Input.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>
#include <quench/render/Renderer.h>
#include <quench/ui/Canvas.h>
#include <quench/water/Water.h>

#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <string>

namespace demo {
// Keep older pinned engine builds usable while testing the new renderer locally.
template <class Settings>
constexpr bool hasWaterRays = requires(Settings& s) { s.waterRayReflections; };
template <class Settings>
void setWaterRays(Settings& settings, bool enabled) {
    if constexpr (hasWaterRays<Settings>) settings.waterRayReflections = enabled;
}
template <class Stats>
bool waterRaysActive(const Stats& stats) {
    if constexpr (requires { stats.waterReflectionsTraced; }) return stats.waterReflectionsTraced;
    return false;
}

// Whether a view that needs no rays for now keeps their data on the GPU, else the engine's hold time frees it.
template <class Settings>
void holdRays(Settings& settings, bool keep) {
    if constexpr (requires { settings.rayHoldFrames; }) settings.rayHoldFrames = keep ? 0 : Settings{}.rayHoldFrames;
}

template <class Settings>
void filterWaterImage(Settings& settings, bool enabled) {
    if constexpr (requires { settings.waterReflectionFilter; }) settings.waterReflectionFilter = enabled;
}
template <class Settings>
bool waterImageFiltered(const Settings& settings) {
    if constexpr (requires { settings.waterReflectionFilter; }) return settings.waterReflectionFilter;
    return false;
}

// The sea mirrors what a wing or a boat within `reach` m of the camera hides (0: only what the frame shows).
template <class Settings>
void mirrorBehindNear(Settings& settings, float reach) {
    if constexpr (requires { settings.waterNearReach; }) settings.waterNearReach = reach;
}
template <class Stats>
unsigned nearInWaterImage(const Stats& stats) {
    if constexpr (requires { stats.waterNearInstances; }) return stats.waterNearInstances;
    return 0;
}

// How the textures of the scene are filtered: bilinear, trilinear or with so many taps along a slanted surface.
struct TextureFilterChoice {
    const char* id; // scenarios
    const char* name;
    int method; // render::TextureFilter
    float anisotropy;
};
inline constexpr std::array textureFilters{
    TextureFilterChoice{"bilinear", "Bilinear", 0, 1.f}, TextureFilterChoice{"trilinear", "Trilinear", 1, 1.f},
    TextureFilterChoice{"4x", "Anisotropic 4x", 2, 4.f}, TextureFilterChoice{"8x", "Anisotropic 8x", 2, 8.f},
    TextureFilterChoice{"16x", "Anisotropic 16x", 2, 16.f}};

// `sharp`: the temporal upscaler gets the texture detail of the window's size instead of the smaller frame's.
template <class Settings>
void filterTextures(Settings& settings, const TextureFilterChoice& choice, bool sharp) {
    if constexpr (requires { settings.textureFilter; }) {
        settings.textureFilter = decltype(settings.textureFilter)(choice.method);
        settings.textureAnisotropy = choice.anisotropy;
        settings.textureUpscaleBias = sharp;
    }
}
// The height whose detail the frame's textures show: the window's when the upscaler is to rebuild it.
template <class Stats>
unsigned textureHeight(const Stats& stats) {
    if constexpr (requires { stats.textureMipBias; })
        return unsigned(std::lround(float(stats.renderHeight) * std::exp2(-std::min(stats.textureMipBias, 0.f))));
    return stats.renderHeight;
}

// Keep the pre-current engine pin usable during local Quench development.
template <class Desc>
constexpr bool hasWaterCurrent = requires(Desc& d) { d.current.wakeVelocity(); };

struct CurrentSettings {
    static constexpr bool supported = hasWaterCurrent<quench::water::WaterDesc>;
    float speed = 0.5f;  // m/s
    float bearing = 0.f; // compass bearing towards which the water moves
    float turbulence = 0.25f;
    bool wake = true;
    bool wash = true;
    bool boat = false;
    bool operator==(const CurrentSettings&) const = default;
};

class CruiserMenu {
    using V = glm::vec2;
    using Rect = quench::ui::Rect;
    using App = quench::app::App;
    using Indirect = quench::render::IndirectLight;
    using SunShadows = quench::render::SunShadows;
    using Settings = quench::render::RenderSettings;
    enum Option { Scale, Waves, Shadows, Sky, Mirrors, Count };
    using Profile = std::array<int, Count>;
    // The menu cycles in both directions. Append 50% after 100% to keep the saved v1 indices.
    static constexpr float scales[]{0.6f, 0.75f, 0.9f, 1.f, 0.5f};
    static constexpr int sizes[]{int(std::size(scales)), 3, 3, 3, 3};
    static constexpr Profile presets[]{{0, 0, 0, 1, 0}, {2, 1, 1, 2, 1}, {3, 2, 2, 2, 1}};
    static constexpr auto file = "cruiser-graphics-v1.txt";
    // In a file of its own: builds from before this choice refuse a longer one of the first kind and would start with
    // their defaults.
    static constexpr auto treeFile = "cruiser-trees-v1.txt";
    // A file of its own for the same reason.
    static constexpr auto filterFile = "cruiser-filter-v1.txt";
    static constexpr auto pathFile = "cruiser-path-v1.txt";
    enum PathMode { PathsOff, PathsLive, PathsPaused };
    PathMode paths = PathsOff;
    bool canAccumulate = false;
    bool canDenoise = false;
    static constexpr int filterCount = int(textureFilters.size());
    // One of textureFilters, independent of the preset. 8x has most of the detail of 16x for a third of its cost.
    int filter = 3;
    Profile quality{};
    // Keep the comparison independent of the selected quality preset.
    bool distantScenery = true;
    bool limitShadows = false;
    bool raySupported = false;
    bool waterRaysSupported = false;
    bool savedRayShadows = false;
    // A saved lighting choice takes precedence over the device default and survives quality changes.
    int indirect = 0; // Light: sky, screen, hybrid, full
    int textureSize = textures::High; // independent of the preset like the light
    static constexpr std::array treeReaches{1.f, 2.f, 3.f, 4.f, 6.f, 1000.f / 120.f};
    static constexpr int treeSteps = int(treeReaches.size());
    int trees = 0; // how far the great bay's trees are models, one of treeReaches. Independent of the preset, too
    bool hybridSupported = false;
    // Below 100% a temporal upscaler rebuilds the window's pixels from several frames (MetalFX; the renderer scales
    // bilinearly where there is none). Phones keep the bilinear scale their presets were chosen with.
    bool upscales = false;
    enum Light { SkyLight, ScreenLight, HybridLight, FullLight, LightCount };
    static constexpr int textureRow = 2; // under Render scale, where the engine can change the sizes
    static constexpr int optionRow(int option) { return option + 1 + int(textures::supported && option > Scale); }
    static constexpr int pathRow = Count + 1 + int(textures::supported);
    static constexpr int indirectRow = pathRow + 1;
    static constexpr int rayRow = indirectRow + 1;
    static constexpr int distanceRow = rayRow + 1;
    static constexpr int rangeRow = distanceRow + 1;
    static constexpr int filterRow = rangeRow + 1;
    static constexpr int treeRow = filterRow + 1; // where the great bay is
    quench::ui::FontId font{};
    enum class Page { Main, Graphics, Current };
    Page page = Page::Main;
    static constexpr int currentRow = 4;
    static constexpr int routeRow = currentRow + int(CurrentSettings::supported);
    static constexpr int mainRows = routeRow + 3;
    static constexpr const char* currentNames[]{"Speed",          "Flow towards", "Turbulence", "Wake foam & waves",
                                                "Propeller wash", "Boat drift"};
    bool draggingMouse = false;
    std::optional<std::uint64_t> draggingFinger;
    static constexpr const char* routes[]{"Day",      "Dawn",    "Storm",   "Night",       "Saltbay",
                                          "Bowrider", "Yacht",   "Cay 172", "Fastback GT", "Jet 190",
                                          "Sloop 22", "Tiki 26", "Spark 90", "Gale 38", "Angler", "Thunder", "Squall 33"};
    int focus = 0;
    static constexpr const char* showerNames[]{"Off", "Now and then", "Often"};
    int showerRow() const { return showerChoice && isles && !strategy && !onCall ? switchRow + int(elsewhere) : -1; }
    // The names and values of the graphics options, with a row for the textures also where there is none.
    static constexpr const char* optionNames[]{"Preset",         "Render scale", "Textures",        "Water",
                                               "Shadows",        "Clouds",       "Reflections",     "Path tracing",
                                               "Indirect light", "Ray shadows",  "Distant scenery", "Shadow range",
                                               "Texture filter", "Tree distance"};
    static constexpr const char* optionValues[][6] = {{"Performance", "Balanced", "Quality", "Custom"},
                                                      {"60 %", "75 %", "90 %", "100 %", "50 %"},
                                                      {"High", "Medium", "Low"},
                                                      {"Low", "Medium", "High"},
                                                      {"1024", "2048", "4096"},
                                                      {"Off", "Layer", "Volumetric"},
                                                      {"Off", "SSR", "RT + SSR"},
                                                      {"Off", "Live", "On pause"},
                                                      {"Sky", "Screen", "Hybrid", "Full"},
                                                      {"Off", "On"},
                                                      {"Off", "On"},
                                                      {"Full", "120 m max"},
                                                      {textureFilters[0].name, textureFilters[1].name, textureFilters[2].name,
                                                       textureFilters[3].name, textureFilters[4].name},
                                                      {"120 m", "240 m", "360 m", "480 m", "720 m", "1 km"}};
    static_assert(std::size(optionNames) == treeRow + 1 + int(!textures::supported) &&
                  std::size(optionValues) == std::size(optionNames));
    static constexpr int named(int row) { return row + int(!textures::supported && row >= textureRow); }
    int profile() const {
        for (int i = 0; i < 3; ++i)
            if (quality == presets[i]) return i;
        return 3;
    }
    void save(const App& app) const {
        if (app.scripted()) return;
        std::string data;
        for (int v : quality) data += char('0' + v);
        data += distantScenery ? '1' : '0';
        data += limitShadows ? '1' : '0';
        data += savedRayShadows ? '1' : '0';
        data += char('a' + indirect);
        // Left out at full size: builds from before this choice refuse a longer file.
        if (textureSize != textures::High) data += char('0' + textureSize);
        if (auto r = quench::fs::writeUserText(file, data); !r)
            quench::log::warning("cruiser", "Graphics preferences: {}", r.error());
    }
    void saveTrees(const App& app) const {
        if (app.scripted()) return;
        if (auto r = quench::fs::writeUserText(treeFile, std::string(1, char('1' + trees))); !r)
            quench::log::warning("cruiser", "Tree distance: {}", r.error());
    }
    void saveFilter(const App& app) const {
        if (app.scripted()) return;
        if (auto r = quench::fs::writeUserText(filterFile, textureFilters[std::size_t(filter)].id); !r)
            quench::log::warning("cruiser", "Texture filter: {}", r.error());
    }
    struct Layout {
        float u;
        V origin;
        int rows;
        float height;
        Layout(const App& app, Page page, bool strategy, bool onCall, bool isles, bool woods, bool elsewhere,
               bool showerChoice)
            : rows(page == Page::Graphics  ? treeRow + int(woods)
                   : page == Page::Current ? int(std::size(currentNames))
                   : onCall                ? 4
                            : (isles ? switchRow : mainRows + int(!strategy)) + int(elsewhere && !strategy) +
                                  int(showerChoice && isles && !strategy)),
              height(66.f + 44.f * rows + (strategy && page == Page::Main ? 60.f : 0.f)) {
            auto a = app.safeArea();
            u = std::min({float(a.width) / 370.f, float(a.height) / (height + 12.f), 1.55f});
            origin = {float(a.x) + std::min(32.f * u, (float(a.width) - 350 * u) * 0.5f),
                      float(a.y) + (float(a.height) - height * u) * 0.5f};
        }
        V at(float x, float y) const { return origin + V(x, y) * u; }
        Rect row(int i) const { return Rect::at(at(12, 54 + 44.f * float(i)), {326 * u, 44 * u}); }
    };

public:
    static constexpr int restartRow = routeRow + 1, switchRow = routeRow + 2;
    static constexpr int cay = 7, fastback = 8;
    static constexpr int jet = 9, sloop = 10, tiki = 11, spark = 12, pilot = 13, angler = 14, thunder = 15, squall = 16;
    static constexpr int routeCount = int(std::size(routes));
    bool open = false;
    bool strategy = false;
    bool onCall = false;
    // The archipelago's short fleet has neither the strategy chart nor the rescue dispatch.
    bool isles = false;
    livery::Choices paint;
    bool menuFleet = false, archipelagoStart = false;
    std::optional<glm::vec2> departure; // picked on the relief map, in world metres
    DepartureWeather weather;
    static constexpr std::array menuRoutes{0, cay, jet, 5,
        squall,
#if !CRUISER_ISLES_ONLY
        pilot,
#endif
        angler,
    };
    bool woods = false; // the great bay's stand in this level
    // How often showers pass over the great bay (BayShowers::Frequency). Its row is there where showerChoice is set.
    int showers = 0;
    bool showerChoice = false;
    // The great bay and the home lagoon are two levels too large to keep side by side. The last row of either starts
    // the game again in the other one, on desktops.
    bool elsewhere = false;
    int elsewhereRow() const { return !elsewhere || strategy || onCall ? -1 : isles ? switchRow : mainRows + 1; }
    static constexpr std::array isleRoutes{jet, angler, 5, 0, cay, squall};
    int nextRoute(int cruise) const {
        if (menuFleet) {
            const auto it = std::ranges::find(menuRoutes, cruise);
            return it == menuRoutes.end() || it + 1 == menuRoutes.end() ? menuRoutes.front() : it[1];
        }
        if (!isles) return (cruise + 1) % routeCount;
        const auto it = std::ranges::find(isleRoutes, cruise);
        return it == isleRoutes.end() || it + 1 == isleRoutes.end() ? isleRoutes.front() : it[1];
    }
    const char* routeName(int route) const { return (isles || menuFleet) && route == 0 ? "Sport Cruiser" : routes[route]; }
    // Keep the mode switch last so Up from Resume still toggles between
    // the two main modes. Free cruise alone also has a rescue dispatch.
    static constexpr int rescueRow = switchRow;
    V rowCenter(const App& app, int i) const {
        return Layout(app, page, strategy, onCall, isles, woods, elsewhere, showerChoice).row(i).center();
    }
    quench::ui::FontId hudFont() const { return font; }

    // ---- the graphics options one by one, for this menu's page and the main menu's
    struct Choices { // what a row offers, from less to more
        std::array<int, 6> values{};
        int count = 0;
    };
    int optionCount() const { return treeRow + int(woods); }
    static const char* optionName(int row) { return optionNames[named(row)]; }
    static const char* optionValue(int row, int value) { return optionValues[named(row)][value]; }
    // Why a row has nothing to choose now, or null.
    const char* optionOff(int row) const {
        if (row == pathRow && !canAccumulate) return "Unavailable";
        if (tracing() &&
            (row == optionRow(Shadows) || row == optionRow(Mirrors) || row == indirectRow || row == rayRow))
            return "Path traced";
        if (row == optionRow(Mirrors) && quality[Waves] == 0) return "Sky only";
        if (row == rayRow && !raySupported) return "Unavailable";
        return nullptr;
    }
    Choices choices(int row) const {
        if (row == pathRow)
            return canDenoise ? Choices{{PathsOff, PathsLive, PathsPaused}, 3} : Choices{{PathsOff, PathsPaused}, 2};
        if (row == optionRow(Scale)) return {{4, 0, 1, 2, 3}, 5};
        if (textures::supported && row == textureRow) return {{2, 1, 0}, 3};
        if (row == rangeRow) return {{1, 0}, 2};
        const int count = row == 0                    ? 3
                          : row == indirectRow        ? hybridSupported ? int(LightCount) : int(HybridLight)
                          : row == treeRow            ? treeSteps
                          : row == filterRow          ? filterCount
                          : row > indirectRow         ? 2
                          : row == optionRow(Mirrors) ? canTraceWater() ? 3 : 2
                                                      : 3;
        return {{0, 1, 2, 3, 4, 5}, count};
    }
    // The preset's is 3 when the choices below it are none of the three.
    int chosen(int row) const {
        return row == 0                                  ? profile()
               : row == treeRow                          ? trees
               : row == filterRow                        ? filter
               : row == rangeRow                         ? int(limitShadows)
               : row == distanceRow                      ? int(distantScenery)
               : row == rayRow                           ? int(savedRayShadows)
               : row == pathRow                          ? int(paths)
               : row == indirectRow                      ? indirect
               : textures::supported && row == textureRow ? textureSize
                                                         : quality[std::size_t(named(row) - (row > 1 ? 2 : 1))];
    }
    // The ray shadows chosen here count from the next start; toggleRayShadows changes a running game's.
    void choose(const App& app, int row, int value) {
        if (optionOff(row)) return;
        if (row == pathRow) {
            if (value == PathsLive && !canDenoise) return;
            paths = PathMode(value);
            if (!app.scripted()) {
                const char* mode = paths == PathsLive ? "live" : paths == PathsPaused ? "paused" : "off";
                if (auto r = quench::fs::writeUserText(pathFile, mode); !r)
                    quench::log::warning("cruiser", "Path tracing: {}", r.error());
            }
            return;
        }
        if (row == treeRow) {
            trees = value;
            return saveTrees(app);
        }
        if (row == filterRow) {
            filter = value;
            return saveFilter(app);
        }
        if (row == 0) quality = presets[value];
        else if (row == rangeRow) limitShadows = value != 0;
        else if (row == distanceRow) distantScenery = value != 0;
        else if (row == rayRow) savedRayShadows = value != 0;
        else if (row == indirectRow) indirect = value;
        else if (textures::supported && row == textureRow) textureSize = value;
        else quality[std::size_t(named(row) - (row > 1 ? 2 : 1))] = value;
        save(app);
    }
    // The next choice in either direction, round and round.
    void step(const App& app, int row, int way) {
        const Choices c = choices(row);
        const auto end = c.values.begin() + c.count;
        const auto at = std::find(c.values.begin(), end, chosen(row));
        const int now = at != end ? int(at - c.values.begin()) : way > 0 ? -1 : c.count;
        choose(app, row, c.values[std::size_t((now + c.count + way) % c.count)]);
    }
    float renderScale() const { return scales[quality[Scale]]; }
    float shadowRange(float distance) const { return limitShadows ? std::min(distance, 120.f) : distance; }
    bool distanceEnabled() const { return distantScenery; }
    enum Result { Stay, Resume, Next, Restart, SwitchMode, ResetCamera, Rescue, FreeCruise, Elsewhere };
    bool canTraceWater() const { return waterRaysSupported; }
    int mirrors() const { return quality[Mirrors]; }
    int textures() const { return textures::supported ? textureSize : textures::High; }
    // How many times as far as usual the trees of the great bay are models instead of pictures.
    float treeReach() const { return woods ? treeReaches[std::size_t(trees)] : 1.f; }
    // Scenarios: 1 to 6.
    bool setTrees(int step) {
        if (step < 1 || step > treeSteps) return false;
        trees = step - 1;
        return true;
    }
    // Scenarios: "bilinear", "trilinear", "4x", "8x" or "16x".
    bool setFilter(std::string_view id) {
        const auto it = std::ranges::find(textureFilters, id, &TextureFilterChoice::id);
        if (it == textureFilters.end()) return false;
        filter = int(it - textureFilters.begin());
        return true;
    }
    // Scenarios: "high", "medium" or "low".
    bool setTextures(std::string_view name) {
        constexpr std::string_view names[]{"high", "medium", "low"};
        const auto it = std::ranges::find(names, name);
        if (!textures::supported || it == std::end(names)) return false;
        textureSize = int(it - std::begin(names));
        return true;
    }
    // Scenarios choose the light without walking through the menu: "sky", "screen", "hybrid" or "full".
    bool setLight(std::string_view name) {
        constexpr std::string_view names[]{"sky", "screen", "hybrid", "full"};
        for (int i = 0; i < LightCount; ++i)
            if (name == names[i]) {
                indirect = std::min(i, int(hybridSupported ? FullLight : ScreenLight));
                return true;
            }
        return false;
    }
    bool startWithRayShadows() const { return raySupported && savedRayShadows; }
    bool tracing() const { return paths == PathsLive || (open && paths == PathsPaused); }
    // Apply to a frame copy. Restoring the normal renderer must also restore its scaler,
    // shadow mode and probe settings. Explicit reference captures keep their own setup.
    void applyPaths(Settings& s) const {
        if (s.pathTracer || !tracing()) return;
        s.pathTracer = true;
        if (paths == PathsLive) {
            s.upscaling = quench::render::Upscaling::TemporalDenoised;
            s.pathBounces = 3;
        } else {
            s.upscaling = quench::render::Upscaling::Spatial;
        }
    }
    // A device can advertise denoising and still reject this window size. Quench then
    // accumulates stills. Avoid restarting that mean every frame while the boat moves.
    void checkPaths(const quench::render::ActiveEffects& effects) {
        if (!tracing() || (effects.pathTracer && (paths != PathsLive || effects.pathLive))) return;
        canDenoise = false;
        canAccumulate = effects.pathTracer;
        paths = PathsOff;
        quench::log::warning("cruiser", "Path tracing unavailable at this size. Restoring normal rendering.");
    }
    void toggleRayShadows(const App& app, Settings& s) {
        if (!raySupported || tracing()) return;
        // The launch flag can override the saved value for this run.
        savedRayShadows = s.sunShadows != SunShadows::RayTraced;
        s.sunShadows = savedRayShadows ? SunShadows::RayTraced : SunShadows::ShadowMaps;
        save(app);
    }
    void init(App& app) {
        raySupported = app.device().caps().rayTracing;
        canAccumulate = raySupported && !app.mobile();
        canDenoise = canAccumulate && app.device().caps().denoisedUpscaling;
        paths = PathsOff;
        hybridSupported = raySupported && !app.mobile();
        upscales = app.device().caps().temporalUpscaling && !app.mobile();
        // Keep local bounce on for a new installation and for pre-lighting profiles.
        // Screen needs no acceleration structure. Quench falls back to Sky if even that pass is unavailable.
        indirect = hybridSupported ? FullLight : ScreenLight;
        // Hybrid water reflections can prevent startup on iPhone even with hardware RT.
        // Leave ray shadows independent and use the same gate for restore, cycling and rendering.
        waterRaysSupported = raySupported && hasWaterRays<Settings> && !app.mobile();
        font = quench::ui::addFont("cruiser", {"fonts/Manrope-Bold.ttf"});
        quality = app.mobile() ? Profile{2, 0, 1, 2, 1} : Profile{3, 1, 1, 2, 1};
        if (isles) {
            // Desktop departures share the same sky. Keep the lighter layer on the web and on phones.
            if (app.mobile() || app.device().caps().backend == quench::gpu::Backend::WebGpu) quality[Sky] = 1;
            // Keep the large island's initial pixel budget on Retina displays.
            const double pixels = double(app.pixelWidth()) * double(app.pixelHeight());
            for (const int smaller : {2, 1, 0, 4})
                if (!app.scripted() && pixels * std::pow(double(scales[quality[Scale]]), 2.) > 1.6e6)
                    quality[Scale] = smaller;
        }
        // A new player's large window, a Retina screen's for one, starts at about as many pixels as a 1080p frame has
        // and is scaled up. Scenarios always start at 100%.
        if (upscales && !app.scripted()) {
            constexpr double kHd = 1.1 * 1920 * 1080;
            const double pixels = double(app.pixelWidth()) * double(app.pixelHeight());
            for (const int smaller : {2, 1, 0, 4})
                if (pixels * std::pow(double(scales[quality[Scale]]), 2.) > kHd) quality[Scale] = smaller;
        }
        // Phones and the website keep the filter that they were measured with.
        if (app.mobile() || app.device().caps().backend == quench::gpu::Backend::WebGpu) setFilter("4x");
        if (app.scripted()) return;
        if (canAccumulate && quench::fs::userExists(pathFile)) {
            if (const auto mode = quench::fs::readUserText(pathFile); mode) {
                if (*mode == "live" && canDenoise) paths = PathsLive;
                if (*mode == "paused") paths = PathsPaused;
            }
        }
        // Rays spare a graphics card under Windows the shadow maps of the woods, the slowest part of its frame there.
        savedRayShadows = raySupported && app.device().caps().backend == quench::gpu::Backend::SdlGpu;
        if (quench::fs::userExists(treeFile))
            if (const auto reach = quench::fs::readUserText(treeFile); reach && reach->size() == 1)
                setTrees(reach->front() - '0');
        if (quench::fs::userExists(filterFile))
            if (const auto id = quench::fs::readUserText(filterFile)) setFilter(*id);
        if (!quench::fs::userExists(file)) return;
        const auto data = quench::fs::readUserText(file);
        if (data && restore(*data) && app.mobile()) save(app);
    }
    // A saved set of choices: the five preset values, then optional flags in order of introduction. True when it
    // asked for more than this device has. Anything malformed is ignored.
    bool restore(std::string_view data) {
        if (data.size() < Count || data.size() > Count + 5) return false;
        if (data.size() == Count + 5 && (data.back() < '0' || data.back() >= '0' + textures::SizeCount)) return false;
        Profile p{};
        for (std::size_t i = 0; i < Count; ++i) {
            p[i] = data[i] - '0';
            if (p[i] < 0 || p[i] >= sizes[i]) return false;
        }
        const bool fallback = !canTraceWater() && p[Mirrors] == 2;
        if (fallback) p[Mirrors] = 1;
        quality = p;
        distantScenery = data.size() == Count || data[Count] != '0';
        limitShadows = data.size() >= Count + 2 && data[Count + 1] == '1';
        savedRayShadows = data.size() >= Count + 3 && data[Count + 2] == '1';
        textureSize = data.size() == Count + 5 ? data.back() - '0' : textures::High;
        if (data.size() >= Count + 4) {
            // Letters since Full. Profiles from before it hold digits, and their highest level becomes the new one.
            const char light = data[Count + 3];
            const int best = hybridSupported ? FullLight : ScreenLight;
            if (light >= 'a' && light < 'a' + LightCount) indirect = std::min(light - 'a', best);
            else if (light >= '0' && light <= '2')
                indirect = light == '2' ? best : light - '0';
        }
        return fallback;
    }
    void apply(Settings& s) const {
        s.renderScale = renderScale();
        s.upscaling = upscales && s.renderScale < 1.f ? quench::render::Upscaling::Temporal
                                                      : quench::render::Upscaling::Bilinear;
        filterTextures(s, textureFilters[std::size_t(filter)], upscales);
        // One ray toward the sun: the shadow's history holds enough of them, a second one costs more than it shows.
        s.shadowRays = 1;
        s.water = quench::render::Water(1 + quality[Waves]);
        s.shadowMapSize = 1024u << quality[Shadows];
        // "Layer" is the cheaper one of the two that have bodies. The website keeps the flat sheet for it, for its visitors
        // bring any graphics chip. Quench draws that sheet by itself where a device has no 3D textures for the others.
#if defined(__EMSCRIPTEN__)
        constexpr auto layer = quench::render::Clouds::Layer;
#else
        constexpr auto layer = quench::render::Clouds::Relief;
#endif
        constexpr quench::render::Clouds skies[]{quench::render::Clouds::Off, layer, quench::render::Clouds::Volumetric};
        s.clouds = skies[quality[Sky]];
        s.waterReflections = quality[Mirrors] != 0;
        constexpr Indirect lights[]{Indirect::Sky, Indirect::ScreenSpace, Indirect::Hybrid, Indirect::Gather};
        s.indirectLight = lights[indirect];
        if (indirect) s.indirectRange = indirect == FullLight ? 50.f : 24.f;
        if (indirect >= HybridLight) {
            s.probeSpacing = .55f;
            s.probeCascades = indirect == FullLight ? 3 : 1;
            s.probeUpdatePeriod = indirect == FullLight ? 8 : 4;
            s.probeRelocation = s.probeClassification = true;
        }
        setWaterRays(s, canTraceWater() && quality[Mirrors] == 2);
    }
    void show() {
        draggingMouse = false;
        draggingFinger.reset();
        open = true;
        page = Page::Main;
        focus = 0;
    }
    Result input(const App& app, Settings& settings, bool back, int& minute, int& sky, int skyCount,
                 CurrentSettings& current) {
        const auto& in = app.input();
        const Layout l(app, page, strategy, onCall, isles, woods, elsewhere, showerChoice);
        const bool graphics = page == Page::Graphics;
        const bool mainPage = page == Page::Main;
        const int rows = l.rows;
        using Button = quench::app::GamepadButton;
        auto press = [&](Button button) { return !strategy && in.gamepadPressed(button); };
        back |= press(Button::East);
        const int move = int(in.keyPressed(SDL_SCANCODE_DOWN) || press(Button::DpadDown)) -
                         int(in.keyPressed(SDL_SCANCODE_UP) || press(Button::DpadUp));
        focus = (focus + rows + move) % rows;
        int step = int(in.keyPressed(SDL_SCANCODE_RIGHT) || press(Button::DpadRight)) -
                   int(in.keyPressed(SDL_SCANCODE_LEFT) || press(Button::DpadLeft));
        bool activate = in.keyPressed(SDL_SCANCODE_RETURN) || press(Button::South);
        auto scrub = [&](V p) {
            minute = int(std::round(1439.f * std::clamp((p.x - l.at(164, 0).x) / (152 * l.u), 0.f, 1.f)));
        };
        auto select = [&](V p, std::optional<std::uint64_t> finger) {
            if (p.y < l.row(0).min.y && Rect::at(l.origin, {350 * l.u, 54 * l.u}).contains(p)) back = true;
            for (int i = 0; i < rows; ++i)
                if (l.row(i).contains(p)) {
                    focus = i;
                    if (mainPage && !onCall && i == 2 && p.x >= l.at(152, 0).x) {
                        draggingFinger = finger;
                        draggingMouse = !finger;
                        scrub(p);
                        return;
                    }
                    activate = true;
                    step = p.x < l.at(243, 0).x ? -1 : 1;
                }
        };
        if (!in.mouseFromTouch() && in.mousePressed(quench::app::MouseButton::Left))
            select(in.mousePosition(), std::nullopt);
        if (draggingMouse) {
            if (in.mouseDown(quench::app::MouseButton::Left))
                scrub(in.mousePosition());
            else
                draggingMouse = false;
        }
        for (const auto& f : in.fingers())
            if (draggingFinger == f.id) {
                scrub(f.position);
                if (f.released) draggingFinger.reset();
                break;
            } else if (f.pressed && !draggingFinger) {
                select(f.position, f.id);
                break;
            }
        if (back) {
            if (mainPage) return Resume;
            focus = graphics ? 1 : currentRow;
            page = Page::Main;
            return Stay;
        }
        if (page == Page::Current) {
            if (!activate && !step) return Stay;
            if (!step) step = 1;
            switch (focus) {
            case 0: current.speed = std::clamp(std::round(current.speed * 10) + step, 0.f, 30.f) / 10; break;
            case 1: current.bearing = std::fmod(current.bearing + 360.f + step * 15.f, 360.f); break;
            case 2: current.turbulence = std::clamp(std::round(current.turbulence * 20) + step, 0.f, 20.f) / 20; break;
            case 3: current.wake = !current.wake; break;
            case 4: current.wash = !current.wash; break;
            case 5:
                if (!strategy) current.boat = !current.boat;
                break;
            }
            return Stay;
        }
        if (mainPage) {
            if (onCall && focus >= 2) {
                if (!activate) return Stay;
                return focus == 2 ? Restart : FreeCruise;
            }
            if (focus == 2) {
                if (activate || step) minute = (minute + 1440 + 15 * (step ? step : 1)) % 1440;
                return Stay;
            }
            if (focus == 3) {
                if (activate || step) sky = (sky + skyCount + (step ? step : 1)) % skyCount;
                return Stay;
            }
            if (focus == showerRow()) {
                constexpr int count = int(std::size(showerNames));
                if (activate || step) showers = (showers + count + (step ? step : 1)) % count;
                return Stay;
            }
            if (!activate) return Stay;
            if (focus == 0) return Resume;
            if (focus == 1 || (CurrentSettings::supported && focus == currentRow)) {
                page = focus == 1 ? Page::Graphics : Page::Current;
                focus = 0;
                return Stay;
            }
            if (focus == elsewhereRow()) return Elsewhere;
            if (!strategy && !isles && focus == rescueRow) return Rescue;
            if (focus == routeRow) return strategy ? ResetCamera : Next;
            return focus == restartRow ? Restart : SwitchMode;
        }
        if (in.keyPressed(SDL_SCANCODE_T) || (focus == rayRow && (activate || step))) {
            toggleRayShadows(app, settings);
            return Stay;
        }
        if (activate || step) this->step(app, focus, step ? step : 1);
        return Stay;
    }
    void draw(const App& app, int cruise, float speed, int minute, std::string_view weatherName, bool rayActive,
              bool mirrorActive, Indirect activeLight, const CurrentSettings& current, bool manual, bool flying) const {
        using namespace quench::ui;
        const Layout l(app, page, strategy, onCall, isles, woods, elsewhere, showerChoice);
        const bool graphics = page == Page::Graphics;
        const bool mainPage = page == Page::Main;
        auto canvas = Canvas::screen(app);
        const float u = l.u;
        const auto mint = rgb(0x88f4d8), white = rgb(0xf5fbff), muted = rgb(0xabc4cc), ink = rgb(0x092331);
        auto label = [&](float x, float y, float size, Color color, std::string_view text, float align = 0.f) {
            canvas.text(l.at(x, y), {.font = font, .size = u * size, .color = color}, text, {align, 0.5f});
        };
        auto line = [&](float x, float y, float a, float b, Color color) {
            canvas.line(l.at(x, y), l.at(a, b), color, 1.8f * u);
        };
        auto arrow = [&](float x, float y, float d, Color color) {
            line(x - 2 * d, y - 5, x + 3 * d, y, color);
            line(x + 3 * d, y, x - 2 * d, y + 5, color);
        };
        // Preview graphics changes at the same brightness as the running game.
        if (mainPage)
            canvas.rect(Rect::at({0, 0}, {float(app.windowWidth()), float(app.windowHeight())}), rgb(0x041623, 0.31f));
        const auto box = Rect::at(l.origin, {350 * u, l.height * u});
        canvas.rect(box, rgb(0x061927, 0.945f), 17 * u);
        canvas.frame(box, rgb(0xffffff, 0.16f), u, 17 * u);
        if (!mainPage) {
            arrow(28, 28, -1, mint);
            label(48, 28, 21, white, graphics ? "Graphics" : "Current");
            const auto& stats = app.stats();
            if (graphics && !app.deterministic() && stats.fps > 0.0)
                label(216, 28, 12, mint, std::format("{:.0f} FPS  {:.1f} ms", stats.fps, stats.frameMs), 0.5f);
            label(327, 28, 13, mint, "Back", 1);
        } else {
            for (float y : {25.f, 31.f}) {
                line(22, y, 29, y - 4, mint);
                line(29, y - 4, 36, y, mint);
                line(36, y, 43, y - 4, mint);
            }
            label(55, 28, 19, white, onCall ? "LAST LIGHT" : QUENCH_GAME_NAME);
            label(326, 28, 13, mint, "PAUSED", 1);
        }
        const char* main[]{"Resume",
                           "Graphics",
                           "Time of day",
                           "Weather",
                           "Current",
                           strategy ? "Reset camera" : isles ? "Next craft" : "Next cruise",
                           strategy ? "Restart strategy" : "Restart cruise",
                           strategy ? "Free cruise" : "Last Light",
                           "Strategy"};
        for (int i = 0; i < l.rows; ++i) {
            const auto r = l.row(i);
            const float y = 76 + float(i) * 44;
            const bool primary = mainPage && i == 0;
            const bool hover = !app.mobile() && r.contains(app.input().mousePosition());
            canvas.rect(r.grown(-1.5f * u),
                        primary ? mint
                                : rgb(0xbdeeff, hover        ? 0.2f
                                                : i == focus ? 0.14f
                                                             : 0.045f),
                        9 * u);
            if (page == Page::Current) {
                const bool locked = strategy && i == 5;
                label(27, y, 15, locked ? muted : white, currentNames[i]);
                if (locked) {
                    label(243, y, 13, muted, "Off in strategy", .5f);
                    continue;
                }
                std::string value;
                switch (i) {
                case 0: value = std::format("{:.1f} m/s", current.speed); break;
                case 1: {
                    constexpr const char* points[]{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
                    value = std::format("{:.0f}° {}", current.bearing, points[int(current.bearing / 45.f + .5f) % 8]);
                    break;
                }
                case 2: value = std::format("{:.0f}%", current.turbulence * 100); break;
                case 3: value = current.wake ? "On" : "Off"; break;
                case 4: value = current.wash ? "On" : "Off"; break;
                case 5: value = current.boat ? "On" : "Off"; break;
                }
                label(243, y, 14, mint, value, .5f);
                arrow(177, y, -1, muted);
                arrow(315, y, 1, mint);
                continue;
            }
            if (const char* off = graphics ? optionOff(i) : nullptr) {
                label(27, y, 15, muted, optionName(i));
                label(243, y, 14, muted, off, 0.5f);
                continue;
            }
            if (mainPage && onCall && i >= 2) {
                label(27, y, 15, white, i == 2 ? "Restart rescue" : "Free cruise");
                arrow(315, y, 1, mint);
                continue;
            }
            if (mainPage && !strategy && !isles && i == rescueRow)
                label(299, y, 13, mint, app.mobile() ? "Rescue" : "Rescue   /   L", 1);
            const int mainIndex = !CurrentSettings::supported && i >= currentRow ? i + 1 : i;
            label(27, y, 15, primary ? ink : white,
                  graphics              ? i == rayRow && !app.mobile() ? "Ray shadows (T)" : optionName(i)
                  : i == elsewhereRow() ? isles ? "Home lagoon" : "Great bay"
                  : i == showerRow()    ? "Showers"
                                        : main[mainIndex]);
            if (graphics) {
                const int v = i == rayRow ? int(rayActive) : chosen(i);
                const bool fallback = i == optionRow(Mirrors) && v == 2 && !mirrorActive;
                const char* value = fallback ? "SSR fallback" : optionValue(i, v);
                if (i == indirectRow && v > 0) {
                    if (activeLight == Indirect::Sky) value = "Sky fallback";
                    if (activeLight == Indirect::Probes) value = "Grid only";
                    if (activeLight == Indirect::ScreenSpace && v >= HybridLight) value = "Screen only";
                }
                label(243, y, 14, mint, value, 0.5f);
                arrow(177, y, -1, muted);
            }
            if (!graphics && i == 2) {
                label(116, y, 13, mint, std::format("{:02}:{:02}", minute / 60, minute % 60));
                const float knob = 164.f + 152.f * float(minute) / 1439.f;
                line(164, y, 316, y, muted);
                if (knob > 164) line(164, y, knob, y, mint);
                canvas.circle(l.at(knob, y), 6 * u, mint);
                continue;
            }
            if (!graphics && i == 3) {
                label(243, y, 14, mint, weatherName, 0.5f);
                arrow(177, y, -1, muted);
            }
            if (mainPage && i == showerRow()) {
                label(243, y, 14, mint, showerNames[showers], 0.5f);
                arrow(177, y, -1, muted);
            }
            if (mainPage && !strategy && i == routeRow) label(299, y, 13, muted, routeName(nextRoute(cruise)), 1);
            arrow(315, y, 1, primary ? ink : mint);
        }
        if (mainPage) {
            if (!strategy && (cruise == sloop || cruise == tiki)) {
                label(175, l.height - 41, 12, muted,
                      app.mobile() ? "LOW / UP   Sails    IN / OUT   Sheet" : "G   Sails    Q / E   Trim in / Ease",
                      .5f);
                label(175, l.height - 24, 12, muted,
                      app.mobile() ? "Left   Steering    Right   Auxiliary" : "W / S   Auxiliary    A / D   Steer",
                      .5f);
            } else if (flying && app.mobile()) {
                label(175, l.height - 58, 12, muted, "Left   Power and bank   /   Right   Pitch and rudder", .5f);
                label(175, l.height - 41, 12, muted, "FLP   Flaps   /   V   Views", .5f);
                label(175, l.height - 24, 12, muted, "Tap Strategy to return to the chart", .5f);
            } else if (flying) {
                label(175, l.height - 58, 12, muted, "W / S   Power   /   A / D   Bank   /   Q / E   Rudder", .5f);
                label(175, l.height - 41, 12, muted, "Down / Up   Pitch   /   Z / X   Flaps   /   V   Views", .5f);
                label(175, l.height - 24, 12, muted, "R   Reset plane   /   M   Return to strategy", .5f);
            } else if (manual && app.mobile()) {
                label(175, l.height - 58, 12, muted, "Steer on the left   /   Throttle on the right", .5f);
                label(175, l.height - 41, 12, muted, "Drag to orbit   /   Pinch to zoom", .5f);
                label(175, l.height - 24, 12, muted, "Tap Strategy to return to the chart", .5f);
            } else if (manual) {
                label(175, l.height - 58, 12, muted, "W / S   Throttle and reverse   /   A / D   Steer", .5f);
                label(175, l.height - 41, 12, muted, "Drag to orbit   /   Scroll to zoom   /   C   Chase", .5f);
                label(175, l.height - 24, 12, muted, "M   Return to strategy", .5f);
            } else if (strategy && app.mobile()) {
                label(175, l.height - 58, 12, muted, "Select Cruiser or Cay 172, then tap the sea", .5f);
                label(175, l.height - 41, 12, muted, "Tap Land to bring the plane down", .5f);
                label(175, l.height - 24, 12, muted, "Drag to pan   /   Pinch to zoom", .5f);
            } else if (strategy) {
                label(175, l.height - 58, 12, muted, "Right-click to move   /   X stop   /   L land", .5f);
                label(175, l.height - 41, 12, muted, "Drag or WASD to pan   /   Scroll to zoom", .5f);
                label(175, l.height - 24, 12, muted, "Middle or Alt + drag to orbit   /   Q E   /   Z C", .5f);
            }
            label(26, l.height - 8, 11, muted, strategy ? "Open Sea" : onCall ? "Rescue" : routeName(cruise));
            label(324, l.height - 8, 11, muted,
                  cruise == fastback ? std::format("{:.0f} km/h", speed * 3.6f)
                                     : std::to_string(int(std::round(std::abs(speed) * 1.944f))) + " kn",
                  1);
        }
    }
};
} // namespace demo
