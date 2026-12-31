#include "BayGulls.h"

#include "GreatBay.h"
#include "GullCalls.h"
#include "GullSound.h"
#include "SaltwindYard.h"

#include <quench/animation/AnimationSystem.h>
#include <quench/app/App.h>
#include <quench/audio/AudioSystem.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace demo::bay {
using namespace quench;
using namespace quench::render;
using namespace gulls;

namespace {
constexpr float bodyLength = .55f; // approximate body length in metres
constexpr float settledPixels = 6.5f, flyingPixels = 2.4f;
constexpr std::string_view calls[] = {"Call", "Chatter", "Long call"};
constexpr int first[] = {0, 3, 10, 15};
static_assert(first[3] == std::size(notes));

struct Actor {
    animation::CharacterId character{};
    ModelInstanceId model{};
    int lod = -1, skin = -1, head = -1, heading = -1;
    std::string_view clip, still;
    unsigned phrase = 0, splashes = 0;
    float heard = 0;
    struct Voice {
        audio::SoundHandle handle{};
        std::shared_ptr<GullNote> note;
    };
    std::array<Voice, 7> voices{}, echoes{};
    glm::vec2 home{1e6f};
    const Bird* bird = nullptr;
    glm::mat4 pose{1.f};
    bool shown = false, moving = false;
    int target = 3;

    void stop(audio::AudioSystem& mix) {
        for (auto* bank : {&voices, &echoes})
            for (auto& v : *bank) {
                if (v.handle.valid()) mix.stop(v.handle, .025f);
                v = {};
            }
    }

    void sleep(animation::AnimationSystem& motion) {
        if (character) motion.removeCharacter(std::exchange(character, {}));
        clip = {};
        skin = head = heading = -1;
    }

    void hide(animation::AnimationSystem& motion, SceneAssets& models) {
        sleep(motion);
        if (model) models.removeModel(std::exchange(model, {}));
        lod = -1;
        still = {};
    }

    // Keep the feet and breast on the authored contacts. A sleeping
    // bird settles with its bill to one side. An upright bird alternates
    // short glances with longer still spells on its own clock.
    std::optional<glm::vec3> gaze() const {
        const auto& b = *bird;
        if (!moving || b.phase != Bird::Settled || b.call >= 0) return {};
        const bool asleep = b.clip == "Rest";
        if (!asleep && b.clip != "Perch" && b.clip != "Float") return {};
        float yaw, pitch;
        if (asleep) {
            if (b.clipTime < .8f || b.clipTime > 4.1f) return {};
            yaw = .95f * std::sin(b.surveyOffset);
            pitch = -.31f - .14f * std::cos(2.f * b.surveyOffset);
        } else {
            const float beat = .36f * (b.age * b.tempo + b.surveyOffset);
            const float t = std::floor(beat);
            const float change = glm::smoothstep(.0f, .14f, beat - t);
            const auto glance = [&](float k) {
                return glm::vec2(.97f * std::sin(2.07f * k + b.surveyOffset),
                                 -.12f + .27f * std::sin(1.51f * k - b.surveyOffset));
            };
            const auto next = glm::mix(glance(t), glance(t + 1.f), change);
            yaw = next.x;
            pitch = next.y;
        }
        // The Saltwind Head joint is near the hinge of the bill. Its
        // children include the eyes and bill. The neck keeps the clip.
        const auto direction = glm::vec3(std::sin(yaw), pitch, std::cos(yaw));
        return glm::vec3(pose * glm::vec4(8.f * direction, 1.f));
    }

    // Only the leading layer exposes a phase setter. The first update
    // also advances the throat to the current syllable on a camera cut.
    void animate(animation::AnimationSystem& motion, const animation::ClipSet& clips, float dt) {
        const auto& b = *bird;
        const auto action = moving ? b.clip : still;
        const bool overlay = moving && b.call >= 0 && b.clip != calls[b.call];
        const bool waking = clip.empty();
        if (waking) {
            motion.setState(character, "Body", action);
            const float skip = overlay && dt > 0 ? b.voiceTime : 0.f;
            const float time = moving ? glm::max(0.f, b.clipTime - skip) : still == "Rest" ? 2.45f : .45f;
            if (const auto* c = clips.find(action)) motion.setPhase(character, time / c->duration());
            motion.setTimeScale(character, dt > 0 ? skip / dt : 0.f);
            head = motion.findJoint(character, "Head");
            heading = motion.findJoint(character, "Heading");
        } else {
            if (clip != action) motion.trigger(character, action);
            motion.setTimeScale(character, b.rate());
        }
        clip = action;
        float voice = 0;
        if (overlay) {
            if (waking || phrase != b.phrase) motion.setState(character, "Voice", calls[b.call]);
            voice = glm::smoothstep(0.f, .25f, glm::min(b.voiceTime, Flock::callLength[b.call] - b.voiceTime));
        }
        motion.setFloat(character, "voice", voice);
        motion.setTransform(character, pose);
        motion.setLookAt(character, gaze(), .76f);
    }
};

// A home on a small island has a lookout that goes round it, as a small group off such a shore has.
std::optional<Islet> lookout(const Survey& survey, const Colony& home) {
    const auto round = islet(home.at, [&](glm::vec2 p) { return survey.ground(p); });
    // A stack off the shore may stand in the way.
    for (float a = 0; round && a < 6.28f; a += .02f)
        if (home.home.roofs.highest(round->centre - home.at + round->radius * glm::vec2(std::cos(a), std::sin(a)), 2.f) > 7.f) return {};
    return round;
}

// In the middle of a group, if a bird stands on such a place. The home lies at the origin.
std::optional<BayGulls::Sight> resting(const Flock& flock, std::string_view what) {
    constexpr std::array<std::string_view, 6> kinds{"water", "pier", "landing", "crane", "roof", "stone"};
    std::optional<BayGulls::Sight> best;
    int most = 0;
    for (const auto& b : flock.birds) {
        const auto& s = flock.site(b.site);
        const bool suits = what == kinds[std::size_t(s.kind)] || (what == "high" && (s.kind == Place::Crane || s.kind == Place::Roof));
        if (b.phase != Bird::Settled || !suits) continue;
        const int company = int(std::ranges::count_if(flock.birds, [&](const Bird& other) {
            return other.phase == Bird::Settled && glm::distance(other.at, b.at) < 4.f;
        }));
        if (company > most) most = company, best = BayGulls::Sight{b.at, s.out};
    }
    return best;
}

particles::ParticleDesc spray() {
    using namespace particles;
    ParticleDesc p;
    p.maxParticles = 96;
    p.rate = 0;
    p.lifetime = {.18f, .43f};
    p.speed = {.65f, 1.8f};
    p.spread = 1.15f;
    p.size = {.005f, .013f};
    p.gravity = {0, -9.81f, 0};
    p.drag = .8f;
    p.wind = .12f;
    p.blend = Blend::Alpha;
    p.sprite = Sprite::Soft;
    p.facing = Facing::Velocity;
    p.stretch = .012f;
    p.softness = .018f;
    p.lit = true;
    return p;
}
} // namespace

struct BayGulls::Live {
    animation::AnimationSystem motion;
    assets::AssetRef<animation::ClipSetAsset> clips;
    std::array<assets::AssetRef<ModelAsset>, 4> levels;
    std::array<std::array<assets::AssetRef<audio::SoundAsset>, 4>, std::size(notes)> sounds;
    std::array<Actor, visits * Flock::count + Coast::groups * Coast::neighbours + 1> actors{};
    assets::AssetRef<animation::SkeletonAsset> rig;
    assets::AssetRef<animation::GraphAsset> graph;
    ParticleSystemId drops{};
    int visible = 0, animated = 0, nearest = 3, audible = 0;
    Acoustics heard;
    glm::vec3 lastCall{1e6f};
    bool muted = false;

    Live(app::App& app, Scene& scene, assets::AssetManager& assets) : motion(assets, app.jobs()) {
        rig = motion.loadSkeleton("wildlife/lesser-black-backed-gull-lod0.qskel");
        clips = motion.loadClips("wildlife/lesser-black-backed-gull-lod0.qanim");
        graph = motion.loadGraph("gull.graph.json");
        motion.setLod({.enabled = true, .half = .045f, .quarter = .023f, .interpolate = false});
        if (auto id = scene.addParticles(spray())) drops = *id;
    }

    void loadCalls(audio::AudioSystem& mix) {
        if (sounds[0][0]) return;
        for (std::size_t n = 0; n < sounds.size(); ++n)
            for (int take = 0; take < 4; ++take)
                sounds[n][take] = mix.load(std::format("sounds/lesser-black-backed-gull/{}-{}.wav", notes[n].stem,
                                                      char('A' + take)));
    }

    int sound(audio::AudioSystem& mix, Actor& a, const View& view, const Yard& yard, std::span<const Wharf> quays,
              const Survey& survey, float enclosure, bool paused) {
        const auto& b = *a.bird;
        const auto eye = view.eye;
        if (b.call < 0 || paused || glm::distance(eye, glm::vec3(a.pose[3])) > 146.f) {
            if (a.heard > 0) a.stop(mix);
            a.heard = b.call < 0 ? 0.f : b.voiceTime;
            a.phrase = b.phrase;
            return 0;
        }
        // Unseen birds keep moving sound sources without sampling bones.
        const glm::vec3 head = a.head >= 0 ? glm::vec3(motion.jointWorld(a.character, a.head)[3])
                                           : glm::vec3(a.pose[3]) + .14f * b.heading +
                                                 glm::vec3(0, b.water && b.phase == Bird::Settled ? .21f : .34f, 0);
        const float h = glm::max(0.f, head.y - view.level);
        const auto point = glm::mix(head, eye, h / glm::max(.01f, h + std::abs(eye.y - view.level)));
        const glm::vec2 p(point.x, point.z);
        const bool deck = std::ranges::any_of(yard.site().wharves, [&](const auto& wharf) { return wharf.covers(p); });
        const auto quay = std::ranges::find_if(quays, [&](const auto& wharf) { return wharf.covers(p); });
        const float ground = deck ? 1.01f : quay != quays.end() ? quay->deck : survey.ground(p);
        auto path = Acoustics::trace(head, eye, view.level, enclosure, yard.shelter(eye, view.level),
                                     view.level + std::max(0.f, ground), deck || quay != quays.end() ? .34f : ground > 0 ? .19f : .43f,
                                     Yard::quay, yard.workshops());
        if (path.gain <= 0) {
            a.stop(mix);
            a.heard = b.voiceTime;
            a.phrase = b.phrase;
            return 0;
        }
        if (a.phrase != b.phrase) {
            a.phrase = b.phrase;
            a.heard = 0;
        }
        const auto dry = mix.bus("effects"), wet = mix.bus("gulls");
        audio::Emitter emitter{.position = head, .minDistance = 4.5f, .maxDistance = 145, .rolloff = .68f, .doppler = 0};
        const float wallGain = path.gain * path.wallGain * audio::distanceGain(emitter, path.distance);
        int played = 0;
        for (int i = first[b.call]; i < first[b.call + 1]; ++i) {
            const float cue = notes[i].start[b.take];
            const auto& file = sounds[i][b.take];
            const int index = i - first[b.call];
            auto& direct = a.voices[index];
            auto& echo = a.echoes[index];
            if (a.heard < cue && b.voiceTime >= cue && file.ready() && file->data()) {
                direct.note = std::make_shared<GullNote>(file->data(), path, mix.settings().speedOfSound, false);
                direct.handle = mix.playGenerator(direct.note, {.bus = dry, .volume = path.gain, .priority = -.1f,
                                                  .spatial = true, .emitter = emitter, .sendBus = wet, .sendLevel = path.send});
                if (direct.handle.valid()) {
                    ++played;
                    heard = path;
                    lastCall = head;
                    if (wallGain > .002f) {
                        echo.note = std::make_shared<GullNote>(file->data(), path, mix.settings().speedOfSound, true);
                        echo.handle = mix.playGenerator(echo.note, {.bus = dry, .volume = wallGain, .priority = -.5f,
                            .spatial = true, .emitter = {.position = path.wallAt, .attenuation = audio::Attenuation::None,
                                                         .doppler = 0}, .sendBus = wet, .sendLevel = .35f});
                    }
                }
            }
            if (direct.handle.valid() && mix.alive(direct.handle)) {
                direct.note->follow(path);
                mix.setPosition(direct.handle, head);
                mix.setVolume(direct.handle, path.gain);
                mix.setSend(direct.handle, wet, path.send);
                ++audible;
            }
            if (echo.handle.valid() && mix.alive(echo.handle)) {
                echo.note->follow(path);
                if (wallGain > 0) mix.setPosition(echo.handle, path.wallAt);
                mix.setVolume(echo.handle, wallGain);
            }
        }
        a.heard = b.voiceTime;
        return played;
    }

    void assign(SceneAssets& models, audio::AudioSystem& mix, int index, const Bird& b, glm::vec2 at) {
        auto& a = actors[index];
        if (a.home != at) {
            a.stop(mix);
            a.hide(motion, models);
            a.home = at;
            a.phrase = b.phrase;
            a.heard = b.voiceTime;
            a.splashes = b.splashes;
        }
        a.bird = &b;
    }

    // Only characters in this set take part in Quench's animation jobs.
    // Small silhouettes keep a single sampled palette in the scene. Their
    // world transform still follows the flock and the local water.
    bool prepare(SceneAssets& models, Actor& a, float pixels, float extent) {
        constexpr float detail[] = {216.f, 122.f, 36.f};
        int lod = 0;
        while (lod < 3 && extent < detail[lod] * (a.lod == lod ? .86f : 1.f)) ++lod;
        if (!levels[lod])
            levels[lod] = models.loadModel(std::format("wildlife/lesser-black-backed-gull-lod{}.qmodel", lod), 1.f);
        if (!levels[lod].ready()) lod = a.lod;
        if (lod < 0 || levels[lod]->skins().empty() || !rig.ready() || !clips.ready() || !graph.ready()) return false;
        a.target = lod;
        const auto& b = *a.bird;
        const float threshold = b.phase == Bird::Settled ? settledPixels : flyingPixels;
        a.moving = pixels >= threshold * (a.moving ? .82f : 1.f);
        const std::string_view hold = b.airborne() ? "Glide" : b.water ? "Float" : b.clip == "Rest" ? "Rest" : "Perch";
        if (!a.moving && a.lod == lod && a.still == hold && !a.character) return false;
        if (!a.moving && a.character) a.sleep(motion);
        a.still = a.moving ? std::string_view{} : hold;
        if (a.character) return false;
        a.character = motion.addCharacter({.skeleton = rig, .clips = {clips}, .graph = graph, .transform = a.pose,
                                           .lookAt = animation::LookAtDesc{.joints = {"Head"}},
                                           .events = false, .height = 1.4f});
        const auto& skin = levels[lod]->skins()[0];
        a.skin = motion.addSkin(a.character, skin.joints, skin.inverseBindMatrices);
        return true;
    }

    void place(SceneAssets& models, Actor& a) {
        if (a.character && !motion.state(a.character).bound) return;
        const bool changed = a.character && a.target != a.lod;
        if (changed) {
            if (a.model) models.removeModel(a.model);
            a.model = models.addModel(levels[a.target], a.pose);
            a.lod = a.target;
            models.setInstanceColor(a.model, glm::vec4(a.bird->tint, 1), {a.bird->mantle, 0, 0, 0});
        } else if (a.model) models.setTransform(a.model, a.pose);
        if (!a.model) return;
        if (a.character && (changed || motion.state(a.character).poseChanged))
            models.setJointPalette(a.model, 0, motion.skinPalette(a.character, a.skin), changed);
        if (!a.moving) a.sleep(motion);
        else ++animated;
        ++visible;
        nearest = glm::min(nearest, a.lod);
    }
};

BayGulls::BayGulls(std::uint32_t key) : coast(key) {}
BayGulls::~BayGulls() = default;

void BayGulls::step(float dt, const Survey& survey, glm::vec2 boat,
                    const std::function<Conditions(glm::vec2)>& sample) {
    for (auto& v : flocks) {
        if (!v) continue;
        auto weather = sample(places[v->colony]);
        weather.boat -= places[v->colony];
        v->flock.step(dt, weather);
    }
    for (auto& c : coast.coves) {
        if (!c) continue;
        c->weather = sample(c->at);
        c->weather.boat -= c->at;
    }
    coast.step(dt, sample(boat), places, [&](auto p) { return survey.ground(p); });
    elapsed += dt;
}

void BayGulls::settle(std::vector<Colony> found) {
    for (auto& v : flocks) v.reset();
    colonies = std::move(found);
    places.clear();
    for (const auto& c : colonies) places.push_back(c.at);
}

const BayGulls::Visit* BayGulls::nearest() const {
    const Visit* best = nullptr;
    const auto range = [&](const Visit& v) { return glm::distance(places[v.colony], glm::vec2(eye.x, eye.z)); };
    for (const auto& v : flocks)
        if (v && (!best || range(*v) < range(*best))) best = &*v;
    return best;
}

std::optional<BayGulls::Sight> BayGulls::example(std::string_view what) const {
    if (what == "shore" || what == "circling") {
        std::optional<Sight> best;
        float range = 1e6f;
        const auto offer = [&](glm::vec2 place, const Flock& flock) {
            const auto& b = what == "shore" ? flock.birds.front() : flock.birds.back();
            if (what == "circling" && !b.orbit) return;
            const auto at = glm::vec3(place.x, 0, place.y) + b.at;
            if (const float r = glm::distance(at, eye); r < range) range = r;
            else return;
            // From outside the ring.
            best = Sight{at, what == "shore" ? flock.site(b.site).out
                                             : glm::normalize(glm::vec3(b.at.x - b.goal.x, 0, b.at.z - b.goal.z))};
        };
        for (const auto& c : coast.coves)
            if (c) offer(c->at, c->flock);
        if (what == "circling")
            for (const auto& v : flocks)
                if (v) offer(places[v->colony], v->flock);
        return best;
    }
    const auto* v = nearest();
    if (!v) return {};
    const auto home = glm::vec3(places[v->colony].x, 0, places[v->colony].y);
    if (what == "flying") {
        const auto b = std::ranges::find_if(v->flock.birds, [](const Bird& bird) { return bird.phase == Bird::Roam; });
        if (b == v->flock.birds.end()) return {};
        return Sight{home + b->at, glm::vec3(b->heading.z, 0, -b->heading.x)}; // abeam
    }
    if (what == "voice") {
        const auto calls = std::ranges::find_if(v->flock.birds, [](const Bird& bird) { return bird.call >= 0; });
        const auto& b = calls == v->flock.birds.end() ? v->flock.birds.front() : *calls;
        return Sight{home + b.at, v->flock.site(b.site).out};
    }
    auto found = resting(v->flock, what);
    if (found) found->at += home;
    return found;
}

std::optional<std::size_t> BayGulls::homeWith(std::string_view what) const {
    for (std::size_t n = 0; n < colonies.size(); ++n)
        if (resting(Flock(colonies[n].home), what)) return n;
    return {};
}

std::optional<BayGulls::Sight> BayGulls::shore(const Survey& survey, bool circling, int n) const {
    if (circling)
        for (const auto& c : colonies)
            if (const auto round = lookout(survey, c); round && n-- == 0)
                return Sight{{round->centre.x, 0, round->centre.y}, c.home.sites.back().out};
    // The same rule as for the real coast, along the rows of the map.
    constexpr float stride = 600;
    auto probe = coast;
    for (auto& c : probe.coves) c.reset();
    const Ground ground = [&](glm::vec2 p) { return survey.ground(p); };
    const glm::vec2 low(survey.west, survey.north);
    const float side = float(survey.size) * survey.cell;
    std::vector<glm::vec2> seen;
    for (float z = stride; z < side; z += stride)
        for (float x = stride; x < side; x += stride) {
            const auto p = low + glm::vec2(x, z);
            probe.visit({p.x, 2, p.y}, places, ground);
            for (const auto& c : probe.coves) {
                if (!c || (circling && !c->flock.birds.back().orbit)) continue;
                if (std::ranges::any_of(seen, [&](glm::vec2 q) { return q == c->at; })) continue;
                seen.push_back(c->at);
                if (int(seen.size()) == n + 1) return Sight{{c->at.x, 0, c->at.y}, c->flock.site(0).out};
            }
        }
    return {};
}

void BayGulls::silence(audio::AudioSystem& mix) {
    if (!live) return;
    for (auto& a : live->actors) a.stop(mix);
    mix.setBusMuted(mix.bus("gulls"), true);
    live->muted = true;
    live->audible = 0;
}

void BayGulls::update(app::App& app, Scene& scene, SceneAssets& models, assets::AssetManager& assets, const View& view,
                      const Survey& survey, const Yard& yard, std::span<const Wharf> quays, float enclosure, bool paused,
                      const std::function<float(glm::vec2)>& wave) {
    eye = view.eye;
    const float dt = std::exchange(elapsed, 0.f);
    // A telephoto view can still resolve wingbeats beyond the normal
    // activation range. Preserve the same hysteresis when zooming out.
    const float reach = glm::clamp(bodyLength * view.pixelScale / flyingPixels, 640.f, 2400.f);
    const auto range = [&](std::size_t n) { return glm::distance(eye, {places[n].x, view.level + 8.f, places[n].y}); };
    for (auto& v : flocks)
        if (v && range(v->colony) > reach + 100.f) v.reset();
    for (std::size_t n = 0; n < places.size(); ++n) {
        if (range(n) > reach || std::ranges::any_of(flocks, [n](const auto& v) { return v && v->colony == n; })) continue;
        const auto slot = std::ranges::find_if(flocks, [](const auto& v) { return !v; });
        if (slot == flocks.end()) break;
        auto& flock = slot->emplace(n, Flock(colonies[n].home)).flock;
        if (const auto round = lookout(survey, colonies[n])) flock.circle(round->centre - places[n], round->radius);
    }
    const bool close = std::ranges::any_of(flocks, [](const auto& v) { return v.has_value(); });
    coast.visit(eye, places, [&](auto p) { return survey.ground(p); }, bodyLength * view.pixelScale / settledPixels);
    if (!close && !coast.active()) {
        if (live) {
            silence(app.audio());
            for (auto& a : live->actors) a.hide(live->motion, models);
            if (live->drops) scene.removeParticles(live->drops);
            live.reset();
        }
        return;
    }
    if (!live) live = std::make_unique<Live>(app, scene, assets);
    auto& l = *live;
    auto& mix = app.audio();
    for (auto& a : l.actors) a.bird = nullptr;
    for (int n = 0; n < visits; ++n) {
        if (!flocks[n]) continue;
        const auto& birds = flocks[n]->flock.birds;
        for (int i = 0; i < int(birds.size()); ++i)
            l.assign(models, mix, n * Flock::count + i, birds[i], places[flocks[n]->colony]);
    }
    for (int i = 0; i < Coast::groups; ++i) {
        const auto& group = coast.coves[i];
        if (!group) continue;
        const auto& birds = group->flock.birds;
        for (int j = 0; j < int(birds.size()); ++j)
            l.assign(models, mix, visits * Flock::count + i * Coast::neighbours + j, birds[j], group->at);
    }
    const int solo = int(l.actors.size()) - 1;
    if (coast.passing) l.assign(models, mix, solo, *coast.passing, {});
    else if (const auto& end = coast.coves.back()) l.assign(models, mix, solo, end->flock.birds.front(), end->at);

    l.visible = l.animated = l.audible = 0;
    l.nearest = 3;
    l.motion.setLodView(view.sight);
    const float alpha = float(app.alpha());
    // Folded wings need less mesh detail. Reserve the finer feather
    // edges for an open wing or a deliberate close look through the lens.
    const float focus = glm::mix(2.2f, 1.f, glm::smoothstep(glm::radians(6.f), glm::radians(20.f), view.sight.fovY()));
    bool bind = false;
    for (auto& a : l.actors) {
        if (!a.bird) {
            if (a.home.x != 1e6f) {
                a.stop(mix);
                a.hide(l.motion, models);
                a.home = glm::vec2(1e6f);
            }
            continue;
        }
        const auto& b = *a.bird;
        auto at = glm::vec3(a.home.x, view.level, a.home.y) + glm::mix(b.last, b.at, alpha);
        const float distance = glm::distance(at, eye);
        if (distance < 220) l.loadCalls(mix);
        const float perMetre = view.pixelScale / glm::max(.1f, distance);
        const float pixels = bodyLength * b.scale.z * perMetre;
        // A circling gull can still span several pixels when its body is
        // smaller than one. Keep the held glide without waking the rig.
        const float silhouette = b.airborne() ? b.wingspan() * perMetre : pixels;
        a.shown = silhouette > (a.model ? .54f : .76f) && view.sight.relevant(at, .92f);
        const bool splash = std::exchange(a.splashes, b.splashes) != b.splashes;
        if (!a.shown) {
            a.hide(l.motion, models);
            a.pose = glm::translate(glm::mat4(1), at);
            continue;
        }
        glm::vec3 normal(0, 1, 0);
        if (const float share = b.waveShare(); share > 0) {
            const glm::vec2 p(at.x, at.z);
            at.y += wave(p) * share;
            if (pixels > 4) {
                constexpr glm::vec2 dx(.19f, 0), dz(0, .19f);
                normal = glm::normalize(glm::vec3((wave(p - dx) - wave(p + dx)) * share, .38f,
                                                  (wave(p - dz) - wave(p + dz)) * share));
            }
        }
        const auto right = glm::normalize(glm::cross(normal, b.heading));
        glm::mat4 pose(glm::vec4(right, 0), glm::vec4(normal, 0), glm::vec4(glm::cross(right, normal), 0),
                       glm::vec4(at, 1));
        pose = glm::rotate(pose, -b.pitch, glm::vec3(1, 0, 0));
        pose = glm::rotate(pose, b.bank, glm::vec3(0, 0, 1));
        a.pose = glm::scale(pose, b.scale);
        bind |= l.prepare(models, a, pixels, glm::max(silhouette, focus * pixels));
        if (splash && distance < 70 && !paused) {
            const bool breast = b.phase == Bird::Land && b.age > b.contact + .18f;
            scene.strikeWater({.position = {at.x, at.z}, .along = {b.heading.x, b.heading.z},
                               .halfLength = breast ? .32f : .20f, .halfWidth = breast ? .25f : .14f,
                               .depth = breast ? .032f : .017f, .foam = .055f});
            if (l.drops) {
                std::array<glm::vec3, 12> points;
                for (int j = 0; j < 12; ++j) points[j] = at + right * (j % 2 ? -.065f : .065f);
                scene.emitParticles(l.drops, points, -b.heading * .6f);
            }
        }
    }

    if (bind) l.motion.update(0);
    if (l.motion.characterCount()) {
        for (auto& a : l.actors)
            if (a.character && l.motion.state(a.character).bound) a.animate(l.motion, *l.clips->data(), dt);
        l.motion.update(dt);
    }
    for (auto& a : l.actors) {
        if (!a.bird) continue;
        if (a.heading >= 0) {
            // Moving along the simulated arc already supplies the turn.
            // Remove the yaw actually sampled, including any cross-fade.
            const auto& heading = l.motion.modelMatrices(a.character)[a.heading];
            a.pose = glm::rotate(a.pose, -std::atan2(heading[2].x, heading[2].z), glm::vec3(0, 1, 0));
            l.motion.setTransform(a.character, a.pose);
        }
        if (a.shown) l.place(models, a);
        notesPlayed += l.sound(mix, a, view, yard, quays, survey, enclosure, paused);
    }
    const bool mute = paused || glm::distance(eye, l.lastCall) >= 145.f;
    if (std::exchange(l.muted, mute) != mute) mix.setBusMuted(mix.bus("gulls"), mute);
}

std::optional<double> BayGulls::value(std::string_view name) const {
    // Of the nearest home.
    const auto* home = nearest();
    if (name == "gulls_home") return home ? double(home->flock.birds.size()) : 0;
    if (name == "gulls_homes") return double(colonies.size());
    if (name == "gulls_home_x" || name == "gulls_home_z") {
        if (!home) return 0;
        return name.back() == 'x' ? places[home->colony].x : places[home->colony].y;
    }
    if (name == "gulls_animated") return live ? live->animated : 0;
    if (name == "gulls_crossings") return coast.crossings;
    if (name == "gulls_passing") return coast.passing.has_value();
    if (name == "gulls_circling")
        return std::ranges::count_if(coast.coves, [](const auto& c) { return c && c->flock.birds.back().orbit; }) +
               std::ranges::count_if(flocks, [](const auto& v) { return v && v->flock.birds.back().orbit; });
    if (name == "gulls_coast") {
        int count = 0;
        for (const auto& c : coast.coves) if (c) count += int(c->flock.birds.size());
        return count;
    }
    if (name == "gulls_visible") return live ? live->visible : 0;
    if (name == "gulls_lod") return live && live->visible ? live->nearest : -1;
    if (name == "gulls_voices") return live ? live->audible : 0;
    if (name == "gulls_notes") return notesPlayed;
    if (name == "gulls_cutoff") return live ? live->heard.cutoff : 0;
    if (name == "gulls_wall") return live ? live->heard.wallGain : 0;
    if (name == "gulls_bounce") return live ? live->heard.bounce : 0;
    for (const char* count : {"gulls_exposed", "gulls_flushed", "gulls_landed", "gulls_high", "gulls_wet", "gulls_air"})
        if (name == count && !home) return 0;
    if (!home) return std::nullopt;
    const auto& flock = home->flock;
    if (name == "gulls_exposed")
        return std::ranges::count_if(flock.birds, [&](const Bird& b) {
            return b.phase == Bird::Settled && flock.site(b.site).exposed();
        });
    if (name == "gulls_flushed") return flock.flushed;
    if (name == "gulls_landed") return flock.landed;
    if (name == "gulls_high") return flock.settledHigh;
    if (name == "gulls_wet") return flock.touchedWater;
    if (name == "gulls_air") return std::ranges::count_if(flock.birds, [](const Bird& b) { return b.phase >= Bird::Lift; });
    return std::nullopt;
}

} // namespace demo::bay
