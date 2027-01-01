#include "BayBodies.h"
#include "BaySummits.h"
#include "Port.h"
#include "SaltwindYard.h"
#include "Ships.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>

namespace demo::bay {
using namespace quench;

namespace {
constexpr float boatReach = 44.f, boatStep = 10.f; // what is this near stands in the world, renewed after so many metres
constexpr float shoreTop = 1.6f;                   // no hull climbs higher
constexpr float thinnest = .05f;                   // a trunk of this radius gives way (m)

// The value that a share of them stays below.
float quantile(std::vector<float>& values, float share) {
    if (values.empty()) return 0;
    const auto at = values.begin() + std::ptrdiff_t(share * float(values.size() - 1));
    std::nth_element(values.begin(), at, values.end());
    return *at;
}
} // namespace

void Solid::measureTree(std::span<const glm::vec3> wood, std::span<const glm::vec3> leaves, bool roots) {
    std::vector<float> x, z, away;
    for (const glm::vec2 band : {glm::vec2(.4f, 2.f), glm::vec2(0.f, 4.f)}) {
        if (x.size() >= 6) break;
        x.clear(), z.clear();
        for (const auto& p : wood)
            if (p.y >= band.x && p.y <= band.y) x.push_back(p.x), z.push_back(p.z);
    }
    if (!x.empty()) {
        const auto px = x, pz = z;
        stem = {quantile(x, .5f), quantile(z, .5f)};
        for (std::size_t k = 0; k < px.size(); ++k) away.push_back(glm::distance(stem, {px[k], pz[k]}));
        girth = quantile(away, roots ? .75f : .5f);
    }
    if (leaves.empty()) return;
    std::array<std::vector<float>, 3> axes;
    for (const auto& p : leaves)
        for (int k = 0; k < 3; ++k) axes[std::size_t(k)].push_back(p[k]);
    const float foot = quantile(axes[1], .06f), head = quantile(axes[1], .97f);
    crown = {quantile(axes[0], .5f), .5f * (foot + head), quantile(axes[2], .5f)};
    away.clear();
    for (const auto& p : leaves) away.push_back(glm::distance(glm::vec2(crown.x, crown.z), {p.x, p.z}));
    spread = {quantile(away, .85f), .5f * (head - foot)};
}

void Solid::measureStone(std::vector<glm::vec3> surface, std::vector<std::uint32_t> triangles) {
    points = std::move(surface);
    faces = std::move(triangles);
    if (points.empty()) return;
    glm::vec2 high(-1e9f);
    low = glm::vec2(1e9f);
    for (const auto& p : points) low = glm::min(low, {p.x, p.z}), high = glm::max(high, {p.x, p.z});
    cell = glm::max((high - low) / float(cells), glm::vec2(1e-3f));
    tops.assign(cells * cells, -1e9f);
    for (std::size_t k = 0; k + 2 < faces.size(); k += 3) {
        const auto &a = points[faces[k]], &b = points[faces[k + 1]], &c = points[faces[k + 2]];
        const float longest = std::max({glm::distance(a, b), glm::distance(b, c), glm::distance(c, a)});
        const int n = std::clamp(int(std::ceil(1.5f * longest / std::min(cell.x, cell.y))), 1, 2 * cells);
        for (int i = 0; i <= n; ++i)
            for (int j = 0; i + j <= n; ++j) {
                const glm::vec3 p = a + (float(i) * (b - a) + float(j) * (c - a)) / float(n);
                const glm::ivec2 at = glm::clamp(glm::ivec2((glm::vec2(p.x, p.z) - low) / cell), 0, cells - 1);
                auto& top = tops[std::size_t(at.y * cells + at.x)];
                top = std::max(top, p.y);
            }
    }
}

float Solid::top(glm::vec2 p) const {
    const glm::vec2 at = (p - low) / cell;
    if (tops.empty() || at.x < 0 || at.y < 0 || at.x >= float(cells) || at.y >= float(cells)) return -1e9f;
    return tops[std::size_t(int(at.y) * cells + int(at.x))];
}

Bodies::Bodies(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, std::vector<Solid> solids)
    : m_survey(std::move(survey)), m_flora(std::move(flora)), m_solids(std::move(solids)) {}

// A stack is too much to build on the way. Jolt has its allocator once there is a world.
void Bodies::buildStacks() {
    m_stacks.resize(m_solids.size());
    for (std::size_t k = 0; k < m_solids.size(); ++k) {
        const auto& [points, faces] = std::tie(m_solids[k].points, m_solids[k].faces);
        if (!m_flora->models[k].landmark() || points.empty()) continue;
        JPH::TriangleList list;
        list.reserve(faces.size() / 3);
        const auto corner = [&](std::size_t n) {
            const auto& p = points[faces[n]];
            return JPH::Float3(p.x, p.y, p.z);
        };
        for (std::size_t n = 0; n + 2 < faces.size(); n += 3) list.push_back({corner(n), corner(n + 1), corner(n + 2)});
        if (auto shape = JPH::MeshShapeSettings(list).Create(); shape.IsValid()) m_stacks[k] = shape.Get();
    }
}

void Bodies::forget() {
    m_bodies.clear();
    m_around = glm::vec2(1e9f);
}

void Bodies::remove(PhysicsWorld& world, JPH::BodyID id) {
    world.bodies().RemoveBody(id);
    world.bodies().DestroyBody(id);
}

void Bodies::clear(PhysicsWorld& world) {
    for (const auto& body : m_bodies) remove(world, body.id);
    forget();
}

void Bodies::follow(PhysicsWorld& world, glm::vec2 boat, float level) {
    if (m_stacks.empty()) buildStacks();
    if (glm::distance(boat, m_around) < boatStep) return;
    m_around = boat;
    std::erase_if(m_bodies, [&](const Body& body) {
        if (glm::distance(boat, body.at) < body.reach + boatReach + boatStep) return false;
        remove(world, body.id);
        return true;
    });
    const float side = m_flora->squareSide();
    const glm::ivec2 from = glm::floor((boat - boatReach - 24.f - glm::vec2(m_flora->west, m_flora->north)) / side);
    const glm::ivec2 to = glm::floor((boat + boatReach + 24.f - glm::vec2(m_flora->west, m_flora->north)) / side);
    const auto add = [&](const JPH::ShapeRefC& shape, glm::vec3 at, float yaw, std::uint32_t record, float reach) {
        const JPH::BodyCreationSettings body(shape, JPH::RVec3(at.x, level + at.y, at.z),
                                             JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw), JPH::EMotionType::Static,
                                             PhysicsLayers::kStatic);
        const auto id = world.bodies().CreateAndAddBody(body, JPH::EActivation::DontActivate);
        if (!id.IsInvalid()) m_bodies.push_back({record, id, {at.x, at.z}, reach});
    };
    for (int z = from.y; z <= to.y; ++z)
        for (int x = from.x; x <= to.x; ++x)
            for (const auto& record : m_flora->square(x, z)) {
                const auto plant = m_flora->plant(record);
                const auto& model = m_flora->models[plant.model];
                const auto& solid = m_solids[plant.model];
                const float reach = model.reach * plant.wide;
                if (glm::distance(boat, plant.at) > boatReach + reach) continue;
                const auto number = std::uint32_t(&record - m_flora->records.data());
                if (std::ranges::find(m_bodies, number, &Body::record) != m_bodies.end()) continue;
                if (!model.landmark() && m_survey->height(plant.at) > shoreTop) continue;
                const glm::mat4 pose = standing(*m_survey, model, plant).pose(plant);
                const glm::vec3 foot(pose[3]);
                if (model.rock()) {
                    if (solid.points.empty() || model.height * plant.tall < .35f) continue;
                    if (model.landmark()) {
                        if (const auto& stack = m_stacks[plant.model])
                            add(new JPH::ScaledShape(stack, JPH::Vec3::sReplicate(plant.size)), foot, plant.yaw, number, reach);
                        continue;
                    }
                    JPH::Array<JPH::Vec3> hull;
                    const std::size_t step = std::max<std::size_t>(1, solid.points.size() / 96);
                    for (std::size_t k = 0; k < solid.points.size(); k += step) {
                        const glm::vec3 p = glm::vec3(pose * glm::vec4(solid.points[k], 1)) - foot;
                        hull.push_back({p.x, p.y, p.z});
                    }
                    if (auto shape = JPH::ConvexHullShapeSettings(hull).Create(); shape.IsValid()) add(shape.Get(), foot, 0, number, reach);
                    continue;
                }
                const float radius = solid.girth * plant.wide;
                if (radius < thinnest || model.height * plant.tall < 1.6f) continue;
                const glm::vec3 stem(pose * glm::vec4(solid.stem.x, 0, solid.stem.y, 1));
                const float half = .5f * std::min(.6f * model.height * plant.tall + 1.f, 6.f);
                add(new JPH::CylinderShape(half, radius, std::min(.04f, .5f * radius)), stem + glm::vec3(0, half - 1.f, 0),
                    0, number, reach);
            }
}

bool Bodies::strikes(const glm::mat4& aircraft, const Yard& yard, const Docks& docks, const Ships& ships) const {
    const glm::vec3 at(aircraft[3]);
    // The tallest mast is 36 m, the highest trees 30 m and the highest stack 16 m. A crane of the port stands far above that.
    const float tallest = std::max(60.f, docks.top({at.x, at.z}) + 8.f);
    if (at.y > std::max(m_survey->height({at.x, at.z}), 0.f) + tallest) return false;
    // Nose, cabin, tail, wings and the ends of both floats of the Cay 172, from its floats' waterline.
    constexpr std::array<glm::vec3, 11> parts{{{0, 1.5f, 2.6f},
                                               {0, 1.5f, 0},
                                               {0, 1.7f, -4.6f},
                                               {5.35f, 2.38f, .2f},
                                               {-5.35f, 2.38f, .2f},
                                               {2.7f, 2.38f, .2f},
                                               {-2.7f, 2.38f, .2f},
                                               {1.08f, .1f, 1.6f},
                                               {-1.08f, .1f, 1.6f},
                                               {1.08f, .2f, -1.9f},
                                               {-1.08f, .2f, -1.9f}}};
    std::array<glm::vec3, parts.size()> points;
    for (std::size_t k = 0; k < parts.size(); ++k) points[k] = glm::vec3(aircraft * glm::vec4(parts[k], 1));
    for (const auto& p : points)
        if (yard.hits(p) || docks.hits(p) || ships.hits(p) || Summits::hits(p)) return true;
    const float side = m_flora->squareSide(), around = 24.f;
    const glm::vec2 here(at.x, at.z), origin(m_flora->west, m_flora->north);
    const glm::ivec2 from = glm::floor((here - around - origin) / side), to = glm::floor((here + around - origin) / side);
    for (int z = from.y; z <= to.y; ++z)
        for (int x = from.x; x <= to.x; ++x)
            for (const auto& record : m_flora->square(x, z)) {
                const auto plant = m_flora->plant(record);
                const auto& model = m_flora->models[plant.model];
                const auto& solid = m_solids[plant.model];
                const float height = model.height * plant.tall;
                if (glm::distance(here, plant.at) > model.reach * plant.wide + 6.f) continue;
                if (height < (model.rock() ? .5f : 2.5f)) continue;
                const auto stance = standing(*m_survey, model, plant);
                if (at.y - 2.f > stance.foot.y + height + 3.f) continue;
                const glm::mat4 pose = stance.pose(plant);
                if (model.rock()) {
                    const glm::mat4 back = glm::inverse(pose);
                    for (const auto& p : points) {
                        const glm::vec3 q(back * glm::vec4(p, 1));
                        if (q.y < solid.top({q.x, q.z})) return true;
                    }
                    continue;
                }
                const glm::vec3 crown(pose * glm::vec4(solid.crown, 1)), stem(pose * glm::vec4(solid.stem.x, 0, solid.stem.y, 1));
                // The outermost twigs give way.
                const glm::vec2 spread = glm::max(.82f * glm::vec2(plant.wide, plant.tall) * solid.spread, glm::vec2(.05f));
                const float trunk = solid.girth * plant.wide;
                for (const auto& p : points) {
                    const glm::vec3 q = (p - crown) / glm::vec3(spread.x, spread.y, spread.x);
                    if (glm::dot(q, q) < 1.f) return true;
                    if (trunk > thinnest && p.y < crown.y && glm::distance(glm::vec2(p.x, p.z), {stem.x, stem.z}) < trunk + .15f)
                        return true;
                }
            }
    return false;
}

} // namespace demo::bay
