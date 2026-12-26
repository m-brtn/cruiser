#pragma once

// Only cruiser_studio includes this file. The section owns the simulation and
// camera. Studio supplies the same timed helm and lens cues on every take.
#include "Demo.h"

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace demo::studio {
class Director {
    struct Cue {
        float at, power, turn;
    };
    struct Move {
        double clock;
        float duration;
        std::array<float, 9> first, last;
        bool bearing;
    };
    // A camera bolted to the boat: its place in her frame, the way it looks and its lens, from the first to the last key.
    struct Mount {
        double clock;
        float duration;
        std::array<float, 6> first, last;
    };
    std::optional<Move> m_move;
    std::optional<Mount> m_mount;
    std::vector<Cue> m_cues;
    double m_cueStart = 0;
    bool m_duo = false, m_airCam = false, m_lock = false;
    glm::vec2 m_origin{};
    float m_heading = 0;

    static bool valid(const std::array<float, 9>& key) {
        return key[2] > 0 && key[6] > 0 && key[6] < 180 && std::abs(key[1]) < 90;
    }

    void aim(OrbitCamera& view, double time, glm::vec2 at, float height, float heading) const {
        if (!m_move) return;
        const Move& move = *m_move;
        // Six frames of settling before the dolly starts. A cut with no wait
        // keeps the hold in the edit, as on the continuous takeoff pass.
        float t = std::clamp(float(time - move.clock - .25) / move.duration, 0.f, 1.f);
        t = glm::mix(t, t * t * (3.f - 2.f * t), .28f);
        std::array<float, 9> key{};
        for (size_t i = 0; i < key.size(); ++i) key[i] = glm::mix(move.first[i], move.last[i], t);
        if (move.bearing) heading = 0;
        view.yaw = heading + glm::radians(key[0]);
        view.pitch = glm::radians(key[1]);
        view.distance = key[2];
        view.fovY = glm::radians(key[6]);
        view.target = glm::vec3(at.x, key[3] + height * key[7], at.y) +
                      glm::vec3(std::sin(heading), 0, std::cos(heading)) * key[4] +
                      glm::vec3(std::cos(view.yaw), 0, -std::sin(view.yaw)) * key[5];
        const auto axis = glm::normalize(view.target - view.eye());
        view.up = glm::vec3(glm::rotate(glm::mat4(1), glm::radians(key[8]), axis) * glm::vec4(0, 1, 0, 0));
    }

    void ride(OrbitCamera& view, double time, const glm::mat4& boat) const {
        const Mount& mount = *m_mount;
        float t = std::clamp(float(time - mount.clock) / mount.duration, 0.f, 1.f);
        t = t * t * (3.f - 2.f * t);
        std::array<float, 6> key{};
        for (size_t i = 0; i < key.size(); ++i) key[i] = glm::mix(mount.first[i], mount.last[i], t);
        const float yaw = glm::radians(key[3]), pitch = glm::radians(key[4]);
        // The orbit camera looks from its eye along minus this direction.
        const glm::vec3 back(std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch));
        const auto away = glm::normalize(glm::mat3(boat) * back);
        view.yaw = std::atan2(away.x, away.z);
        view.pitch = std::asin(glm::clamp(away.y, -1.f, 1.f));
        view.distance = 1.5f;
        view.target = glm::vec3(boat * glm::vec4(key[0], key[1], key[2], 1)) - view.distance * away;
        view.up = glm::normalize(glm::vec3(boat[1]));
        view.fovY = glm::radians(key[5]);
    }

public:
    bool duo() const { return m_duo; }

    template <class Scene>
    std::optional<bool> command(Scene& s, std::string_view name, std::string_view value) {
        if (name == "aircam" || name == "lock") {
            if (value != "0" && value != "1") return false;
            if (name == "aircam") {
                if (!m_duo) return false;
                m_airCam = value == "1";
            } else {
                m_lock = value == "1";
                m_origin = s.m_boat.position;
                m_heading = s.m_boat.yaw;
            }
            return true;
        }
        if (name != "cue" && name != "duo" && name != "track" && name != "bearing" && name != "deck")
            return std::nullopt;
        std::string line(value);
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream input(line);
        if (name == "duo") {
            glm::vec2 position;
            float yaw;
            if (!(input >> position.x >> position.y >> yaw) || !(input >> std::ws).eof()) return false;
            s.m_plane = {};
            s.m_plane.pos = position;
            s.m_plane.yaw = glm::radians(yaw);
            s.m_plane.alignFloats();
            m_duo = true;
        } else if (name == "deck") {
            Mount mount{.duration = 1.f};
            std::vector<float> keys;
            for (float v; input >> v;) keys.push_back(v);
            if (!input.eof() || (keys.size() != 6 && keys.size() != 13)) return false;
            if (keys.size() == 13) {
                mount.duration = keys.front();
                keys.erase(keys.begin());
            }
            std::copy_n(keys.begin(), 6, mount.first.begin());
            std::copy_n(keys.end() - 6, 6, mount.last.begin());
            const auto sound = [](const auto& key) { return key[5] > 0 && key[5] < 180 && std::abs(key[4]) < 90; };
            if (mount.duration <= 0 || !sound(mount.first) || !sound(mount.last)) return false;
            mount.clock = s.sectionTime;
            m_mount = mount;
            if (s.m_riderView) s.riderView(0);
            s.cameraCut = true;
        } else if (name == "cue") {
            std::vector<Cue> cues;
            while (!(input >> std::ws).eof()) {
                Cue cue{};
                if (!(input >> cue.at >> cue.power >> cue.turn) || cue.at < 0 ||
                    (!cues.empty() && cue.at <= cues.back().at) || std::abs(cue.power) > 1 || std::abs(cue.turn) > 1)
                    return false;
                cues.push_back(cue);
            }
            if (cues.empty()) return false;
            m_cues = std::move(cues);
            m_cueStart = s.sectionTime;
        } else {
            Move move{};
            if (!(input >> move.duration) || move.duration <= 0) return false;
            for (float& v : move.first)
                if (!(input >> v)) return false;
            for (float& v : move.last)
                if (!(input >> v)) return false;
            if (!(input >> std::ws).eof() || !valid(move.first) || !valid(move.last)) return false;
            move.clock = s.sectionTime;
            move.bearing = name == "bearing";
            m_move = move;
            m_mount.reset();
            if (s.m_riderView) s.riderView(0);
            s.cameraCut = true;
        }
        return true;
    }

    void helm(double time, float& power, float& turn) const {
        for (auto cue : m_cues) {
            if (time - m_cueStart < cue.at - 1.e-5) break;
            power = cue.power;
            turn = cue.turn;
        }
    }

    // Stage both subjects together. The game still computes lift, drag and float contact.
    template <class Plane>
    float advancePlane(Plane& plane, float dt) const {
        if (!m_duo) return 0;
        plane.input.power = 1.f;
        plane.input.pitch =
            plane.speed > 34.f ? glm::clamp((.205f - plane.pitch) * 1.6f - .42f * plane.pitchRate, -.19f, .22f) : 0.f;
        return dt;
    }

    template <class Scene>
    void frame(Scene& s, std::uint64_t number) const {
        auto& camera = s.camera;
        const auto& plane = s.m_plane;
        const auto& boat = s.m_boat;
        const bool air = s.flying() || m_airCam;
        if (!s.m_riderView) {
            if (m_mount)
                ride(camera, s.sectionTime, boat.transform);
            else if (air)
                aim(camera, s.sectionTime, plane.pos, plane.altitude, plane.yaw + glm::radians(180.f));
            else
                aim(camera, s.sectionTime, m_lock ? m_origin : boat.position, boat.height,
                    m_lock ? m_heading : boat.yaw);
        }
        camera.minFovX = 0.f;
        auto& focus = s.settings.distanceDetail;
        const auto eye = camera.eye();
        if (focus.blur) {
            focus.start = std::max(28.f, float(camera.distance) + 10.f);
            if (m_duo && !m_airCam) {
                const auto point = glm::vec3(plane.pos.x, plane.altitude, plane.pos.y);
                focus.start = std::max(focus.start, glm::distance(eye, point) + 7.f);
            }
            focus.end = focus.start + 76.f;
        }
        s.m_lastView = camera;

        // Index telemetry by the same frame number as Quench's capture log.
        // Section time may restart when a model finishes loading.
        const float clearance = eye.y - s.m_desc.level - s.waterAt({eye.x, eye.z});
        std::fprintf(stderr, "STUDIO %llu %.5f %d %.6f %.6f ", static_cast<unsigned long long>(number), clearance,
                     int(s.m_riderView), double(s.sectionTime), air ? plane.pos.x : boat.position.x);
        if (air) {
            std::fprintf(stderr, "%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %d %d %d %d %d\n", plane.pos.y,
                         plane.speed, plane.heading(), glm::degrees(plane.pitch), glm::degrees(plane.bank),
                         plane.altitude, plane.climb, plane.rpm, plane.load, int(plane.afloat), int(plane.grounded),
                         int(plane.stall), s.m_planeLod,
                         int(plane.contacts[0].depth > 0 || plane.contacts[1].depth > 0));
        } else {
            const auto pitch = glm::degrees(std::asin(glm::clamp(-boat.transform[2].y, -1.f, 1.f)));
            const auto roll = glm::degrees(std::asin(glm::clamp(boat.transform[0].y, -1.f, 1.f)));
            const auto wind = s.m_weather.windAt(glm::vec3(boat.transform[3]) + glm::vec3(0, 3.5f, 0));
            const auto localWind = glm::transpose(glm::mat3(boat.transform)) * wind;
            const auto& craft = s.m_craft;
            std::fprintf(
                stderr, "%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %d\n",
                boat.position.y, s.m_boatSpeed, glm::degrees(-boat.yaw), pitch, roll, s.m_throttle, s.m_rudder,
                boat.height, craft.rigged() ? glm::degrees(craft.dynamics.sails[0].sheet) : 0.f,
                glm::length(craft.loads.air), glm::length(craft.loads.propulsion), glm::length(wind),
                glm::degrees(std::atan2(-localWind.x, localWind.z)), craft.control.canvas,
                s.m_cruiser ? s.runningLoads(s.m_boatSpeed).support : 0.f, boat.height - s.waterAt(boat.position),
                s.m_desc.level - s.bottomAt(boat.position), int(s.m_cruiser));
        }
    }
};
} // namespace demo::studio
