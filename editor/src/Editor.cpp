#include "Folder.h"
#include "Pictures.h"
#include "Stage.h"

#include <quench/app/Input.h>
#include <quench/app/Scenario.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <mutex>

// The map editor of the great bay: camera, tools, windows and files. What a brush does to the map is in IslandMap,
// how the bay looks is in Stage.
namespace editor {
using namespace quench;
namespace disk = std::filesystem;
namespace departure = demo::departure;

namespace {
enum class Tool { Raise, Smooth, Mountain, Plain, Strip, Depth, Rain, Cover, Flowers, Forest, Clear, Place, Select, Count };
constexpr int kTools = int(Tool::Count);
struct ToolInfo {
    const char *id, *name, *hint, *group;
    int key;
    const char* letter;
};
constexpr std::array<ToolInfo, kTools> kInfo{{
    {"raise", "Raise / lower", "Hold the button to raise the ground until it rests, or an islet out of the sea. With Option held it goes down. Water depth digs deeper.", "Ground", SDL_SCANCODE_1, "1"},
    {"smooth", "Smooth", "Takes edges, steps and lumps off the ground and the sea bed.", nullptr, SDL_SCANCODE_2, "2"},
    {"mountain", "Mountain", "Pulls up a mountain with ridges and valleys, in the sea an island. Draw along to get a range. With Option held it sinks.", nullptr, SDL_SCANCODE_3, "3"},
    {"plain", "Plain", "Levels the ground to the height where you press. High cuts get banks past the ring. Option-click takes a height without changing anything.", nullptr, SDL_SCANCODE_4, "4"},
    {"strip", "Road or runway bed", "Press at one end and let go at the other. The strip runs evenly from height to height.", nullptr, SDL_SCANCODE_5, "5"},
    {"rain", "Rain wear", "Rain carves gullies between the ridges and lays the soil down at the foot. Makes a new slope look old.", nullptr, SDL_SCANCODE_6, "6"},
    {"depth", "Water depth", "Digs or fills to the depth that you set. The ring is the width of the water, and land beside it falls to the new shore. Option-click takes the depth under the cursor.", "Sea", SDL_SCANCODE_7, "7"},
    {"cover", "Grass, sand, rock", "Paints what lies on the ground.", "Plants and cover", SDL_SCANCODE_8, "8"},
    {"flowers", "Flowers", "Sows daisies and dune meadow, or keeps a place bare.", nullptr, SDL_SCANCODE_9, "9"},
    {"forest", "Forest", "Paints woods, palms, bushes and stones. They keep their distance by themselves.", nullptr, SDL_SCANCODE_0, "0"},
    {"clear", "Clear plants", "Takes plants away.", nullptr, SDL_SCANCODE_X, "X"},
    {"place", "Place one", "Each click sets one plant or stone.", "Single plants", SDL_SCANCODE_P, "P"},
    {"select", "Select and move", "Click a plant, then drag it. Shift-click adds more, Backspace deletes.", nullptr, SDL_SCANCODE_V, "V"},
}};
static_assert(int(Tool::Rain) == 6 && int(Tool::Depth) == 5);
// The list above follows the panel. This is the way from a tool to its row.
constexpr std::array<int, kTools> kRow{0, 1, 2, 3, 4, 6, 5, 7, 8, 9, 10, 11, 12};
constexpr std::array<Tool, kTools> kByRow{Tool::Raise, Tool::Smooth, Tool::Mountain, Tool::Plain, Tool::Strip, Tool::Rain, Tool::Depth,
                                          Tool::Cover, Tool::Flowers, Tool::Forest, Tool::Clear, Tool::Place, Tool::Select};
const ToolInfo& infoOf(Tool t) { return kInfo[std::size_t(kRow[std::size_t(t)])]; }

struct Brush {
    float radius, strength, shoulder; // strength: metres a second for Raise and Mountain, else 0..1
};

double now() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}
std::optional<float> number(std::string_view text) {
    // std::from_chars for floats needs a newer macOS than the game does.
    const std::string copy(text);
    char* end = nullptr;
    const float v = std::strtof(copy.c_str(), &end);
    return !copy.empty() && end == copy.c_str() + copy.size() ? std::optional(v) : std::nullopt;
}
std::string readable(std::string name) { // "white-cedar-2": White cedar 2
    std::ranges::replace(name, '-', ' ');
    if (!name.empty()) name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
    return name;
}
// What a plant is like, for the list.
const char* lookOf(const Flora::Model& m) {
    static constexpr std::pair<const char*, const char*> looks[]{
        {"canopy-tree", "broad, dense crown"}, {"mahogany", "tall, round crown"}, {"gumbo-limbo", "red bark, flat crown"}, {"white-cedar", "slim"},
        {"kapok", "giant with a bare trunk"}, {"trumpet-tree", "thin, open crown"}, {"sierra-palm", "slim palm of the summits"}, {"tree-fern", "fronds on a short stem"},
        {"thorn-acacia-1", "flat umbrella"}, {"thorn-acacia", "low, thorny"}, {"tan-tan", "bush, wider than high"}, {"sea-grape-1", "low hedge at the beach"},
        {"sea-grape", "low tree at the beach"}, {"croton", "low bush"}, {"black-sage", "low bush"}, {"century-plant-2", "agave in flower"}, {"century-plant", "agave"},
        {"pipe-cactus", "columns"}, {"snag", "dead, without leaves"}, {"coconut-palm-9", "leans far over"}, {"coconut-palm", "at the beach"}, {"fan-palm", "round crown on a stem"},
        {"mangrove", "at the edge of still water"}, {"rock-boulder", "round stone"}, {"rock-slab", "flat rock"}, {"rock-outcrop", "crag"}, {"rock-stack", "stands only in the sea"}};
    for (const auto& [name, look] : looks)
        if (m.name.starts_with(name)) return look;
    return "";
}
} // namespace

struct Options {
    std::string map, import, name, maps; // a map to open, or a survey to make one of
};

class EditorGame final : public app::Game {
public:
    explicit EditorGame(Options options)
        : m_options(std::move(options)), m_folder(m_options.maps.empty() ? disk::path(EDITOR_PROJECT_DIR) / "maps" : disk::path(m_options.maps)) {}

    Result<void> init(app::App& app) override {
        m_app = &app;
        style();
        m_stage.emplace(app);
        if (auto r = m_stage->init(); !r) return r;
        if (!m_options.import.empty()) {
            const std::string name = m_options.name.empty() ? disk::path(m_options.import).stem().string() : m_options.name;
            return make(name, m_options.import);
        }
        if (!m_options.map.empty()) return open(m_options.map);
        const auto last = app.scripted() ? std::nullopt : readLast();
        auto found = m_folder.openAny(last.value_or(""));
        if (found) return start(std::move(*found));
        if (auto r = make(m_folder.freeName("great-bay"), gameMap()); !r) return r;
        if (!found.error().empty()) fail(found.error() + std::format(" This is a new map, \"{}\", made from the one that the game has.", m_name), "A map could not be read");
        return {};
    }

    void shutdown(app::App&) override {
        waitForJob();
        if (m_map && m_map->dirty() && !m_app->scripted()) keepOnQuitting();
        m_picture = {};
        m_overview = {};
        m_stage.reset();
    }

    void update(app::App& app, double frameDt) override {
        const float dt = float(std::min(frameDt, .1));
        const auto& in = app.input();
        ImGuiIO& io = ImGui::GetIO();
        const bool typing = io.WantTextInput || m_dialog != Dialog::None;
        const bool overUi = io.WantCaptureMouse || m_dialog != Dialog::None;
        if (!typing) keys(in);
        fly(in, dt, typing, overUi);
        m_ray = rayAt(in.mousePosition());
        m_hit = overUi && !m_map->stroking() ? std::nullopt : hitOf(m_eye.at, m_ray);
        m_refusal = nullptr;
        if (m_dialog == Dialog::None) work(in, dt, overUi);
        lookFor(overUi);
        publish(dt);
        m_stage->update(m_eye, dt);
        files(dt);
    }

    void render(app::App&, app::Frame& frame) override { m_stage->render(frame, m_eye); }

    void ui(app::App& app) override {
        overlay();
        menuBar();
        toolPanel();
        propertyPanel();
        statusBar(app);
        if (m_showOverview && m_panels) overviewWindow();
        dialogs();
        if (m_noteTime > 0) {
            m_noteTime -= ImGui::GetIO().DeltaTime;
            const ImVec2 size = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos({size.x * .5f, size.y - 60}, ImGuiCond_Always, {.5f, 1});
            ImGui::Begin("##note", nullptr, kBare);
            ImGui::TextUnformatted(m_note.c_str());
            ImGui::End();
        }
    }

    std::optional<double> scenarioValue(std::string_view name) const override {
        if (name == "settled") return m_stage->settled() && m_pending.empty() ? 1 : 0;
        if (name == "renewing") return m_stage->renewing();
        if (name == "plants") return double(m_map->plants());
        if (name == "models") return m_stage->models();
        if (name == "dirty") return m_map->dirty();
        if (name == "can_undo") return m_map->canUndo();
        if (name == "selected") return double(m_selected.size());
        if (name == "selected_x" || name == "selected_z" || name == "selected_tall" || name == "selected_wide") {
            if (m_selected.empty()) return std::nullopt;
            const auto p = m_map->plant(m_selected.front().record);
            return name == "selected_x" ? p.at.x : name == "selected_z" ? p.at.y : name == "selected_tall" ? p.tall : p.wide;
        }
        if (name == "eye_up") return m_eye.at.y - surface({m_eye.at.x, m_eye.at.z}, true);
        if (name == "pictures") return bool(m_picture);
        if (name == "guard") return m_hit ? double(guardOf({m_hit->x, m_hit->z}, m_brushes[std::size_t(m_tool)].radius)) : 0.;
        if (name == "panel_end") return m_panelEnd;
        if (name == "overview_top") return m_overviewPlace.y;
        if (name == "overview_right") return m_overviewPlace.x;
        if (name == "publish_ms") return m_publishMs;
        if (name == "publish_worst_ms") return m_publishWorst;
        if (name == "dab_ms") return m_dabMs;
        if (name == "dab_worst_ms") return m_dabWorst;
        if (name == "saving") return m_job ? 1 : 0;
        if (name == "fps") return m_app->stats().fps;
        if (name == "pixels") return double(m_app->pixelWidth()) / double(std::max(1, m_app->windowWidth()));
        if (name == "dialog") return int(m_dialog);
        if (name == "tool") return kRow[std::size_t(m_tool)];
        if (name == "hit_x") return m_hit ? std::optional<double>(m_hit->x) : std::nullopt;
        if (name == "hit_z") return m_hit ? std::optional<double>(m_hit->z) : std::nullopt;
        for (const std::string_view key : {"height:", "trees:", "sand:", "flowers:", "count:", "low:", "stones:", "waves:"})
            if (name.starts_with(key))
                if (const auto p = place(name.substr(key.size()))) {
                    const auto& s = m_map->working();
                    if (key == "height:") return m_map->height(*p);
                    if (key == "waves:") return m_stage->wavesAt(*p);
                    if (key == "trees:") return s.plantsAt(*p).x;
                    if (key == "sand:") return s.plantsAt(*p).w;
                    if (key == "flowers:") return s.sownAt(*p).x;
                    const auto near = m_map->within(*p, 60);
                    if (key == "stones:") return double(std::ranges::count_if(near, [&](const Held& h) { return m_map->models()[h.record.model].rock(); }));
                    if (key == "low:") // the plants under the crowns
                        return double(std::ranges::count_if(near, [&](const Held& h) {
                            const auto& m = m_map->models()[h.record.model];
                            return !m.rock() && m.height * m_map->plant(h.record).tall < 5;
                        }));
                    return double(near.size());
                }
        return std::nullopt;
    }

    std::optional<glm::vec2> scenarioPoint(std::string_view name) const override {
        if (name.starts_with("at:"))
            if (const auto p = place(name.substr(3)))
                return screenOf({p->x, m_stage->level() + std::max(m_map->height(*p), m_stage->sea ? 0.f : -1e9f), p->y});
        if (name.starts_with("tool:"))
            for (int k = 0; k < kTools; ++k)
                if (name.substr(5) == kInfo[std::size_t(k)].id) return m_toolPlaces[std::size_t(k)];
        // A button by its label, with _ for the spaces.
        if (name.starts_with("button:"))
            for (const auto& [label, at] : m_buttons)
                if (label == name.substr(7)) return at;
        // The middle of the plant nearest to a place, or its crown.
        if (name.starts_with("plant:") || name.starts_with("crown:"))
            if (const auto p = place(name.substr(6))) {
                std::optional<Held> best;
                for (const auto& h : m_map->within(*p, 60))
                    if (!best || glm::distance(m_map->plant(h.record).at, *p) < glm::distance(m_map->plant(best->record).at, *p)) best = h;
                if (best) return screenOf(middle(*best, name.starts_with("crown:") ? .72f : .5f));
            }
        return std::nullopt;
    }

    app::ScenarioExec scenarioCommand(app::App& app, const app::ScenarioCommand& c) override {
        using enum app::ScenarioExec;
        std::vector<float> n;
        for (const auto& a : c.args)
            if (const auto v = number(a)) n.push_back(*v);
        if (c.op == "eye" && n.size() == 5) {
            m_eye.at = {n[0], n[1], n[2]};
            m_eye.yaw = glm::radians(n[3]);
            m_eye.pitch = glm::radians(n[4]);
            return Done;
        }
        if (c.op == "tool" && c.args.size() == 1) {
            for (int k = 0; k < kTools; ++k)
                if (c.args[0] == kInfo[std::size_t(k)].id) {
                    choose(kByRow[std::size_t(k)]);
                    return Done;
                }
            return Failed;
        }
        if (c.op == "brush" && n.size() >= 2) {
            auto& b = brush();
            b.radius = n[0];
            b.strength = n[1];
            if (n.size() > 2) b.shoulder = n[2];
            return Done;
        }
        // The left button held over several commands. The engine's click lets go at once.
        if (c.op == "press" || c.op == "release") {
            (c.op == "press" ? m_script.pressed : m_script.released) = true;
            m_script.down = c.op == "press";
            return Done;
        }
        if (c.op == "set" && c.args.size() == 2 && n.size() == 1) {
            const std::string_view what = c.args[0];
            const float v = n[0];
            if (what == "depth") m_depth = v;
            else if (what == "keep_shore") m_keepShore = v != 0;
            else if (what == "uneven") m_uneven = v;
            else if (what == "steepness") m_steepness = v;
            else if (what == "cliffs") m_cliffs = v != 0;
            else if (what == "grows") m_map->grows = v != 0;
            else if (what == "cover") m_cover = int(v);
            else if (what == "green") m_green = v;
            else if (what == "flowers") m_flowers = int(v);
            else if (what == "mix") m_mix = std::clamp(int(v), 0, int(mixes().size()) - 1);
            else if (what == "density") m_density = v;
            else if (what == "width") m_stripWidth = v;
            else if (what == "bank") m_stripBank = v;
            else if (what == "model") m_model = std::clamp(int(v), 0, int(m_map->models().size()) - 1);
            else if (what == "sea") m_stage->sea = v != 0;
            else if (what == "plants") m_stage->plants = v != 0;
            else if (what == "hour") m_stage->hour = v;
            else if (what == "waves") m_stage->waves = std::clamp(int(v), 0, int(departure::kSeas.size()) - 1);
            else if (what == "ui") m_panels = v != 0;
            else if (what == "overview") m_showOverview = v != 0;
            else if (what == "guard") m_map->guarded = v != 0;
            else return Failed;
            return Done;
        }
        if (c.op == "undo") return undo(false), Done;
        if (c.op == "redo") return undo(true), Done;
        if (c.op == "delete_selected") return erase(), Done;
        if (c.op == "duplicate_selected") return duplicate(), Done;
        if (c.op == "save") return save(c.args.empty() ? m_name : c.args[0]) ? Done : Failed;
        if (c.op == "autosave") return autosave(), Done;
        if (c.op == "model" && c.args.size() == 1) return (m_model = std::max(0, m_map->modelOf(c.args[0]))), Done;
        if (c.op == "send") return send() ? Done : Failed;
        if (c.op == "open" && c.args.size() == 1) return open(c.args[0]) ? Done : Failed;
        if (c.op == "dialog" && n.size() == 1) return show(Dialog(int(n[0]))), Done;
        return Unknown;
    }

private:
    static constexpr ImGuiWindowFlags kBare = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                              ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;
    enum class Dialog { None, New, Open, SaveAs, Send, Restore, Unsaved, Failed };

    // --------------------------------------------------------------------------------------------- camera

    glm::vec2 windowSize() const { return {float(m_app->windowWidth()), float(std::max(1, m_app->windowHeight()))}; }

    glm::vec3 rayAt(glm::vec2 p) const {
        const glm::vec2 size = windowSize(), q = 2.f * p / size - 1.f;
        const glm::vec3 ahead = m_eye.ahead(), right = glm::normalize(glm::cross(ahead, glm::vec3(0, 1, 0))), up = glm::cross(right, ahead);
        const float t = std::tan(.5f * m_eye.fovY);
        return glm::normalize(ahead + right * (q.x * t * size.x / size.y) - up * (q.y * t));
    }

    std::optional<glm::vec2> screenOf(glm::vec3 p) const {
        const glm::vec4 v = m_eye.view() * glm::vec4(p, 1);
        if (v.z > -.3f) return std::nullopt;
        const glm::vec2 size = windowSize();
        const float t = std::tan(.5f * m_eye.fovY);
        return glm::vec2(.5f + .5f * v.x / -v.z / (t * size.x / size.y), .5f - .5f * v.y / -v.z / t) * size;
    }

    float surface(glm::vec2 p, bool sea) const {
        const float h = m_map->height(p);
        return m_stage->level() + (sea ? std::max(h, 0.f) : h);
    }

    // Where a ray meets the ground, or the water while it is shown: the brush works on the bed below that place.
    std::optional<glm::vec3> hitOf(glm::vec3 eye, glm::vec3 ray) const {
        const bool sea = m_stage->sea && eye.y > m_stage->level();
        const glm::vec2 low = m_map->origin(), high = low + m_map->side();
        float from = 0;
        for (float d = 0; d < 16000;) {
            const glm::vec3 p = eye + d * ray;
            const bool inside = p.x > low.x && p.z > low.y && p.x < high.x && p.z < high.y;
            const float over = p.y - (inside ? surface({p.x, p.z}, sea) : m_stage->level());
            if (over < 0) {
                float a = from, b = d;
                for (int k = 0; k < 14; ++k) {
                    const float m = .5f * (a + b);
                    const glm::vec3 q = eye + m * ray;
                    (q.y < surface({q.x, q.z}, sea) ? b : a) = m;
                }
                const glm::vec3 q = eye + b * ray;
                if (q.x <= low.x || q.z <= low.y || q.x >= high.x || q.z >= high.y) return std::nullopt;
                return q;
            }
            if (ray.y >= 0 && p.y > 1100) return std::nullopt;
            from = d;
            d += std::max(.6f, std::min(.45f * over, 60.f) + .002f * d);
        }
        return std::nullopt;
    }

    void fly(const app::Input& in, float dt, bool typing, bool overUi) {
        const float floor = m_stage->level() + m_map->height({m_eye.at.x, m_eye.at.z});
        const float up = std::max(m_eye.at.y - std::max(floor, m_stage->level()), 2.f);
        const bool command = in.keyDown(SDL_SCANCODE_LGUI) || in.keyDown(SDL_SCANCODE_RGUI) || in.keyDown(SDL_SCANCODE_LCTRL);
        glm::vec3 way(0);
        if (!typing && !command) {
            const auto axis = [&](int plus, int minus) { return float(in.keyDown(plus)) - float(in.keyDown(minus)); };
            const glm::vec3 ahead = m_eye.ahead(), right = glm::normalize(glm::cross(ahead, glm::vec3(0, 1, 0)));
            way = ahead * axis(SDL_SCANCODE_W, SDL_SCANCODE_S) + right * axis(SDL_SCANCODE_D, SDL_SCANCODE_A) +
                  glm::vec3(0, 1, 0) * axis(SDL_SCANCODE_E, SDL_SCANCODE_Q);
            m_eye.yaw += 1.2f * dt * axis(SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT);
            m_eye.pitch += .9f * dt * axis(SDL_SCANCODE_UP, SDL_SCANCODE_DOWN);
        }
        const bool fast = in.keyDown(SDL_SCANCODE_LSHIFT) || in.keyDown(SDL_SCANCODE_RSHIFT);
        const glm::vec3 wanted = way * std::clamp(12.f + .9f * up, 12.f, 900.f) * (fast ? 4.f : 1.f);
        m_speed += (1.f - std::exp(-9.f * dt)) * (wanted - m_speed);
        m_eye.at += dt * m_speed;

        // The right button looks around, the middle one or Space takes hold of the ground.
        const bool space = !typing && in.keyDown(SDL_SCANCODE_SPACE);
        if (!overUi && in.mousePressed(app::MouseButton::Right)) m_looking = true;
        if (!in.mouseDown(app::MouseButton::Right)) m_looking = false;
        if (m_looking) {
            m_eye.yaw += .0042f * in.mouseDelta().x;
            m_eye.pitch -= .0042f * in.mouseDelta().y;
        }
        const bool grab = in.mouseDown(app::MouseButton::Middle) || (space && in.mouseDown(app::MouseButton::Left));
        if (grab && !m_grab && !overUi) {
            const auto hit = hitOf(m_eye.at, rayAt(in.mousePosition()));
            if (hit) m_grab = *hit;
        }
        if (!grab) m_grab.reset();
        if (m_grab) {
            const glm::vec3 ray = rayAt(in.mousePosition());
            if (ray.y < -.02f) {
                const glm::vec3 at = m_eye.at + ray * ((m_grab->y - m_eye.at.y) / ray.y);
                const glm::vec2 step = glm::vec2(m_grab->x - at.x, m_grab->z - at.z);
                const float most = 6.f * up + 20.f;
                const float length = glm::length(step);
                const glm::vec2 go = length > most ? step * (most / length) : step;
                m_eye.at += glm::vec3(go.x, 0, go.y);
            }
        }
        if (const float wheel = in.wheel().y; wheel != 0 && !overUi) {
            const glm::vec3 ray = rayAt(in.mousePosition());
            const auto hit = hitOf(m_eye.at, ray);
            const float far = hit ? glm::distance(*hit, m_eye.at) : 3.f * up;
            m_eye.at += ray * (far * (1.f - std::pow(.88f, std::clamp(wheel, -6.f, 6.f))));
        }
        m_eye.pitch = std::clamp(m_eye.pitch, -1.55f, 1.2f);
        const glm::vec2 low = m_map->origin() - 1500.f, high = m_map->origin() + m_map->side() + 1500.f;
        m_eye.at.x = std::clamp(m_eye.at.x, low.x, high.x);
        m_eye.at.z = std::clamp(m_eye.at.z, low.y, high.y);
        const float bed = m_stage->level() + m_map->height({m_eye.at.x, m_eye.at.z});
        m_eye.at.y = std::clamp(m_eye.at.y, bed + 1.4f, 9000.f);
        if (m_stage->sea && std::abs(m_eye.at.y - m_stage->level()) < .4f) m_eye.at.y = m_stage->level() + .4f;
    }

    // --------------------------------------------------------------------------------------------- tools

    Brush& brush() { return m_brushes[std::size_t(m_tool)]; }
    static bool paints(Tool t) { return t != Tool::Strip && t != Tool::Place && t != Tool::Select; }

    void choose(Tool t) {
        endStroke();
        m_tool = t;
    }

    void keys(const app::Input& in) {
        const bool command = in.keyDown(SDL_SCANCODE_LGUI) || in.keyDown(SDL_SCANCODE_RGUI) || in.keyDown(SDL_SCANCODE_LCTRL);
        const bool shift = in.keyDown(SDL_SCANCODE_LSHIFT) || in.keyDown(SDL_SCANCODE_RSHIFT);
        if (command) {
            if (in.keyPressed(SDL_SCANCODE_Z)) undo(shift);
            if (in.keyPressed(SDL_SCANCODE_Y)) undo(true);
            if (in.keyPressed(SDL_SCANCODE_S)) shift ? show(Dialog::SaveAs) : (void)save(m_name);
            if (in.keyPressed(SDL_SCANCODE_O)) show(Dialog::Open);
            if (in.keyPressed(SDL_SCANCODE_N)) show(Dialog::New);
            if (in.keyPressed(SDL_SCANCODE_D)) duplicate();
            return;
        }
        for (int k = 0; k < kTools; ++k)
            if (in.keyPressed(kInfo[std::size_t(k)].key)) choose(kByRow[std::size_t(k)]);
        const float grow = in.keyDown(SDL_SCANCODE_RIGHTBRACKET) ? 1.f : in.keyDown(SDL_SCANCODE_LEFTBRACKET) ? -1.f : 0.f;
        if (grow != 0) {
            auto& b = brush();
            const float t = std::exp(grow * 1.3f * ImGui::GetIO().DeltaTime);
            if (shift) b.strength *= t;
            else b.radius = std::clamp(b.radius * t, 3.f, 900.f);
            if (paints(m_tool) && m_tool != Tool::Raise && m_tool != Tool::Mountain) b.strength = std::clamp(b.strength, .02f, 1.f);
        }
        if (in.keyPressed(SDL_SCANCODE_M)) m_showOverview = !m_showOverview;
        if (in.keyPressed(SDL_SCANCODE_TAB)) m_panels = !m_panels;
        if (in.keyPressed(SDL_SCANCODE_T)) m_stage->sea = !m_stage->sea;
        if (in.keyPressed(SDL_SCANCODE_BACKSPACE) || in.keyPressed(SDL_SCANCODE_DELETE)) erase();
        if (in.keyPressed(SDL_SCANCODE_ESCAPE)) m_selected.clear();
    }

    void work(const app::Input& in, float dt, bool overUi) {
        const bool option = in.keyDown(SDL_SCANCODE_LALT) || in.keyDown(SDL_SCANCODE_RALT);
        const bool shift = in.keyDown(SDL_SCANCODE_LSHIFT) || in.keyDown(SDL_SCANCODE_RSHIFT);
        // One frame late: only now ImGui knows whether the pointer was over a window when the button went down.
        const Button b = m_button;
        m_button = {in.mouseDown(app::MouseButton::Left) || m_script.down, in.mousePressed(app::MouseButton::Left) || m_script.pressed,
                    in.mouseReleased(app::MouseButton::Left) || m_script.released};
        m_script.pressed = m_script.released = false;
        const bool pressed = b.pressed && !overUi && !in.keyDown(SDL_SCANCODE_SPACE), down = b.down || b.pressed, released = b.released;
        std::erase_if(m_selected, [&](const Held& h) { return !m_map->holds(h); });
        if (m_tool == Tool::Select) return moveSelected(in, pressed, down && !released, shift);
        if (m_tool == Tool::Place) {
            if (pressed && m_hit) placeOne();
            return;
        }
        if (m_tool == Tool::Strip) {
            if (pressed && m_hit) m_stripFrom = *m_hit;
            if (released && m_stripFrom && m_hit) {
                const glm::vec2 a(m_stripFrom->x, m_stripFrom->z), b(m_hit->x, m_hit->z);
                if (glm::distance(a, b) > 5) {
                    m_map->begin("Road or runway bed");
                    m_map->grade(a, stripHeight(a), b, stripHeight(b), m_stripWidth, m_stripBank, m_stripClears, slope());
                    endStroke();
                }
            }
            if (!down) m_stripFrom.reset();
            return;
        }
        if (pressed && m_hit) {
            const glm::vec2 at(m_hit->x, m_hit->z);
            if (option && m_tool == Tool::Plain) {
                m_plainHeight = m_map->height(at);
                m_plainFixed = true;
                return;
            }
            if (option && m_tool == Tool::Depth) {
                m_depth = std::max(.3f, -m_map->height(at));
                return;
            }
            m_map->begin(infoOf(m_tool).name);
            if (m_tool == Tool::Plain && !m_plainFixed) m_plainHeight = m_map->height(at);
            m_fromLand = m_map->height(at) > 0;
            m_dabClock = 1; // at once
            m_lastDab.reset();
            m_planted = 0;
            m_refused = {};
            m_painting = true;
        }
        if (m_painting && (!down || released)) return endStroke();
        if (!m_painting) return;
        m_dabClock += dt;
        // Large brushes take longer. They keep at most a third of the time.
        if (!m_hit || m_dabClock < std::max(1. / 40., .003 * m_dabMs)) return;
        const float step = std::min(float(m_dabClock), .08f);
        m_dabClock = 0;
        const double start = now();
        // While the pointer rests the brush stays on its place, although the ground under the pointer moves.
        const bool rests = m_lastDab && glm::distance(in.mousePosition(), m_lastMouse) < 1.5f && glm::distance(m_eye.at, m_lastEye) < .01f;
        // A quick stroke lays several dabs on its way, so that it has no gaps.
        const glm::vec2 to = rests ? *m_lastDab : glm::vec2(m_hit->x, m_hit->z), from = m_lastDab.value_or(to);
        if (!rests) m_lastMouse = in.mousePosition(), m_lastEye = m_eye.at;
        const int count = std::clamp(int(std::ceil(glm::distance(from, to) / (.4f * brush().radius))), 1, m_dabMs > 12 ? 3 : 8);
        for (int k = 1; k <= count; ++k) dab(glm::mix(from, to, float(k) / float(count)), step * (count > 1 ? .5f : 1.f), option);
        m_lastDab = to;
        m_dabMs = now() - start;
        m_dabWorst = std::max(m_dabWorst, m_dabMs);
    }

    float slope() const { return std::tan(glm::radians(m_steepness)); }
    static float fastest(const Brush& b) { return std::max(2.f, .25f * b.radius); } // m/s that a mountain bears

    void dab(glm::vec2 at, float step, bool option) {
        const Brush& b = brush();
        const Dab d{at, b.radius, b.shoulder};
        const float share = 1.f - std::pow(1.f - .96f * std::min(b.strength, 1.f), 7.f * step); // of the way in this step
        ++m_seed;
        switch (m_tool) {
        // Lowering land makes a shallow bay and no pit. Water depth is there for deeper water.
        case Tool::Raise: return m_map->raise(d, (option ? -1.f : 1.f) * b.strength * step, m_cliffs, m_fromLand ? -4.f : -1e9f);
        case Tool::Smooth: return m_map->smooth(d, std::min(1.f, 2.2f * share));
        case Tool::Mountain: return m_map->mountain(d, (option ? -1.f : 1.f) * std::min(b.strength, fastest(b)) * step, m_ridges);
        case Tool::Plain: return m_map->level(d, m_plainHeight, share, slope());
        case Tool::Depth: return m_map->depth(d, m_depth, share, m_keepShore, m_uneven, slope());
        case Tool::Rain: return m_map->weather(d, 1.4f * share, m_seed);
        case Tool::Cover: return m_map->paint(d, Cover(m_cover), share, m_green);
        case Tool::Flowers:
            if (m_flowers == 3) return m_map->paint(d, Cover::Bare, share, 0);
            return m_map->sow(d, m_flowers == 0 ? 1.f : m_flowers == 2 ? .6f : 0.f, m_flowers == 1 ? 1.f : m_flowers == 2 ? .7f : 0.f, share);
        case Tool::Forest: m_planted += m_map->plantMix(d, mixes()[std::size_t(m_mix)], m_density, m_size, m_seed, &m_refused); return;
        case Tool::Clear: m_map->clear(d, share, m_clearTrees, m_clearBushes, m_clearRocks, m_seed); return;
        default: return;
        }
    }

    // A road or a runway stays out of the reach of the waves.
    float stripHeight(glm::vec2 p) const { return std::max(m_map->height(p), 2.8f); }

    void endStroke() {
        if (std::exchange(m_painting, false) && m_tool == Tool::Forest && !m_planted)
            if (const std::string why = m_refused.reason(mixes()[std::size_t(m_mix)]); !why.empty()) note(why);
        m_dragging = false;
        if (!m_map || !m_map->stroking()) return;
        m_map->end();
        m_strokeEnded = true;
    }

    void undo(bool again) {
        endStroke();
        again ? m_map->redo() : m_map->undo();
        m_strokeEnded = true;
    }

    // The map's changes go to the renderer a few times a second.
    void publish(float dt) {
        m_sincePublish += dt;
        if (m_map->changed()) m_pending.add(m_map->takeChanged());
        if (m_pending.empty() && !m_strokeEnded) return;
        if (!m_strokeEnded && m_sincePublish < std::clamp(.004f * float(m_publishMs), .1f, .5f)) return;
        const double start = now();
        m_stage->refresh(m_map->shownSurvey(), m_map->shownFlora(), m_pending, m_strokeEnded);
        m_publishMs = now() - start;
        m_publishWorst = std::max(m_publishWorst, m_publishMs);
        m_pending = {};
        m_sincePublish = 0;
        m_overviewStale |= m_strokeEnded;
        m_strokeEnded = false;
    }

    // --------------------------------------------------------------------------------------------- single plants

    float footOf(const Flora::Model& m, glm::vec2 at) const { return m_stage->level() + (m.landmark() ? 0.f : m_map->ground(at)); }

    glm::vec3 middle(const Held& h, float share = .5f) const {
        const auto p = m_map->plant(h.record);
        const auto& m = m_map->models()[h.record.model];
        return {p.at.x, footOf(m, p.at) + share * m.height * p.tall, p.at.y};
    }

    std::optional<Held> under(glm::vec3 ray) const {
        const auto hit = hitOf(m_eye.at, ray);
        const float far = hit ? glm::distance(*hit, m_eye.at) + 60.f : 3000.f;
        return m_map->pick(m_eye.at, ray, m_stage->level(), std::min(far, 3000.f));
    }

    // The plant that a click would take.
    void lookFor(bool overUi) {
        const bool idle = m_tool == Tool::Select && m_dialog == Dialog::None && !overUi && !m_button.down && !m_looking && !m_grab;
        if (idle && m_hover && !m_map->holds(*m_hover)) m_hoverEye = glm::vec3(1e9f);
        if (!idle) {
            m_hover.reset();
            m_hoverEye = glm::vec3(1e9f);
        } else if (m_ray != m_hoverRay || m_eye.at != m_hoverEye) {
            m_hover = under(m_ray);
            m_hoverRay = m_ray, m_hoverEye = m_eye.at;
        }
    }

    // The pointer holds a crown, but what moves over the ground is the foot far below it.
    struct Drag {
        glm::vec2 offset{0}; // from the pointer to the foot on the screen
        glm::vec2 from{0}, last{0};
        float level = 0;
        bool onLevel = false; // over the plane of the foot, where the foot itself is out of sight
        struct One {
            glm::vec2 at;
            float broad;
        };
        std::vector<One> plants;
    };
    std::optional<glm::vec2> dragTo(const Drag& drag, glm::vec2 mouse) const {
        const glm::vec3 ray = rayAt(mouse + drag.offset);
        if (!drag.onLevel) {
            const auto hit = hitOf(m_eye.at, ray);
            return hit ? std::optional(glm::vec2(hit->x, hit->z)) : std::nullopt;
        }
        const float t = (drag.level - m_eye.at.y) / ray.y;
        if (std::abs(ray.y) < .01f || t < 0 || t > 3000) return std::nullopt;
        return glm::vec2(m_eye.at.x + t * ray.x, m_eye.at.z + t * ray.z);
    }
    void grasp(const Held& held, glm::vec2 mouse) {
        const auto p = m_map->plant(held.record);
        const glm::vec3 foot(p.at.x, footOf(m_map->models()[held.record.model], p.at), p.at.y);
        Drag drag{.from = p.at, .last = p.at, .level = foot.y};
        const auto s = screenOf(foot);
        if (s) drag.offset = *s - mouse;
        const auto hit = s ? hitOf(m_eye.at, rayAt(*s)) : std::nullopt;
        drag.onLevel = !hit || glm::distance(*hit, foot) > std::max(3.f, .06f * glm::distance(foot, m_eye.at));
        const auto from = dragTo(drag, mouse);
        if (!from) return;
        drag.from = drag.last = *from;
        for (const auto& h : m_selected) drag.plants.push_back({m_map->plant(h.record).at, m_map->broad(h.record)});
        m_drag = std::move(drag);
    }

    void moveSelected(const app::Input& in, bool pressed, bool down, bool shift) {
        if (pressed) {
            const auto found = under(m_ray);
            const auto known = found ? std::ranges::find(m_selected, *found) : m_selected.end();
            if (!found) {
                if (!shift) m_selected.clear();
            } else if (known != m_selected.end()) {
                if (shift) m_selected.erase(known);
            } else {
                if (!shift) m_selected.clear();
                m_selected.push_back(*found);
            }
            m_pressedAt = in.mousePosition();
            m_drag.reset();
            if (found && !m_selected.empty()) grasp(*found, m_pressedAt);
        }
        if (!down) {
            if (m_dragging) endStroke();
            m_drag.reset();
            return;
        }
        if (!m_drag || m_drag->plants.size() != m_selected.size()) return;
        if (!m_dragging) {
            if (glm::distance(m_pressedAt, in.mousePosition()) < 4) return;
            m_dragging = true;
            m_map->begin("Move");
        }
        const auto to = dragTo(*m_drag, in.mousePosition());
        if (!to) return;
        const bool moved = glm::distance(*to, m_drag->last) >= .2f;
        if (moved) m_drag->last = *to;
        for (std::size_t k = 0; k < m_selected.size(); ++k) {
            const auto& from = m_drag->plants[k];
            const glm::vec2 at = from.at + m_drag->last - m_drag->from;
            if (!inside(at)) continue;
            if (const char* why = misplaced(m_map->models()[m_selected[k].record.model], m_map->height(at))) {
                m_refusal = why; // it waits at the last good place
                continue;
            }
            if (!moved) continue;
            const auto p = m_map->plant(m_selected[k].record);
            m_selected[k] = m_map->change(m_selected[k], at, p.size, p.yaw, float(m_selected[k].record.shade) / 255.f, from.broad);
        }
    }

    bool inside(glm::vec2 p) const {
        const glm::vec2 q = p - m_map->origin();
        return q.x > 4 && q.y > 4 && q.x < m_map->side() - 4 && q.y < m_map->side() - 4;
    }

    void placeOne() {
        const auto& m = m_map->models()[std::size_t(m_model)];
        if (const char* why = misplaced(m, m_map->height({m_hit->x, m_hit->z}))) return note(why);
        const auto lot = [&](std::uint32_t salt) { return float((++m_seed * 2654435761u ^ salt * 40503u) >> 8 & 0xffff) / 65536.f; };
        const float size = m_placeSize * (m_placeVary ? .85f + .3f * lot(3) : 1.f);
        m_map->begin("Place " + readable(m.name));
        const auto held = m_map->add(m_model, {m_hit->x, m_hit->z}, std::min(size, 3.18f), m_placeVary ? 6.2831853f * lot(7) : 0.f, .2f + .4f * lot(11));
        endStroke();
        m_selected = {held};
    }

    void erase() {
        if (m_selected.empty() || m_dragging) return;
        m_map->begin(m_selected.size() == 1 ? "Delete a plant" : "Delete plants");
        for (const auto& h : m_selected) m_map->remove(h);
        endStroke();
        m_selected.clear();
    }

    void duplicate() {
        if (m_selected.empty() || m_dragging) return;
        const auto besides = [&](const Held& h) {
            const auto p = m_map->plant(h.record);
            const float r = std::max(2.f, 1.4f * m_map->models()[h.record.model].reach * p.size);
            return p.at + glm::vec2(r, .3f * r);
        };
        for (const auto& h : m_selected)
            if (const char* why = misplaced(m_map->models()[h.record.model], m_map->height(besides(h)))) return note(why);
        m_map->begin("Duplicate");
        for (auto& h : m_selected) {
            const auto p = m_map->plant(h.record);
            h = m_map->add(h.record.model, besides(h), p.size, p.yaw, float(h.record.shade) / 255.f, m_map->broad(h.record));
        }
        endStroke();
    }

    // A slider over the selected plants: one step of undo from the first change to the release.
    template <class F> void adjust(const char* label, float value, float low, float high, const char* format, F&& change) {
        float v = value;
        ImGui::SetNextItemWidth(-90);
        const bool moved = ImGui::SliderFloat(label, &v, low, high, format, ImGuiSliderFlags_AlwaysClamp);
        if (moved && v != value) {
            if (!m_map->stroking()) m_map->begin(label);
            for (auto& h : m_selected) h = change(h, value, v);
        }
        if (ImGui::IsItemDeactivated()) endStroke();
    }

    // --------------------------------------------------------------------------------------------- files

    static std::string gameMap() { return (disk::path(EDITOR_PROJECT_DIR) / "assets_src/strand/great-bay.survey").string(); }
    static std::optional<std::string> readLast() {
        const auto file = fs::readUserText("last-map.txt");
        return file ? std::optional(*file) : std::nullopt;
    }

    void note(std::string text) {
        log::info("editor", "{}", text);
        m_note = std::move(text);
        m_noteTime = std::max(5.f, .09f * float(m_note.size()));
    }

    void waitForJob() {
        if (!m_job) return;
        m_app->jobs().wait(*m_job);
        jobDone();
    }
    void jobDone() {
        m_job.reset();
        if (!m_jobError) return;
        m_keepError = *std::exchange(m_jobError, nullptr);
        if (m_keepError.empty()) m_keptHere = true;
        else log::warning("editor", "autosave: {}", m_keepError);
    }

    // file: where it was read from, empty: from somewhere else than its own file.
    Result<void> take(std::unique_ptr<IslandMap> map, const std::string& name, const std::string& file) {
        waitForJob();
        m_selected.clear();
        m_drag.reset();
        m_hover.reset();
        m_painting = m_dragging = false;
        m_pending = {};
        if (!m_port) m_port = demo::bay::SiteGround::load();
        map->built = m_port;
        auto survey = map->shownSurvey();
        auto flora = map->shownFlora();
        if (auto r = m_stage->show(survey, flora, m_eye); !r) return r;
        m_map = std::move(map);
        m_name = name;
        m_file = file;
        m_keptHere = false;
        m_overviewStale = true;
        m_sinceSave = 0;
        if (!m_app->scripted()) (void)fs::writeUserText("last-map.txt", m_name);
        return {};
    }

    // A map of the folder. trouble: its file is damaged, and this is what could be read in its place.
    Result<void> start(Folder::Opened opened) {
        const std::string name = opened.name;
        if (auto r = take(std::move(opened.map), name, m_folder.path(name)); !r) return r;
        if (!opened.changed && m_folder.left(name)) show(Dialog::Restore);
        note("Opened " + name);
        if (opened.trouble.empty()) return {};
        if (m_dialog == Dialog::Restore) m_problem = opened.trouble; // below the question
        else fail(opened.trouble, "A map could not be read");
        return {};
    }

    // A name in the folder of maps, or a path.
    Result<void> open(const std::string& name) {
        const bool path = name.ends_with(".baymap");
        auto map = IslandMap::readFile(path ? name : m_folder.path(name));
        if (!map) return Error{map.error()};
        if (!path) return start({.map = std::move(*map), .name = name});
        const std::string title = disk::path(name).stem().string();
        if (auto r = take(std::move(*map), title, name); !r) return r;
        if (m_folder.holds(title, name) && m_folder.left(title)) show(Dialog::Restore);
        note("Opened " + title);
        return {};
    }

    // From the window: a damaged map leads to what was kept of it.
    Result<void> openKept(const std::string& name) {
        auto found = m_folder.open(name);
        if (!found) return Error{found.error()};
        return start(std::move(*found));
    }

    // From the generator's files. It never writes over a map.
    Result<void> make(const std::string& name, const std::string& surveyPath) {
        if (const auto wrong = Folder::complaint(name); !wrong.empty()) return Error{wrong};
        if (m_folder.has(name)) return Error{"There is a map with this name already"};
        const auto load = [](const std::string& path) -> Result<std::vector<std::uint8_t>> {
            std::error_code error;
            const auto size = disk::file_size(path, error);
            if (error) return Error{"Cannot open " + path};
            std::vector<std::uint8_t> bytes(size);
            std::FILE* file = std::fopen(path.c_str(), "rb");
            if (!file) return Error{"Cannot open " + path};
            const bool good = std::fread(bytes.data(), 1, size, file) == size;
            std::fclose(file);
            if (!good) return Error{"Cannot read " + path};
            return bytes;
        };
        const auto survey = load(surveyPath);
        if (!survey) return Error{survey.error()};
        const auto plants = load(disk::path(surveyPath).replace_extension(".plants").string());
        if (!plants) return Error{plants.error()};
        auto map = IslandMap::read(*survey, *plants);
        if (!map) return Error{map.error()};
        if (auto r = (*map)->writeFile(m_folder.path(name)); !r) return r;
        m_folder.shelve(name); // of an older map with this name
        if (auto r = take(std::move(*map), name, m_folder.path(name)); !r) return r;
        note("Made the map " + name);
        return {};
    }

    bool save(const std::string& name) {
        endStroke();
        if (const auto wrong = Folder::complaint(name); !wrong.empty()) return fail(wrong), false;
        if (m_folder.holds(name, m_file) && !m_map->dirty()) {
            note("Nothing has changed since the last save");
            return true;
        }
        if (m_folder.taken(name, m_file)) {
            show(Dialog::SaveAs);
            return false;
        }
        waitForJob();
        const auto saved = m_folder.save(*m_map, name);
        if (!saved) return fail(saved.error()), false;
        std::error_code error;
        if (m_keptHere) disk::remove(m_folder.kept(m_name), error); // the same work, not so new
        m_folder.shelve(name);
        m_name = name;
        m_file = m_folder.path(name);
        m_map->markSaved();
        m_sinceSave = 0;
        m_keptHere = false;
        m_keepError.clear();
        if (!m_app->scripted()) (void)fs::writeUserText("last-map.txt", m_name);
        note(saved->empty() ? "Saved " + name : std::format("Saved {}. {}", name, *saved));
        return true;
    }

    // The last chance for work that was not saved. The windows of the editor are gone by now.
    void keepOnQuitting() {
        for (;;) {
            const auto r = m_map->writeFile(m_folder.kept(m_name));
            if (r) return;
            log::warning("editor", "autosave: {}", r.error());
            if (SDL_GetWindowFlags(m_app->window()) & SDL_WINDOW_HIDDEN) return; // nobody is there to answer
            const std::string text = std::format("The changes to \"{}\" are not saved, and the editor cannot keep them.\n\n{}", m_name, r.error());
            const std::array buttons{SDL_MessageBoxButtonData{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Try again"}, SDL_MessageBoxButtonData{0, 0, "Quit without saving"}};
            const SDL_MessageBoxData box{.flags = SDL_MESSAGEBOX_ERROR, .window = m_app->window(), .title = "Saltbay Map Editor", .message = text.c_str(),
                                         .numbuttons = int(buttons.size()), .buttons = buttons.data(), .colorScheme = nullptr};
            int answer = 0;
            if (!SDL_ShowMessageBox(&box, &answer) || answer != 1) return;
        }
    }

    void files(float dt) {
        if (m_job && m_job->done()) jobDone();
        {
            const std::lock_guard lock(m_chosenMutex);
            if (!m_chosen.empty()) m_source = std::exchange(m_chosen, {});
        }
        if (!m_map->dirty() || m_app->scripted()) {
            m_sinceSave = 0;
            return;
        }
        m_sinceSave += dt;
        if (m_sinceSave > 120 && !m_job && !m_map->stroking()) autosave();
    }

    void autosave() {
        m_sinceSave = 0;
        waitForJob();
        // The job leaves its answer here, jobDone() reads it.
        m_jobError = std::make_shared<std::string>();
        m_job = m_app->jobs().run("autosave", [answer = m_jobError, path = m_folder.kept(m_name), survey = m_map->survey(), flora = m_map->flora()] {
            if (auto r = IslandMap::writeFile(path, *survey, *flora); !r) *answer = r.error();
        });
    }

    // Into the game's sources and beside its executable. What was there goes into a folder of its own first.
    Result<void> send() {
        endStroke();
        const disk::path sources = disk::path(EDITOR_PROJECT_DIR) / "assets_src/strand";
        const char* base = SDL_GetBasePath();
        const disk::path built = disk::path(base ? base : "") / "assets/strand";
        const disk::path kept = m_folder.root() / "backup" / ("game " + stamp());
        std::error_code error;
        disk::create_directories(kept, error);
        for (const char* file : {"great-bay.survey", "great-bay.plants"}) {
            if (!disk::exists(sources / file)) continue;
            disk::copy_file(sources / file, kept / file, disk::copy_options::overwrite_existing, error);
            if (error) return Error{"Cannot keep the old map: " + error.message()};
        }
        for (const auto& to : {sources, built})
            if (auto r = m_map->exportTo((to / "great-bay.survey").string(), (to / "great-bay.plants").string()); !r) return r;
        note("The game has this map now. The old one is in maps/backup/" + kept.filename().string());
        return {};
    }

    static void SDLCALL chosen(void* self, const char* const* files, int) {
        if (!files || !*files) return;
        auto& editor = *static_cast<EditorGame*>(self);
        const std::lock_guard lock(editor.m_chosenMutex);
        editor.m_chosen = *files;
    }

    // --------------------------------------------------------------------------------------------- windows

    void style() {
        ImGui::StyleColorsDark();
        auto& s = ImGui::GetStyle();
        s.WindowRounding = 8;
        s.FrameRounding = 5;
        s.GrabRounding = 5;
        s.PopupRounding = 6;
        s.WindowBorderSize = 0;
        s.FramePadding = {8, 5};
        s.ItemSpacing = {8, 7};
        s.WindowPadding = {12, 12};
        const auto set = [&](ImGuiCol c, float r, float g, float b, float a = 1) { s.Colors[c] = {r, g, b, a}; };
        set(ImGuiCol_WindowBg, .055f, .085f, .105f, .92f);
        set(ImGuiCol_PopupBg, .055f, .085f, .105f, .98f);
        set(ImGuiCol_MenuBarBg, .045f, .07f, .088f, .96f);
        set(ImGuiCol_TitleBgActive, .07f, .13f, .16f);
        set(ImGuiCol_FrameBg, .11f, .17f, .20f);
        set(ImGuiCol_FrameBgHovered, .15f, .23f, .27f);
        set(ImGuiCol_FrameBgActive, .17f, .28f, .32f);
        set(ImGuiCol_Button, .12f, .19f, .23f);
        set(ImGuiCol_ButtonHovered, .17f, .30f, .35f);
        set(ImGuiCol_ButtonActive, .13f, .44f, .48f);
        set(ImGuiCol_Header, .12f, .36f, .40f);
        set(ImGuiCol_HeaderHovered, .15f, .30f, .35f);
        set(ImGuiCol_HeaderActive, .14f, .44f, .48f);
        set(ImGuiCol_SliderGrab, .33f, .78f, .78f, .42f);
        set(ImGuiCol_SliderGrabActive, .45f, .92f, .90f, .6f);
        set(ImGuiCol_CheckMark, .40f, .88f, .86f);
        set(ImGuiCol_Separator, .16f, .24f, .28f);
        set(ImGuiCol_Border, .24f, .36f, .41f);
        s.FrameBorderSize = 1;
        s.GrabMinSize = 14;
        ImGui::GetIO().IniFilename = nullptr;
        // The system's own typeface. Without the file ImGui's stays.
        constexpr const char* face = "/System/Library/Fonts/SFNS.ttf";
        std::error_code error;
        if (disk::exists(face, error)) {
            s.FontSizeBase = 15;
            ImGui::GetIO().Fonts->AddFontFromFileTTF(face, 15);
        }
    }

    static ImVec2 im(glm::vec2 p) { return {p.x, p.y}; }

    // Is a point on the ground hidden behind a hill?
    bool hidden(glm::vec3 p) const {
        const glm::vec3 way = p - m_eye.at;
        const float length = glm::length(way);
        for (int k = 1; k < 24; ++k) {
            const float t = float(k) / 24.f;
            const glm::vec3 q = m_eye.at + t * way;
            if (q.y < surface({q.x, q.z}, m_stage->sea) - .002f * length - 1.f) return true;
        }
        return false;
    }

    // Along the ground. at: the place at step k of n.
    template <class F> void line(ImDrawList& list, int n, F&& at, ImU32 color, float width) const {
        std::optional<glm::vec2> last;
        for (int k = 0; k <= n; ++k) {
            const glm::vec2 q = at(k);
            const glm::vec3 p(q.x, surface(q, m_stage->sea) + .25f, q.y);
            const auto s = screenOf(p);
            if (s && last) list.AddLine(im(*last), im(*s), hidden(p) ? (color & 0x00ffffff) | 0x30000000 : color, width);
            last = s;
        }
    }
    void ring(ImDrawList& list, glm::vec2 at, float radius, ImU32 color, float width) const {
        line(list, 72, [&](int k) { return at + radius * glm::vec2(std::cos(.0872665f * float(k)), std::sin(.0872665f * float(k))); }, color, width);
    }
    // The line around a place to keep: nothing inside it changes.
    void outline(ImDrawList& list, const IslandMap::Keep& keep, ImU32 color, float width) const {
        if (keep.half.y == 0) return ring(list, keep.at, keep.half.x, color, width);
        constexpr int side = 32;
        line(list, 4 * side, [&, c = std::cos(keep.turn), s = std::sin(keep.turn)](int k) {
            static constexpr std::array<glm::vec2, 5> corners{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}}};
            const int n = std::min(k / side, 3);
            const glm::vec2 on = keep.half * glm::mix(corners[std::size_t(n)], corners[std::size_t(n) + 1], float(k - n * side) / float(side));
            return keep.at + glm::vec2(c * on.x + s * on.y, c * on.y - s * on.x); // back out of the frame of IslandMap::freedom
        }, color, width);
    }

    // How a brush meets the places to keep.
    enum class Guard { Free, Part, All };
    Guard guardOf(glm::vec2 at, float radius) const {
        int kept = m_map->freedom(at) < .5f, all = 1;
        for (const float share : {.5f, .9f})
            for (int k = 0; k < 12; ++k, ++all)
                kept += m_map->freedom(at + share * radius * glm::vec2(std::cos(.5235988f * float(k)), std::sin(.5235988f * float(k)))) < .5f;
        return !kept ? Guard::Free : kept == all ? Guard::All : Guard::Part;
    }

    void overlay() {
        auto& list = *ImGui::GetBackgroundDrawList();
        const ImU32 light = IM_COL32(150, 245, 238, 235), dark = IM_COL32(8, 20, 26, 120), red = IM_COL32(255, 112, 88, 255), gold = IM_COL32(255, 214, 96, 255);
        for (const auto& k : IslandMap::keeps()) {
            const glm::vec3 p(k.at.x, surface(k.at, true) + 18.f, k.at.y);
            const float far = glm::distance(p, m_eye.at);
            if (m_panels && m_map->guarded && far < 1500 + 4 * k.half.y) outline(list, k, IM_COL32(255, 190, 90, 170), 1.8f);
            const auto s = m_labels && m_panels && far < 9000 ? screenOf(p) : std::nullopt;
            if (!s) continue;
            const ImVec2 size = ImGui::CalcTextSize(k.name);
            const ImVec2 a(s->x - .5f * size.x - 6, s->y - 30), b(s->x + .5f * size.x + 6, s->y - 30 + size.y + 6);
            list.AddLine({s->x, b.y}, im(*s), light, 1.5f);
            list.AddRectFilled(a, b, IM_COL32(12, 26, 33, 200), 4);
            list.AddText({a.x + 6, a.y + 3}, IM_COL32(222, 240, 240, 255), k.name);
        }
        const auto nameOf = [&](const Held& h) {
            const auto& m = m_map->models()[h.record.model];
            return std::format("{}, {:.1f} m high", readable(m.name), m.height * m_map->plant(h.record).tall);
        };
        const auto mark = [&](const Held& h, ImU32 color, float width) {
            const auto p = m_map->plant(h.record);
            ring(list, p.at, std::max(.5f, m_map->models()[h.record.model].reach * p.wide), color, width);
            if (const auto a = screenOf(middle(h, 1.f))) list.AddTriangleFilled({a->x - 7, a->y - 14}, {a->x + 7, a->y - 14}, {a->x, a->y - 3}, color);
        };
        const bool picking = m_hover && std::ranges::find(m_selected, *m_hover) == m_selected.end();
        if (picking) mark(*m_hover, IM_COL32(150, 245, 238, 200), 1.5f);
        for (const auto& h : m_selected) mark(h, m_refusal ? red : gold, 2.5f);

        // What there is to say goes into one box beside the pointer.
        std::string words;
        const auto say = [&](const std::string& text) { words += (words.empty() ? "" : "\n") + text; };
        if (picking) say(nameOf(*m_hover));
        if (m_refusal) say(m_refusal);
        if (m_hit && m_dialog == Dialog::None && !m_looking && !m_grab) pointer(list, light, dark, red, say);
        if (words.empty()) return;
        const ImVec2 mouse = ImGui::GetIO().MousePos, screen = ImGui::GetIO().DisplaySize, size = ImGui::CalcTextSize(words.c_str());
        const ImVec2 a(std::clamp(mouse.x + 18, 8.f, std::max(8.f, screen.x - size.x - 10)), std::clamp(mouse.y + 16, 8.f, std::max(8.f, screen.y - size.y - 40)));
        list.AddRectFilled({a.x - 6, a.y - 3}, {a.x + size.x + 6, a.y + size.y + 3}, IM_COL32(12, 26, 33, 190), 4);
        list.AddText(a, IM_COL32(222, 240, 240, 255), words.c_str());
    }

    // The tool at the pointer.
    template <class F> void pointer(ImDrawList& list, ImU32 light, ImU32 dark, ImU32 red, F&& say) const {
        const glm::vec2 at = m_painting && m_lastDab ? *m_lastDab : glm::vec2(m_hit->x, m_hit->z);
        const auto metres = [](float h) { return h < 0 ? std::format("{:.1f} m deep", -h) : std::format("{:.1f} m high", h); };
        if (paints(m_tool)) {
            const auto& b = m_brushes[std::size_t(m_tool)];
            ring(list, at, b.radius, dark, 4.f);
            ring(list, at, b.radius, light, 2.f);
            ring(list, at, b.radius * (1.f - std::min(.97f, b.shoulder)), IM_COL32(150, 245, 238, 90), 1.2f);
            if (m_tool == Tool::Plain) say(std::format("{} -> {}", metres(m_map->height(at)), m_painting || m_plainFixed ? metres(m_plainHeight) : "this height"));
            else if (m_tool == Tool::Depth) say(std::format("{} -> {:.1f} m deep", metres(m_map->height(at)), m_depth));
            else if (m_tool <= Tool::Rain) say(metres(m_map->height(at)));
            const Guard guard = guardOf(at, b.radius);
            if (guard == Guard::All) say("Protected place: the brush does nothing here");
            if (guard == Guard::Part) say("Protected place: the ground inside the orange line stays");
        } else if (m_tool == Tool::Strip) {
            ring(list, at, .5f * m_stripWidth, light, 2.f);
            bool kept = m_map->freedom(at) < .5f;
            if (m_stripFrom) {
                const glm::vec2 from(m_stripFrom->x, m_stripFrom->z), way = at - from;
                const float length = glm::length(way);
                if (length > 1) {
                    const glm::vec2 side = .5f * m_stripWidth * glm::vec2(-way.y, way.x) / length;
                    for (const float s : {-1.f, 1.f}) line(list, 40, [&](int k) { return from + way * (float(k) / 40.f) + s * side; }, light, 2.f);
                    const float rise = stripHeight(at) - stripHeight(from);
                    // The deepest cut and the highest fill under the strip.
                    float cut = 0, fill = 0;
                    for (int k = 0; k <= 60; ++k)
                        for (const float s : {-1.f, 0.f, 1.f}) {
                            const float t = float(k) / 60.f;
                            const glm::vec2 p = from + t * way + s * side;
                            const float off = m_map->height(p) - glm::mix(stripHeight(from), stripHeight(at), t);
                            cut = std::max(cut, off), fill = std::max(fill, -off);
                            kept |= m_map->freedom(p) < .5f;
                        }
                    say(std::format("{:.0f} m long, slope {:.1f} %, cuts {:.0f} m, fills {:.0f} m", length, 100.f * std::abs(rise) / length, cut, fill));
                }
            }
            if (kept) say("Protected place: nothing is built inside the orange line");
        } else if (m_tool == Tool::Place) {
            const auto& m = m_map->models()[std::size_t(m_model)];
            const char* why = misplaced(m, m_map->height(at));
            ring(list, at, m.reach * m_placeSize, why ? red : light, 2.f);
            if (why) say(why);
            else if (m_map->freedom(at) < .5f) say("Inside a protected place");
        }
    }

    void menuBar() {
        if (!m_panels || !ImGui::BeginMainMenuBar()) return;
        if (ImGui::BeginMenu("Map")) {
            if (ImGui::MenuItem("New from the generator...", "Cmd+N")) show(Dialog::New);
            if (ImGui::MenuItem("Open...", "Cmd+O")) show(Dialog::Open);
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Cmd+S")) (void)save(m_name);
            if (ImGui::MenuItem("Save as...", "Shift+Cmd+S")) show(Dialog::SaveAs);
            ImGui::Separator();
            if (ImGui::MenuItem("Send to the game...")) show(Dialog::Send);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            const auto item = [&](const char* verb, const std::string& what, const char* key, bool can) {
                return ImGui::MenuItem(what.empty() ? verb : std::format("{}: {}", verb, what).c_str(), key, false, can);
            };
            if (item("Undo", m_map->undoName(), "Cmd+Z", m_map->canUndo())) undo(false);
            if (item("Redo", m_map->redoName(), "Shift+Cmd+Z", m_map->canRedo())) undo(true);
            ImGui::Separator();
            ImGui::MenuItem("Protect the yard, lighthouse and stations", nullptr, &m_map->guarded);
            ImGui::MenuItem("Sand, rock and plants follow the ground", nullptr, &m_map->dresses);
            ImGui::MenuItem("Wild plants grow on new land", nullptr, &m_map->grows, m_map->dresses);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::SetNextItemWidth(180);
            ImGui::SliderFloat("Time", &m_stage->hour, 0, 23.98f, std::format("{:02d}:{:02d}", int(m_stage->hour), int(m_stage->hour * 60) % 60).c_str());
            const auto combo = [](const char* label, int& value, const auto& list) {
                ImGui::SetNextItemWidth(180);
                if (!ImGui::BeginCombo(label, list[std::size_t(value)].name)) return;
                for (int k = 0; k < int(list.size()); ++k)
                    if (ImGui::Selectable(list[std::size_t(k)].name, k == value)) value = k;
                ImGui::EndCombo();
            };
            combo("Sky", m_stage->sky, departure::kSkies);
            combo("Sea", m_stage->waves, departure::kSeas);
            ImGui::Separator();
            ImGui::MenuItem("Water", "T", &m_stage->sea);
            ImGui::MenuItem("Plant models nearby", nullptr, &m_stage->plants);
            ImGui::MenuItem("Clouds", nullptr, &m_stage->clouds);
            ImGui::MenuItem("Fine picture", nullptr, &m_stage->fine);
            ImGui::Separator();
            ImGui::MenuItem("Overview map", "M", &m_showOverview);
            ImGui::MenuItem("Names of places", nullptr, &m_labels);
            ImGui::MenuItem("Panels", "Tab", &m_panels);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Go to")) {
            for (const auto& k : IslandMap::keeps())
                if (ImGui::MenuItem(k.name)) visit(k.at, 260);
            if (ImGui::MenuItem("The whole bay")) {
                m_eye.at = {0, 6500, 1500};
                m_eye.yaw = 0;
                m_eye.pitch = -.95f;
            }
            ImGui::EndMenu();
        }
        const std::string title = m_name + (m_map->dirty() ? "  (not saved)" : "");
        ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(title.c_str()).x - 20);
        ImGui::TextUnformatted(title.c_str());
        ImGui::EndMainMenuBar();
    }

    void visit(glm::vec2 at, float up) {
        m_eye.yaw = 0;
        m_eye.pitch = -.6f;
        m_eye.at = {at.x, m_stage->level() + std::max(0.f, m_map->height(at)) + up, at.y + 1.45f * up};
    }

    void toolPanel() {
        if (!m_panels) return;
        ImGui::SetNextWindowPos({12, 44});
        ImGui::SetNextWindowSizeConstraints({0, 0}, {1e4f, lowest() - 44}); // in a low window it scrolls
        ImGui::Begin("Tools", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar);
        for (int k = 0; k < kTools; ++k) {
            const auto& info = kInfo[std::size_t(k)];
            const Tool t = kByRow[std::size_t(k)];
            if (info.group) {
                if (k) ImGui::Spacing();
                ImGui::TextDisabled("%s", info.group);
            }
            ImGui::PushID(k);
            if (ImGui::Selectable("##tool", m_tool == t, 0, {186, 22})) choose(t);
            m_toolPlaces[std::size_t(k)] = .5f * glm::vec2(ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", info.hint);
            ImGui::SameLine(16);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(info.name);
            ImGui::SameLine(182);
            ImGui::TextDisabled("%s", info.letter);
            ImGui::PopID();
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::BeginDisabled(!m_map->canUndo());
        if (button("Undo", {89, 0})) undo(false);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_map->canRedo());
        if (button("Redo", {89, 0})) undo(true);
        ImGui::EndDisabled();
        ImGui::End();
    }

    bool button(const char* label, ImVec2 size = {0, 0}) {
        const bool clicked = ImGui::Button(label, size);
        std::string key = label;
        std::ranges::replace(key, ' ', '_');
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        m_buttons[key] = .5f * glm::vec2(a.x + b.x, a.y + b.y);
        return clicked;
    }
    static bool radio(const char* label, int& value, int own) {
        if (!ImGui::RadioButton(label, value == own)) return false;
        value = own;
        return true;
    }
    static void slider(const char* label, float& v, float low, float high, const char* format, bool curve = false) {
        ImGui::SetNextItemWidth(-90);
        ImGui::SliderFloat(label, &v, low, high, format, ImGuiSliderFlags_AlwaysClamp | (curve ? ImGuiSliderFlags_Logarithmic : 0));
    }
    static void percent(const char* label, float& v, float low = .02f, float high = 1) {
        float p = 100.f * v;
        slider(label, p, 100.f * low, 100.f * high, "%.0f %%");
        v = p / 100.f;
    }

    void propertyPanel() {
        if (!m_panels) return;
        ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x - 12, 44}, ImGuiCond_Always, {1, 0});
        ImGui::SetNextWindowSize({kPanel, 0});
        // In a low window it scrolls.
        ImGui::SetNextWindowSizeConstraints({kPanel, 0}, {kPanel, lowest() - 44});
        ImGui::Begin("Brush", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize);
        const auto& info = infoOf(m_tool);
        ImGui::TextUnformatted(info.name);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", info.hint);
        ImGui::PopStyleColor();
        ImGui::Separator();
        auto& b = brush();
        if (paints(m_tool)) {
            slider("Radius", b.radius, 3, 900, "%.0f m", true);
            if (m_tool == Tool::Raise) slider("Speed", b.strength, .2f, 60, "%.1f m/s", true);
            else if (m_tool == Tool::Mountain) slider("Speed", b.strength = std::min(b.strength, fastest(b)), 1, fastest(b), "%.0f m/s", true);
            else if (m_tool != Tool::Forest) percent("Strength", b.strength);
            percent("Soft edge", b.shoulder, .05f);
        }
        switch (m_tool) {
        case Tool::Raise:
            ImGui::Checkbox("Allow cliffs", &m_cliffs);
            if (!m_cliffs) ImGui::TextDisabled("Rests about %.0f m higher, an islet\nabout %.0f m over the water.", .42f * b.radius, .30f * b.radius);
            break;
        case Tool::Mountain:
            ImGui::TextDisabled("Rests about %.0f m high. A wider\nbrush makes a higher one.", .31f * b.radius);
            if (button("Other ridges")) ++m_ridges;
            ImGui::SameLine();
            ImGui::TextDisabled("another shape");
            break;
        case Tool::Plain:
            ImGui::Checkbox("Always the same height", &m_plainFixed);
            ImGui::BeginDisabled(!m_plainFixed);
            slider("Height", m_plainHeight, -20, 200, "%.1f m");
            ImGui::EndDisabled();
            slider("Banks", m_steepness, 20, 70, "%.0f deg");
            break;
        case Tool::Strip:
            slider("Width", m_stripWidth, 4, 120, "%.0f m");
            slider("Soft edge", m_stripBank, 5, 300, "%.0f m", true);
            slider("Banks", m_steepness, 20, 70, "%.0f deg");
            ImGui::Checkbox("Clear the strip", &m_stripClears);
            break;
        case Tool::Depth:
            slider("Depth", m_depth, .3f, 60, "%.1f m", true);
            percent("Uneven bed", m_uneven, 0, .4f);
            ImGui::Checkbox("Leave the shoreline alone", &m_keepShore);
            if (!m_keepShore) slider("Banks", m_steepness, 20, 70, "%.0f deg");
            break;
        case Tool::Cover:
            radio("Grass", m_cover, 0);
            ImGui::SameLine();
            radio("Sand", m_cover, 1);
            ImGui::SameLine();
            radio("Rock", m_cover, 2);
            radio("Seagrass", m_cover, 3);
            if (m_cover == 0) {
                ImGui::SetNextItemWidth(-90);
                ImGui::SliderFloat("Dry - green", &m_green, 0, 1, m_green < .3f ? "dry" : m_green < .65f ? "mixed" : "lush");
            }
            break;
        case Tool::Flowers:
            radio("Daisies", m_flowers, 0);
            radio("Dune meadow", m_flowers, 1);
            radio("Both", m_flowers, 2);
            radio("Keep bare", m_flowers, 3);
            radio("Take away what was sown", m_flowers, 4);
            ImGui::TextDisabled("Flowers show within about 100 m.");
            break;
        case Tool::Forest:
            for (int k = 0; k < int(mixes().size()); ++k) {
                if (ImGui::Selectable(mixes()[std::size_t(k)].name, m_mix == k)) m_mix = k;
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", mixes()[std::size_t(k)].hint);
            }
            ImGui::Separator();
            percent("Density", m_density, .05f, 1.5f);
            percent("Size", m_size, .5f, 1.5f);
            if (m_painting) ImGui::Text("%d planted", m_planted);
            break;
        case Tool::Clear:
            ImGui::Checkbox("Trees", &m_clearTrees);
            ImGui::SameLine();
            ImGui::Checkbox("Bushes", &m_clearBushes);
            ImGui::SameLine();
            ImGui::Checkbox("Stones", &m_clearRocks);
            break;
        case Tool::Place: modelList(); break;
        case Tool::Select: selection(); break;
        default: break;
        }
        m_panelEnd = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y;
        ImGui::End();
    }

    // Small pictures for the list of plants, made when it opens for the first time.
    void loadPictures() {
        if (m_picture || m_pictureFailed) return;
        if (!m_pictures) {
            m_pictures = std::make_shared<Pictures>();
            m_pictureJob = m_app->jobs().run("plant pictures", [to = m_pictures, count = int(m_map->models().size())] { *to = plantPictures(count); });
        } else if (m_pictureJob && m_pictureJob->done()) {
            m_pictureJob.reset();
            m_pictureFailed = true;
            if (m_pictures->pixels.empty()) return;
            auto made = m_app->device().createTexture({.format = gpu::TextureFormat::Rgba8Unorm, .width = std::uint32_t(m_pictures->width),
                                                       .height = std::uint32_t(m_pictures->height), .name = "plant pictures"});
            if (!made || !m_app->device().upload({.texture = *made}, std::as_bytes(std::span(m_pictures->pixels)))) return;
            m_picture = std::move(*made);
            m_pictureFailed = false;
        }
    }

    void modelList() {
        percent("Size", m_placeSize, .15f, 3.f);
        ImGui::Checkbox("Vary size and turn", &m_placeVary);
        loadPictures();
        // As long as the overview below allows, and in a low window as long as the window.
        const float from = ImGui::GetCursorScreenPos().y, bottom = ImGui::GetIO().DisplaySize.y;
        const float long_ = std::min(std::max(330.f, bottom - from - 24 - (m_showOverview ? overviewSide() + 62 : 40)), bottom - from - 66);
        ImGui::BeginChild("models", {0, std::max(120.f, long_)}, ImGuiChildFlags_Borders);
        constexpr float high = 44;
        for (const Kin kin : {Kin::Trees, Kin::Bushes, Kin::Rocks}) {
            ImGui::TextDisabled("%s", kin == Kin::Trees ? "Trees" : kin == Kin::Bushes ? "Bushes" : "Stones");
            for (int k = 0; k < int(m_map->models().size()); ++k) {
                const auto& m = m_map->models()[std::size_t(k)];
                if (kinOf(m) != kin) continue;
                ImGui::PushID(k);
                const ImVec2 corner = ImGui::GetCursorScreenPos();
                if (ImGui::Selectable("##model", m_model == k, 0, {0, high})) m_model = k;
                if (ImGui::IsItemVisible()) {
                    m_buttons["model:" + m.name] = {corner.x + 60, corner.y + .5f * high};
                    auto& list = *ImGui::GetWindowDrawList();
                    if (m_picture && m_pictures->has(k)) {
                        const auto [a, b] = m_pictures->place(k);
                        list.AddImage(ImTextureRef(ImTextureID(app::imguiTexture(m_picture))), {corner.x + 2, corner.y}, {corner.x + 2 + high, corner.y + high}, im(a), im(b));
                    }
                    const float line = ImGui::GetTextLineHeight(), top = corner.y + .5f * high - line - 1;
                    list.AddText({corner.x + high + 12, top}, ImGui::GetColorU32(ImGuiCol_Text), readable(m.name).c_str());
                    list.AddText({corner.x + high + 12, top + line + 2}, ImGui::GetColorU32(ImGuiCol_TextDisabled),
                                 std::format("{:.1f} m, {}", m.height * m_placeSize, lookOf(m)).c_str());
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
    }

    void selection() {
        if (m_selected.empty()) {
            ImGui::TextDisabled("Nothing selected. The plant under the\npointer has a ring.");
            return;
        }
        const auto& first = m_selected.front();
        const auto p = m_map->plant(first.record);
        const auto& m = m_map->models()[first.record.model];
        if (m_selected.size() == 1) ImGui::Text("%s, %.1f m high", readable(m.name).c_str(), m.height * p.tall);
        else ImGui::Text("%d plants", int(m_selected.size()));
        const auto shade = [](const Held& h) { return float(h.record.shade) / 255.f; };
        adjust("Size", 100.f * p.size, 15, 318, "%.0f %%", [&](const Held& h, float was, float now) {
            const auto q = m_map->plant(h.record);
            return m_map->change(h, q.at, std::clamp(q.size * now / was, .05f, 3.18f), q.yaw, shade(h));
        });
        adjust("Turn", glm::degrees(p.yaw), 0, 360, "%.0f deg", [&](const Held& h, float was, float now) {
            const auto q = m_map->plant(h.record);
            return m_map->change(h, q.at, q.size, q.yaw + glm::radians(now - was), shade(h));
        });
        adjust("Shade", 100.f * shade(first), 0, 100, "%.0f %%", [&](const Held& h, float was, float now) {
            const auto q = m_map->plant(h.record);
            return m_map->change(h, q.at, q.size, q.yaw, std::clamp(shade(h) + (now - was) / 100.f, 0.f, 1.f));
        });
        if (button("Duplicate")) duplicate();
        ImGui::SameLine();
        if (button("Delete")) erase();
    }

    void statusBar(app::App& app) {
        if (!m_panels) return;
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({0, size.y}, ImGuiCond_Always, {0, 1});
        ImGui::SetNextWindowSize({size.x, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 6));
        ImGui::Begin("##status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs);
        if (!m_keepError.empty()) ImGui::TextColored({1.f, .45f, .36f, 1.f}, "Work that is not saved cannot be kept: %s", m_keepError.c_str());
        if (m_hit) {
            const glm::vec2 at(m_hit->x, m_hit->z);
            const float h = m_map->height(at), e = 6;
            const float slope = glm::length(glm::vec2(m_map->height(at + glm::vec2(e, 0)) - m_map->height(at - glm::vec2(e, 0)),
                                                      m_map->height(at + glm::vec2(0, e)) - m_map->height(at - glm::vec2(0, e)))) / (2 * e);
            ImGui::Text("%s %.1f m   slope %.0f deg   x %.0f  z %.0f", h < 0 ? "depth" : "height", std::abs(h), glm::degrees(std::atan(slope)), at.x, at.y);
        } else {
            ImGui::TextDisabled("Move the mouse over the island");
        }
        const std::string keys = std::format("WASD fly   right button look   wheel zoom   Space grab   [ ] radius   {} plants   {:.0f} fps", m_map->plants(), app.stats().fps);
        ImGui::SameLine(size.x - ImGui::CalcTextSize(keys.c_str()).x - 14);
        ImGui::TextDisabled("%s", keys.c_str());
        ImGui::End();
        ImGui::PopStyleVar(2);
    }

    // --------------------------------------------------------------------------------------------- the overview

    static constexpr int kOverview = 640;
    void drawOverview() {
        const auto& s = m_map->working();
        std::vector<glm::u8vec4> pixels(std::size_t(kOverview) * kOverview);
        const float step = float(s.size) / float(kOverview);
        for (int y = 0; y < kOverview; ++y)
            for (int x = 0; x < kOverview; ++x) {
                const int cx = int((float(x) + .5f) * step), cz = int((float(y) + .5f) * step);
                const float h = s.sample(cx, cz);
                const auto k = std::size_t(cz / 2) * std::size_t(s.half) + std::size_t(cx / 2);
                glm::vec3 c;
                if (h < 0) {
                    const float d = -h;
                    c = glm::mix(glm::vec3(.42f, .74f, .72f), glm::vec3(.13f, .42f, .52f), glm::smoothstep(0.f, 9.f, d));
                    c = glm::mix(c, glm::vec3(.045f, .16f, .27f), glm::smoothstep(8.f, 45.f, d));
                } else {
                    const glm::vec4 plants = glm::vec4(s.plants[k]) / 255.f, nature = glm::vec4(s.nature[k]) / 255.f;
                    c = glm::mix(glm::vec3(.62f, .58f, .36f), glm::vec3(.42f, .55f, .26f), nature.x);
                    c = glm::mix(c, glm::vec3(.38f, .46f, .22f), .7f * plants.y);
                    c = glm::mix(c, glm::vec3(.16f, .30f, .13f), plants.x);
                    c = glm::mix(c, glm::vec3(.52f, .49f, .45f), plants.z);
                    c = glm::mix(c, glm::vec3(.92f, .86f, .70f), plants.w);
                    const float slope = s.sample(cx + 2, cz + 2) - s.sample(cx - 2, cz - 2);
                    c *= std::clamp(1.f + .035f * slope, .45f, 1.35f);
                }
                const auto byte = [](float v) { return std::uint8_t(std::clamp(v, 0.f, 1.f) * 255.f); };
                pixels[std::size_t(y) * kOverview + std::size_t(x)] = {byte(c.x), byte(c.y), byte(c.z), 255};
            }
        // A new texture each time: the frame on its way still reads the old one, which the device frees when it is done.
        auto made = m_app->device().createTexture({.format = gpu::TextureFormat::Rgba8Unorm, .width = kOverview, .height = kOverview, .name = "overview"});
        if (made && m_app->device().upload({.texture = *made}, std::as_bytes(std::span(pixels)))) m_overview = std::move(*made);
        m_overviewStale = false;
    }

    // As far down as a panel may reach, above the status bar.
    static float lowest() { return std::max(204.f, ImGui::GetIO().DisplaySize.y - 42); }
    static constexpr float kPanel = 310; // the width of the panel on the right
    static float overviewSide() { return std::min(330.f, .42f * ImGui::GetIO().DisplaySize.y); }

    void overviewWindow() {
        if (m_overviewStale && !m_map->stroking()) drawOverview();
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        const float side = overviewSide(), bottom = size.y - 42 - (m_keepError.empty() ? 0.f : ImGui::GetTextLineHeightWithSpacing());
        // Where the panel above needs the room, it stands beside the panel.
        const bool beside = bottom - side - 20 < m_panelEnd;
        const float right = size.x - 12 - (beside ? kPanel + 12 : 0.f);
        ImGui::SetNextWindowPos({right, bottom}, ImGuiCond_Always, {1, 1});
        m_overviewPlace = {right, bottom - side - 12};
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
        ImGui::Begin("##overview", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        const ImVec2 corner = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("map", {side, side});
        auto& list = *ImGui::GetWindowDrawList();
        list.AddImage(ImTextureRef(ImTextureID(app::imguiTexture(m_overview))), corner, {corner.x + side, corner.y + side});
        const auto on = [&](glm::vec2 p) {
            const glm::vec2 q = (p - m_map->origin()) / m_map->side() * side;
            return ImVec2(corner.x + q.x, corner.y + q.y);
        };
        list.PushClipRect(corner, {corner.x + side, corner.y + side}, true);
        for (const auto& k : IslandMap::keeps()) list.AddCircleFilled(on(k.at), 2.5f, IM_COL32(255, 200, 96, 255));
        const glm::vec2 eye(m_eye.at.x, m_eye.at.z);
        const auto toward = [&](float turn, float length) {
            return on(eye + length * glm::vec2(std::sin(m_eye.yaw + turn), -std::cos(m_eye.yaw + turn)));
        };
        list.AddTriangleFilled(on(eye), toward(-.45f, 1100), toward(.45f, 1100), IM_COL32(255, 255, 255, 80));
        list.AddCircleFilled(on(eye), 4, IM_COL32(255, 255, 255, 255));
        if (m_hit) list.AddCircle(on({m_hit->x, m_hit->z}), std::max(3.f, brush().radius / m_map->side() * side), IM_COL32(150, 245, 238, 255));
        list.PopClipRect();
        if (ImGui::IsItemActive()) {
            // The place under the pointer comes to the middle of the view.
            const ImVec2 m = ImGui::GetIO().MousePos;
            const glm::vec2 to = m_map->origin() + m_map->side() * glm::clamp(glm::vec2(m.x - corner.x, m.y - corner.y) / side, glm::vec2(0), glm::vec2(1));
            // As high over the land there as over the land here, but never down among the trees.
            if (ImGui::IsItemActivated()) m_overviewUp = std::max(150.f, m_eye.at.y - surface({m_eye.at.x, m_eye.at.z}, true));
            m_eye.pitch = std::min(m_eye.pitch, -.35f);
            const float back = std::min(m_overviewUp / std::tan(std::clamp(-m_eye.pitch, .35f, 1.5f)), 4000.f);
            const glm::vec2 from = to + back * glm::vec2(-std::sin(m_eye.yaw), std::cos(m_eye.yaw));
            m_eye.at = {from.x, std::max(surface(to, true) + m_overviewUp, surface(from, true) + 40.f), from.y};
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

    // --------------------------------------------------------------------------------------------- dialogs

    void fail(std::string why, const char* headline = "That did not work") {
        log::warning("editor", "{}", why);
        m_headline = headline;
        m_problem = std::move(why);
        m_dialog = Dialog::Failed;
    }

    void show(Dialog d) {
        endStroke();
        m_problem.clear();
        m_list = m_folder.maps();
        if (d == Dialog::New) {
            m_source = gameMap();
            setInput(m_folder.freeName("new map"));
        }
        if (d == Dialog::SaveAs) setInput(m_name);
        m_dialog = d;
    }
    void setInput(const std::string& text) {
        std::strncpy(m_input.data(), text.c_str(), m_input.size() - 1);
        m_input.back() = 0;
    }

    void dialogs() {
        if (m_dialog == Dialog::None) return;
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, size, IM_COL32(4, 10, 14, 130));
        ImGui::SetNextWindowPos({.5f * size.x, .42f * size.y}, ImGuiCond_Always, {.5f, .5f});
        ImGui::SetNextWindowSize({470, 0});
        ImGui::SetNextWindowFocus();
        ImGui::Begin("##dialog", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
        const auto title = [](const char* text) {
            ImGui::TextUnformatted(text);
            ImGui::Separator();
        };
        const auto cancel = [&](const char* label = "Cancel") {
            if (button(label, {110, 0}) || ImGui::IsKeyPressed(ImGuiKey_Escape)) m_dialog = Dialog::None;
        };
        const auto problem = [&] {
            ImGui::PushStyleColor(ImGuiCol_Text, {1.f, .68f, .5f, 1.f});
            ImGui::TextWrapped("%s", m_problem.c_str());
            ImGui::PopStyleColor();
        };
        // What opens a window of its own keeps it: a map asks about the work that was kept.
        const auto run = [&](auto&& go) {
            const Dialog from = std::exchange(m_dialog, Dialog::None);
            m_problem.clear();
            if (const Result<void> r = go(); !r) {
                m_problem = r.error();
                if (m_dialog == Dialog::None) m_dialog = from;
            }
        };
        // Another map takes the place of this one: ask first.
        const auto ifSaved = [&](auto&& go) {
            if (m_map->dirty()) {
                m_after = go;
                m_dialog = Dialog::Unsaved;
            } else {
                run(go);
            }
        };
        switch (m_dialog) {
        case Dialog::New: {
            title("New map from the generator's files");
            ImGui::TextWrapped("Your other maps stay as they are. The new one gets a name of its own.");
            ImGui::SetNextItemWidth(-70);
            ImGui::InputText("Name", m_input.data(), m_input.size());
            ImGui::TextDisabled("Source");
            ImGui::TextWrapped("%s", m_source == gameMap() ? "The map that the game has now" : m_source.c_str());
            if (button("The game's map")) m_source = gameMap();
            ImGui::SameLine();
            if (button("Choose a .survey file...")) {
                static constexpr SDL_DialogFileFilter filter{"Survey of the bay", "survey"};
                SDL_ShowOpenFileDialog(&EditorGame::chosen, this, m_app->window(), &filter, 1, nullptr, false);
            }
            ImGui::Spacing();
            if (button("Create", {110, 0})) ifSaved([this, name = std::string(m_input.data()), source = m_source] { return make(name, source); });
            ImGui::SameLine();
            cancel();
            break;
        }
        case Dialog::Open: {
            title("Open a map");
            ImGui::BeginChild("maps", {0, 220}, ImGuiChildFlags_Borders);
            std::optional<std::string> chosen;
            for (const auto& name : m_list) {
                if (ImGui::Selectable(name.c_str(), name == m_name)) chosen = name;
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                m_buttons["map:" + name] = .5f * glm::vec2(a.x + b.x, a.y + b.y);
            }
            ImGui::EndChild();
            if (chosen) ifSaved([this, name = *chosen] { return openKept(name); });
            else cancel();
            break;
        }
        case Dialog::SaveAs: {
            title("Save as");
            ImGui::SetNextItemWidth(-70);
            ImGui::InputText("Name", m_input.data(), m_input.size());
            const std::string name = m_input.data();
            const bool taken = m_folder.taken(name, m_file);
            const std::string wrong = Folder::complaint(name);
            if (taken) ImGui::TextWrapped("There is a map with this name already.");
            else if (!name.empty() && !wrong.empty()) ImGui::TextWrapped("%s.", wrong.c_str());
            ImGui::BeginDisabled(taken || !wrong.empty());
            if (button("Save", {110, 0}) && save(name)) m_dialog = Dialog::None;
            ImGui::EndDisabled();
            ImGui::SameLine();
            cancel();
            break;
        }
        case Dialog::Send:
            title("Send this map to the game");
            ImGui::TextWrapped("The game will use this map from its next start. The map that it has now goes into maps/backup.");
            if (button("Send", {110, 0})) run([&] { return send(); });
            ImGui::SameLine();
            cancel();
            break;
        case Dialog::Restore:
            title("There are changes that were not saved");
            ImGui::TextWrapped("The editor kept them when it closed or while you worked. Do you want them back? If you leave them, they go to maps/backup.");
            if (button("Bring them back", {150, 0})) run([&]() -> Result<void> {
                auto map = IslandMap::readFile(m_folder.kept(m_name));
                if (!map) return Error{map.error()};
                (*map)->markChanged();
                if (auto r = take(std::move(*map), m_name, m_file); !r) return r;
                m_keptHere = true; // the next save makes the kept file needless
                return {};
            });
            ImGui::SameLine();
            cancel("Leave them");
            if (m_dialog == Dialog::None && !m_keptHere)
                if (const std::string to = m_folder.shelve(m_name); !to.empty()) note("They are in maps/backup/" + to);
            break;
        case Dialog::Unsaved: {
            title("This map has changes that are not saved");
            const auto go = [&] { run(std::function(m_after)); };
            if (button("Save first", {110, 0}) && save(m_name)) go();
            ImGui::SameLine();
            if (button("Don't save", {110, 0})) go();
            ImGui::SameLine();
            cancel();
            break;
        }
        case Dialog::Failed:
            title(m_headline.c_str());
            problem();
            ImGui::Spacing();
            cancel("Close");
            break;
        case Dialog::None: break;
        }
        if (!m_problem.empty() && m_dialog != Dialog::Failed) {
            ImGui::Spacing();
            problem();
        }
        ImGui::End();
    }

    static std::optional<glm::vec2> place(std::string_view text) {
        const auto comma = text.find(',');
        if (comma == text.npos) return std::nullopt;
        const auto x = number(text.substr(0, comma)), z = number(text.substr(comma + 1));
        return x && z ? std::optional(glm::vec2(*x, *z)) : std::nullopt;
    }

    Options m_options;
    app::App* m_app = nullptr;
    std::optional<Stage> m_stage;
    std::unique_ptr<IslandMap> m_map;
    std::shared_ptr<const demo::bay::SiteGround> m_port; // drawn as in the game, never saved
    std::string m_name, m_headline;
    Folder m_folder;
    std::string m_file; // that the map was read from or saved to

    Eye m_eye{.at = {0, 900, -2400}, .yaw = 0, .pitch = -.42f};
    glm::vec3 m_speed{0}, m_ray{0, -1, 0};
    std::optional<glm::vec3> m_hit, m_grab;
    bool m_looking = false;

    Tool m_tool = Tool::Raise;
    // By tool. Place, Select and Strip have settings of their own.
    std::array<Brush, kTools> m_brushes{{{60, 6, .8f}, {60, .5f, .6f}, {320, 30, .9f}, {90, .5f, .6f}, {0, 0, 0}, {150, .5f, .6f}, {220, .5f, .7f},
                                         {40, .5f, .5f}, {25, .6f, .6f}, {60, 1, .4f}, {40, .8f, .3f}, {0, 0, 0}, {0, 0, 0}}};
    struct Button {
        bool down = false, pressed = false, released = false;
    } m_button, m_script; // the left one, and the scenario's press and release
    bool m_painting = false, m_dragging = false, m_strokeEnded = false;
    std::optional<glm::vec2> m_lastDab;
    glm::vec2 m_lastMouse{0};
    glm::vec3 m_lastEye{0};
    double m_dabClock = 0, m_dabMs = 0, m_dabWorst = 0, m_publishMs = 0, m_publishWorst = 0;
    std::uint32_t m_seed = 1, m_ridges = 3;
    float m_plainHeight = 4;
    bool m_plainFixed = false;
    float m_stripWidth = 30, m_stripBank = 40;
    bool m_stripClears = true;
    std::optional<glm::vec3> m_stripFrom;
    float m_depth = 6;
    bool m_keepShore = true, m_cliffs = false, m_fromLand = false;
    float m_uneven = .12f, m_steepness = 45; // of the bed, and of banks in degrees
    int m_cover = 0, m_flowers = 0, m_mix = 0, m_planted = 0;
    Refused m_refused;
    float m_green = .6f, m_density = 1, m_size = 1;
    bool m_clearTrees = true, m_clearBushes = true, m_clearRocks = false;
    int m_model = 0;
    float m_placeSize = 1;
    bool m_placeVary = true;
    std::vector<Held> m_selected;
    std::optional<Drag> m_drag;
    std::optional<Held> m_hover; // the plant under the pointer
    glm::vec3 m_hoverRay{0}, m_hoverEye{1e9f};
    const char* m_refusal = nullptr; // why a plant cannot go where the pointer is
    glm::vec2 m_pressedAt{0};

    Area m_pending;
    float m_sincePublish = 1, m_sinceSave = 0;
    std::optional<Job> m_job, m_pictureJob;
    std::shared_ptr<std::string> m_jobError; // the job's answer, empty: it went well
    std::string m_keepError;                 // while the autosave does not work
    bool m_keptHere = false;                 // the kept file is of this very session

    bool m_panels = true, m_labels = true, m_showOverview = true, m_overviewStale = true;
    std::array<glm::vec2, kTools> m_toolPlaces{};
    std::map<std::string, glm::vec2, std::less<>> m_buttons; // the middle of each, for scenarios
    gpu::Texture m_overview, m_picture;
    std::shared_ptr<Pictures> m_pictures;
    bool m_pictureFailed = false;
    float m_panelEnd = 0, m_overviewUp = 150;
    glm::vec2 m_overviewPlace{0}; // its right edge and its top
    std::string m_note, m_problem, m_source;
    float m_noteTime = 0;
    Dialog m_dialog = Dialog::None;
    std::function<Result<void>()> m_after;
    std::vector<std::string> m_list;
    std::array<char, 128> m_input{};
    std::mutex m_chosenMutex;
    std::string m_chosen;
};

} // namespace editor

quench::Result<std::unique_ptr<quench::app::Game>> quench::app::createGame(AppDesc& desc, std::span<const std::string_view> args) {
    SDL_SetHintWithPriority(SDL_HINT_MAC_BACKGROUND_APP, "0", SDL_HINT_DEFAULT);
    desc.name = "Saltbay Map Editor";
    desc.organization = "Quench";
    desc.version = "1.0.0";
    desc.width = 1600;
    desc.height = 960;
    editor::Options options;
    for (std::size_t k = 0; k < args.size(); ++k) {
        const auto value = [&](std::string& to) {
            if (k + 1 >= args.size()) return false;
            to = std::string(args[++k]);
            return true;
        };
        if (args[k] == "--map" && value(options.map)) continue;
        if (args[k] == "--import" && value(options.import)) continue;
        if (args[k] == "--name" && value(options.name)) continue;
        if (args[k] == "--maps" && value(options.maps)) continue;
        if (args[k] == "--help") {
            std::puts("cruiser_editor [--map NAME|FILE.baymap] [--import FILE.survey [--name NAME]] [--maps DIR]");
            return std::unique_ptr<Game>();
        }
        return Error{"Unknown argument: " + std::string(args[k])};
    }
    return std::unique_ptr<Game>(std::make_unique<editor::EditorGame>(std::move(options)));
}
