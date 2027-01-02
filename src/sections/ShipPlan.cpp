#include "ShipPlan.h"

#include <quench/core/FileSystem.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>

namespace demo::bay {
namespace {
std::istream& operator>>(std::istream& in, glm::vec3& v) { return in >> v.x >> v.y >> v.z; }

template <std::size_t N> int among(const std::array<std::string_view, N>& words, std::string_view word) {
    const auto found = std::ranges::find(words, word);
    return found == words.end() ? -1 : int(found - words.begin());
}

bool states(std::istream& in, std::uint8_t& when) {
    std::string letters;
    if (!(in >> letters)) return false;
    when = 0;
    for (const char c : letters) {
        const auto k = std::string_view("spadn").find(c);
        if (k == std::string_view::npos) return false;
        when |= std::uint8_t(1u << k);
    }
    return (when & 7) != 0;
}

// Three numbers with commas, or a dash for white.
bool colour(std::istream& in, glm::vec3& out) {
    std::string word;
    if (!(in >> word)) return false;
    if (word == "-") return true;
    if (std::ranges::count(word, ',') != 2) return false;
    std::ranges::replace(word, ',', ' ');
    std::istringstream row(word);
    return bool(row >> out.x >> out.y >> out.z);
}

bool levels(std::istream& in, std::array<float, 3>& out) {
    return bool(in >> out[0] >> out[1] >> out[2]) && 0 < out[0] && out[0] < out[1] && out[1] < out[2];
}

// The name of a joint, or a dash.
bool joint(std::istream& in, const std::vector<ShipPlan::Joint>& joints, int& out) {
    std::string name;
    if (!(in >> name)) return false;
    if (name == "-") return true;
    const auto found = std::ranges::find(joints, name, &ShipPlan::Joint::name);
    out = int(found - joints.begin());
    return found != joints.end();
}

bool part(std::istringstream& line, const std::vector<ShipPlan::Joint>& joints, ShipPlan::Part& p) {
    if (!(line >> p.model) || !states(line, p.when) || !joint(line, joints, p.joint) || !colour(line, p.tint) || !levels(line, p.levels)) return false;
    if (!(line >> p.reach >> p.low >> p.high)) return false;
    while (line >> std::ws && !line.eof()) {
        auto& place = p.places.emplace_back();
        if (!(line >> place.at >> place.yaw >> place.pitch)) return false;
        place.yaw = glm::radians(place.yaw), place.pitch = glm::radians(place.pitch);
    }
    return !p.places.empty();
}

bool lamp(std::istringstream& line, const std::vector<ShipPlan::Joint>& joints, ShipPlan::Lamp& l) {
    std::string circuit, kind;
    if (!(line >> circuit) || !states(line, l.when) || !joint(line, joints, l.joint) || !(line >> l.at >> l.colour >> l.radius >> kind)) return false;
    const auto known = shiplamps::circuit(circuit);
    if (!known || l.radius <= 0) return false;
    l.circuit = *known;
    if (kind == "glow") {
        l.glowOnly = true;
        return !shiplamps::marks(l.circuit) && bool(line >> l.watts) && l.watts > 0;
    }
    if (kind == "round") return bool(line >> l.bearing >> l.arc) && l.arc > 0;
    if (kind != "beam" || !(line >> l.aim >> l.watts >> l.spread)) return false;
    l.aim = glm::normalize(l.aim);
    l.spread = glm::radians(l.spread);
    return l.spread > 0;
}
} // namespace

glm::mat4 ShipPlan::Place::pose() const {
    const auto turned = glm::rotate(glm::translate(glm::mat4(1), at), yaw, glm::vec3(0, 1, 0));
    return pitch == 0 ? turned : glm::rotate(turned, pitch, glm::vec3(1, 0, 0));
}

quench::Result<ShipPlan> ShipPlan::parse(std::string_view text) {
    ShipPlan plan;
    std::istringstream input{std::string(text)};
    int number = 0;
    bool sisters = false; // the rows belong to a ship, not to a hull
    for (std::string row; std::getline(input, row);) {
        ++number;
        std::istringstream line(row);
        std::string kind;
        if (!(line >> kind) || kind.starts_with('#')) continue;
        const auto wrong = [&](std::string_view what) { return quench::Error{std::format("line {}, {}: {}", number, what, row)}; };
        if (kind == "hull") {
            auto& h = plan.hulls.emplace_back();
            sisters = false;
            if (!(line >> h.id >> h.kind >> h.length >> h.beam >> h.draught >> h.top >> h.mass >> h.gm >> h.periods >> h.rope) || h.length <= 0 || h.beam <= 0 ||
                h.draught <= 0 || h.top <= 0)
                return wrong("not a hull");
            continue;
        }
        if (kind == "ship") {
            auto& s = plan.ships.emplace_back();
            sisters = true;
            std::string hull;
            if (!(line >> s.id >> hull >> std::ws) || !std::getline(line, s.name) || s.name.empty()) return wrong("not a ship");
            const auto found = std::ranges::find(plan.hulls, hull, &Hull::id);
            if (found == plan.hulls.end()) return wrong("unknown hull");
            s.hull = std::size_t(found - plan.hulls.begin());
            continue;
        }
        if (kind == "relief") {
            float scale = 0;
            std::string name;
            if (!(line >> scale >> std::ws) || !std::getline(line, name) || scale <= 0 || !plan.relief.emplace(name, scale).second) return wrong("not a relief");
            continue;
        }
        if (plan.hulls.empty()) return wrong("a hull comes first");
        if (sisters) {
            auto& s = plan.ships.back();
            if (kind == "part") {
                if (!part(line, plan.hulls[s.hull].joints, s.parts.emplace_back())) return wrong("not a part");
            } else if (kind == "far") {
                auto& f = s.far.emplace_back();
                if (!(line >> f.model) || !states(line, f.when) || !(line >> f.from) || !levels(line, f.levels) || !(line >> f.low >> f.high))
                    return wrong("not a far model");
            } else
                return wrong("unknown for a ship");
            continue;
        }
        auto& h = plan.hulls.back();
        if (kind == "part") {
            if (!part(line, h.joints, h.parts.emplace_back())) return wrong("not a part");
        } else if (kind == "joint") {
            Joint j;
            std::string way;
            if (!(line >> j.name) || !joint(line, h.joints, j.parent) || !(line >> way >> j.pivot >> j.axis >> j.spin >> j.rest[0] >> j.rest[1] >> j.rest[2]) ||
                j.axis == glm::vec3(0))
                return wrong("not a joint, or its parent comes later");
            const int kind = among(std::array<std::string_view, 10>{"turn", "slide", "shaft", "helm", "wipe", "cover", "scanner", "cups", "vane", "control"}, way);
            if (kind < 0) return wrong("moves in no known way");
            j.way = Joint::Way(kind);
            if (j.way == Joint::Way::Helm && !(line >> std::ws).eof() && (!(line >> j.helmRate) || j.helmRate <= 0))
                return wrong("not a steering rate");
            if (j.way == Joint::Way::Wipe) {
                auto& w = j.wiper;
                if (!(line >> w.stroke >> w.speed >> w.ramp >> w.reach) || !w.valid()) return wrong("not a wiper drive");
            }
            if (j.way == Joint::Way::Cover) {
                auto& c = j.cover;
                if (!(line >> c.travel >> c.seconds >> c.ramp >> c.reach) || !c.valid()) return wrong("not a roof drive");
                for (const auto& other : h.joints)
                    if (other.way == j.way && (other.cover.seconds != c.seconds || other.cover.ramp != c.ramp ||
                                               other.cover.reach != c.reach || other.pivot != j.pivot))
                        return wrong("roof sections need one drive");
            }
            if (j.way == Joint::Way::Scanner || j.way == Joint::Way::Cups || j.way == Joint::Way::Vane) {
                auto& m = j.mast;
                if (!(line >> m.runUp >> m.coast >> m.threshold >> m.reach) || !m.valid() || (j.way != Joint::Way::Vane && j.spin <= 0))
                    return wrong("not a mast drive");
            }
            if (j.way == Joint::Way::Control) {
                auto& c = j.control;
                using Input = ShipControl::Input;
                std::string source;
                if (!(line >> c.limit >> c.clutch >> c.full >> c.rate >> c.reach >> source)) return wrong("not a bridge control");
                if (source == "bow" || source == "stern") {
                    c.input = source == "bow" ? Input::Bow : Input::Stern;
                    for (const auto& other : h.joints) {
                        const auto& d = other.control;
                        if (d.input == c.input && (d.limit != c.limit || d.full != c.full || d.rate != c.rate))
                            return wrong("unmatched thruster levers");
                    }
                } else if (source != "-") {
                    const auto drive = std::ranges::find(h.joints, source, &Joint::name);
                    if (drive == h.joints.end() || drive->way != Joint::Way::Helm) return wrong("missing steering gear");
                    c.input = Input::Rudder;
                    c.rudder = int(drive - h.joints.begin());
                }
                if (!c.valid()) return wrong("not a bridge control");
            }
            j.axis = glm::normalize(j.axis);
            h.joints.push_back(std::move(j));
        } else if (kind == "box") {
            Box b;
            glm::vec3 size;
            if (!(line >> b.at >> size >> b.yaw >> b.pitch) || !states(line, b.when) || glm::any(glm::lessThanEqual(size, glm::vec3(0)))) return wrong("not a box");
            b.half = .5f * size, b.yaw = glm::radians(b.yaw), b.pitch = glm::radians(b.pitch);
            h.boxes.push_back(b);
        } else if (kind == "lead") {
            Lead l;
            std::string side, use;
            if (!(line >> l.at >> l.out >> side >> use >> l.lines)) return wrong("not a fairlead");
            const int s = among(std::array<std::string_view, 4>{"port", "starboard", "bow", "stern"}, side);
            const int u = among(std::array<std::string_view, 5>{"head", "breast", "spring", "stern", "any"}, use);
            if (s < 0 || u < 0 || l.lines < 1 || l.out == glm::vec3(0)) return wrong("not a fairlead");
            l.side = Side(s), l.use = Use(u), l.out = glm::normalize(l.out);
            h.leads.push_back(l);
        } else if (kind == "horn") {
            if (auto& o = h.horns.emplace_back(); !(line >> o.mouth >> o.axis >> o.radius >> o.hz >> o.profile)) return wrong("not a horn");
        } else if (kind == "room") {
            Room r;
            if (!(line >> r.field >> r.twin >> r.low >> r.high) || glm::any(glm::greaterThanEqual(r.low, r.high))) return wrong("not a room");
            if (line >> std::ws && !line.eof()) {
                std::string source;
                if (!(line >> source) || source != "daylight") return wrong("unknown room field");
                r.daylight = true;
                if (line >> std::ws && !line.eof()) {
                    std::string circuit;
                    if (!(line >> circuit >> r.model)) return wrong("missing room model or circuit");
                    const auto on = shiplamps::circuit(circuit);
                    if (on != Circuit::Saloon && on != Circuit::Bridge) return wrong("unknown room circuit");
                    r.circuit = *on;
                    const auto part = std::ranges::find(h.parts, r.model, &Part::model);
                    if (part == h.parts.end() || part->places.size() != 1 || part->joint != -1 || part->places.front().pose() != glm::mat4(1))
                        return wrong("room outside the frame of the hull");
                }
            }
            if (std::ranges::find(h.rooms, r.model, &Room::model) != h.rooms.end()) return wrong("two fields for one room");
            h.rooms.push_back(std::move(r));
        } else if (kind == "display") {
            using Way = Joint::Way;
            auto& d = h.display;
            const auto reads = [&](int& index, Way way) {
                return joint(line, h.joints, index) && index >= 0 && h.joints[std::size_t(index)].way == way;
            };
            if (!d.model.empty() || !(line >> d.model) || !reads(d.scanner, Way::Scanner) || !(line >> d.bearing) ||
                !std::isfinite(d.bearing) || !reads(d.shaft, Way::Shaft) || !reads(d.rudder, Way::Helm))
                return wrong("invalid bridge instrument or drive");
            const auto room = std::ranges::find(h.rooms, d.model, &Room::model);
            if (room == h.rooms.end() || room->circuit != Circuit::Bridge) return wrong("display outside a wheelhouse");
        } else if (kind == "meters") {
            auto& d = h.display;
            const auto reads = [&](int& index, ShipControl::Input input) {
                if (!joint(line, h.joints, index) || index < 0) return false;
                const auto& j = h.joints[std::size_t(index)];
                return j.way == Joint::Way::Control && j.control.input == input;
            };
            if (d.model.empty() || !d.meters.empty() || !(line >> d.meters) || d.model == d.meters ||
                !reads(d.bow, ShipControl::Input::Bow) || !reads(d.stern, ShipControl::Input::Stern))
                return wrong("invalid pair of pitch indicators");
            const auto panel = std::ranges::find(h.parts, d.meters, &Part::model);
            if (panel == h.parts.end() || panel->joint >= 0 || panel->places.size() != 1 || panel->places.front().pose() != glm::mat4(1))
                return wrong("the thruster indicators need a fixed panel");
        } else if (kind == "lamp") {
            if (!lamp(line, h.joints, h.lamps.emplace_back())) return wrong("not a lamp");
        } else
            return wrong("unknown");
        if (line >> std::ws && !line.eof()) return wrong("more than the row holds");
    }
    for (const auto& h : plan.hulls)
        if (h.parts.empty() && std::ranges::any_of(plan.ships, [&](const Ship& s) { return &plan.hullOf(s) == &h && s.parts.empty(); }))
            return quench::Error{h.id + " has no parts"};
    return plan;
}

quench::Result<ShipPlan> ShipPlan::load() {
    const auto file = quench::fs::readAssetText("ships/ships.txt");
    if (!file) return quench::Error{file.error()};
    return parse(*file);
}
} // namespace demo::bay
