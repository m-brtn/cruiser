#pragma once

// The engine demo (examples/demo): one app with a section per engine feature (sections/), each with its own scene,
// camera and render settings behind the Section interface below. DemoGame.h is the app around them: the layouts, the
// camera controls (Camera.cpp), the modes (Modes.cpp: tour, checks, benchmark), the settings and the scenario hooks.

#include <quench/app/App.h>
#include <quench/app/Input.h>
#include <quench/core/Result.h>
#include <quench/render/MeshBuilder.h>
#include <quench/render/Renderer.h>
#include <quench/render/Scene.h>

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

// Orbits a target point: drags turn it, pans move the target, the wheel, pinches and the triggers zoom (Camera.cpp).
struct OrbitCamera {
    glm::vec3 target{0.0f};
    float distance = 8.0f;
    float yaw = 0.0f;      // radians; 0: the camera is on +z looking toward -z
    float pitch = 0.4f;    // radians above the target
    glm::vec3 up{0, 1, 0}; // Camera vertical in a banked cockpit.
    // The lowest pitch the controls reach: below 0 the camera looks up at its target from under it (the water's
    // section, whose camera dives).
    float minPitch = -0.0872665f; // -5 degrees
    float minDistance = 1.5f;
    float maxDistance = 60.0f;
    float fovY = glm::radians(50.0f);
    float minFovX = glm::radians(64.f); // The observer's optical zoom narrows both axes.
    bool focusFar = false;
    float clearancePitch = -1.5707963f; // View only. Preserve the player's pitch behind an obstruction.
    float clearanceReach = 1.f;         // View only. The share of the distance that a ship behind the boat leaves.

    glm::vec3 eye() const;
    glm::mat4 view() const;
    // Widen the vertical field on portrait screens to preserve horizontal coverage.
    float fovFor(float aspect) const;
    // A world-space ray through a window point (points, origin top left).
    void ray(glm::vec2 point, glm::vec2 window, glm::vec3& origin, glm::vec3& direction) const;
    // The window point a world point is drawn at; nullopt behind the camera.
    std::optional<glm::vec2> project(const glm::vec3& world, glm::vec2 window) const;
    // Moves the target in the ground plane by a drag of `points` (screen right and up), scaled with the distance.
    void pan(glm::vec2 points, float windowHeight);
};

// Engine objects every section uses.
struct Context {
    quench::app::App& app;
    quench::render::Renderer& renderer;
    quench::render::SurfaceId checker;  // the demo's checker surface shader (shaders/checker.hlsl)
    quench::render::SurfaceId plants;   // plants swaying in the weather's wind (shaders/plants.hlsl)
    quench::render::SurfaceId canopy;   // Saltwind trees in the bay and the archipelago
    quench::render::SurfaceId shore;    // the island and its submerged shelf
    quench::render::SurfaceId sand;     // the Water section's island: sand, its damp band, grass (shaders/sand.hlsl)
    quench::render::SurfaceId breaker;  // water thrown from a planing bow
    quench::render::SurfaceId propWash; // drifting rafts of wake foam (shaders/propwash.hlsl)
    quench::render::SurfaceId cayProp;
    quench::render::SurfaceId bridge, inlay;
    quench::render::SurfaceId cay;
    quench::render::SurfaceId garden;
    quench::render::SurfaceId sailcloth;
    quench::render::SurfaceId bulkhead;
    quench::render::SurfaceId hull;  // the finishes of the boats with the water on them (shaders/hull.hlsl)
    quench::render::SurfaceId airframe; // the outside of the aircraft with the water on it (shaders/airframe.hlsl)
    quench::render::SurfaceId plume; // aerated streams of the drives (shaders/plume.hlsl)
    quench::render::SurfaceId silt;  // sand off the bed (shaders/silt.hlsl)
    quench::render::SurfaceId slam;  // water thrown aside by a landing (shaders/slam.hlsl)
    quench::render::SurfaceId bay;   // the ground of the island around the great bay (shaders/bay.hlsl)
    quench::render::SurfaceId woods; // its far plants, pictures that turn to the eye (shaders/baywood.hlsl)
    quench::render::SurfaceId woodShade; // their shadows on the ground (shaders/bayshade.hlsl)
    quench::render::SurfaceId hillGrass; // the grass around the eye there (shaders/baygrass.hlsl)
    quench::render::SurfaceId yard;      // fixed structures and fittings
    quench::render::SurfaceId yardRig;   // Saltwind flags and mooring lines
    quench::render::SurfaceId port;      // quays, paving, sheds and cranes of the port (shaders/port.hlsl)
    quench::render::SurfaceId vehicle;   // cars, lorries and machines on them (shaders/vehicle.hlsl)
    quench::render::SurfaceId ships;     // lenses, windows and glares of the large ships (shaders/ships.hlsl)
    quench::render::SurfaceId plumage;   // the grey mantle of each gull
    // The keyboard and the gamepad are the scene's this frame, not the windows' (Tab or the D-pad hand them to the
    // windows): sections read their actions only then.
    bool sceneInput = true;
    bool covered = false; // a loading screen lies over the game: keys and buttons are not for it
    bool panelsVisible = false;
    // A play menu requests a change for the next update, after the click that opened it.
    std::string playSection;
    std::shared_ptr<class CruiserMenu> cruiserMenu;
    bool detailHud = false;
    int strategyWidth = 1200; // metres, including the outer islands in scale tests
    bool clusterLod = false, clusterStream = false, clusterPages = false;
};

// One section of the demo. Sections are made at the start (cheap: the camera and the settings) and initialized when
// first shown; they stay loaded until the app ends or the section is reset (Reset section: shutdown, then a new
// object of the same kind). A section's panel shows controls(), stats() and the renderer's frame and fallbacks, in
// that order; about() is the caption under the scene (in the compact layout, the top of the controls sheet).
class Section {
public:
    virtual ~Section() = default;
    virtual std::string_view id() const = 0;    // for --section and the scenario command `section`
    virtual std::string_view title() const = 0; // menu entry and panel title
    virtual std::string_view about() const = 0; // what to look at

    virtual quench::Result<void> init(Context& c) = 0;
    // Becomes the current section (passes are added here and removed in leave).
    virtual void enter(Context& c) { (void)c; }
    virtual void leave(Context& c) { (void)c; }
    virtual void fixedStep(Context& c, double dt) {
        (void)c;
        (void)dt;
    }
    virtual void update(Context& c, double frameDt) {
        (void)c;
        (void)frameDt;
    }
    // Before the frame is rendered: uploads for the section's own passes (a copy pass in the frame's commands).
    virtual void prepare(Context& c, quench::gpu::CommandBuffer& commands) {
        (void)c;
        (void)commands;
    }
    // The section's controls and its numbers in its panel.
    virtual void controls(Context& c) = 0;
    virtual void stats(Context& c) { (void)c; }
    // A playable section can keep its own touch controls when the gallery is hidden.
    virtual void playControls(Context&) {}
    virtual bool controlTouch(const quench::app::App&) const { return false; }
    // Drawn over the scene while the windows are shown (labels at world points, fingers): ImGui's foreground list.
    virtual void overlay(Context& c) { (void)c; }
    // A click or tap on the scene (not on a window) without a drag, in window points.
    virtual void click(Context& c, glm::vec2 point) {
        (void)c;
        (void)point;
    }
    virtual quench::render::Scene& scene() = 0;
    // The display output the renderer maps to (the frame's, or the section's variant of it).
    virtual quench::gpu::DisplayOutput output(const quench::gpu::DisplayOutput& display) const { return display; }
    virtual bool usesArrowKeys() const { return false; }
    // false: fingers and sticks are the section's own (the input section's virtual stick and player), the camera
    // only zooms.
    virtual bool freeCamera() const { return true; }
    virtual bool ownsCameraControls() const { return false; }
    // The pointer is on the section's own interface (drawn in overlay): the camera does not take that press or drag.
    virtual bool pointerOnInterface() const { return false; }
    // The width of the section's panel in the wide layout, in em (a chat pane wants more than sliders do).
    virtual float panelWidth() const { return 18.0f; }
    // Optical distance multiplier. Leave the shared LOD and motion range alone.
    virtual float focusScale() const { return 1.f; }
    // At a helm the sticks, triggers and navigation buttons belong to the vehicle and its own menus.
    // Tab can still explicitly give focus to the developer windows.
    virtual bool ownsGamepad() const { return false; }
    // Reserve the vertical D-pad for equipment on boats with a horn.
    virtual bool usesVerticalPad() const { return false; }
    virtual bool usesGKey() const { return false; }
    // Scenario values and `set NAME VALUE` commands of the section; false: unknown name or bad value.
    virtual std::optional<double> value(std::string_view name) const {
        (void)name;
        return std::nullopt;
    }
    virtual bool set(Context& c, std::string_view name, std::string_view value) {
        (void)c;
        (void)name;
        (void)value;
        return false;
    }
    // Appended to the perf line of a benchmark region (`key=value` pairs, docs/performance.md); empty: nothing.
    virtual std::string perfDetails() const { return {}; }
    // World-space probe centre and optional rigid frame for a moving
    // vehicle. Neither has to follow a free look or a chase camera.
    virtual glm::vec3 probeCenter() const { return camera.target; }
    virtual std::optional<glm::mat4> indirectFrame() const { return std::nullopt; }
    // Named window points for the scenario pointer commands (`click @NAME`), e.g. a projected world point.
    virtual std::optional<glm::vec2> point(const Context& c, std::string_view name) const {
        (void)c;
        (void)name;
        return std::nullopt;
    }
    // Releases what init made and puts back what the section changed outside itself (bus volumes, ...).
    virtual void shutdown(Context& c) { (void)c; }

    OrbitCamera camera;
    quench::render::RenderSettings settings;
    // Seconds the section has been shown since it was made: its animations and surface shaders run on it, so that a
    // picture does not depend on when the section was first shown (a scripted check in a batch of them).
    double sectionTime = 0.0;
    static constexpr double longestFrame = .1; // s of it that one frame adds at most, as much as the physics takes
    // Set when the section moved the camera by a jump: the next frame is a camera cut (render::View::cut).
    bool cameraCut = false;
};

using SectionFactory = std::unique_ptr<Section> (*)();
std::unique_ptr<Section> makeWaterSection();
std::unique_ptr<Section> makeSpitSection();
std::unique_ptr<Section> makeStrategySection();
std::unique_ptr<Section> makeIslesSection();

// ---- helpers shared by the sections (Common.cpp)

quench::Result<quench::render::MeshId> addMesh(quench::render::Scene& scene, const quench::render::MeshData& mesh);
glm::mat4 placed(const glm::vec3& position, const glm::vec3& scale = glm::vec3(1.0f), float yaw = 0.0f);
// A ground of the checker surface; falls back to a plain material without the custom surface.
quench::render::MaterialId addCheckerMaterial(Context& c, quench::render::Scene& scene, const glm::vec3& a,
                                              const glm::vec3& b, float cell, float roughness = 0.85f);
// The daylight palette (render::daylightFor) for a sun at the given angles: the scene's environment and the sun light.
// `exposure` scales the palette's exposure. Returns the environment that was set.
quench::render::Environment setDaylight(quench::render::Scene& scene, quench::render::LightId sun,
                                        float elevationDegrees, float azimuthDegrees, float exposure = 1.0f);
// Where a ray through a window point meets the ground plane y = 0; nullopt when it points at or above the horizon.
std::optional<glm::vec3> groundPoint(const Context& c, const OrbitCamera& camera, glm::vec2 point);
glm::vec2 windowSize(const Context& c); // points
// An input action, made on the first call and found by its name afterwards (a section made again after a reset).
quench::app::ActionId action(quench::app::Input& input, std::string name,
                             std::initializer_list<quench::app::Binding> bindings);
// The renderer's frame and its fallbacks with their reasons, in a collapsing header.
void effectsPanel(Context& c, const quench::render::RenderSettings& settings, const quench::render::Scene& scene);
// Why ray tracing is not available (gpu::Caps::rayTracing false), one sentence.
const char* rayTracingWhyNot(const quench::gpu::Caps& caps);
// Width for a slider or combo of the panels.
float itemWidth();
// Parses a `set` value: 0 / 1, on / off, true / false; numbers.
std::optional<bool> parseBool(std::string_view value);
std::optional<float> parseFloat(std::string_view value);
const char* antiAliasingName(quench::render::AntiAliasing mode);
const char* upscalingName(quench::render::Upscaling mode); // "bilinear", "MetalFX temporal", ...
// Small deterministic random numbers (the same sequence on every platform). At most one draw per call's arguments:
// the order in which they are evaluated is unspecified, and Clang and MSVC differ.
struct Random {
    std::uint32_t state = 0x9e3779b9u;
    std::uint32_t next();
    float uniform(float lo = 0.0f, float hi = 1.0f);
};

} // namespace demo
