#pragma once

#include "BoatBuilder.h"

#include <vector>

namespace demo {

// Anchored boats, bow toward -Z. Each type is uploaded once. Finish codes in
// vertex alpha let the navigation lenses and the wheelhouse share the hull draw.
struct HarbourBoat : private BoatBuilder {
    enum Type { Pilot, Angler, Yacht };
    static constexpr V anglerStation{.214f, 1.338f, .327f}; // Saltwind Angler helm datum
    static constexpr V pilotStation{0, 1.611f, -.336f}, pilotBridge{0, 3.620f, .978f};
    // Above the driver headrests, below the overhead and ahead of the mast.
    static constexpr V pilotOverview{0, 2.204f, .779f}, bridgeOverview{0, 4.478f, 2.095f};
    Mesh mesh, panes, trim, sole;
    std::vector<V> helmStations;
    const Type type;
    const float half, beam, freeboard;
    struct UnderwaterLamp {
        V position, direction;
        bool stern;
    };
    static constexpr V gauge(int index) { return {index ? .281f : .135f, .064f, .052f}; }
    // Saltwind builds the hand upright. Zero lies 135 degrees to the left.
    static float tachAngle(float crank) { return glm::radians(135.f - 270.f * std::clamp(crank / 3000.f, 0.f, 1.f)); }
    static constexpr int washCount = 12;
    static const std::array<UnderwaterLamp, washCount>& underwaterLamps();
    static constexpr V sternLamp() { return {0, 5.86f, 15.88f}; }
    static constexpr V downlight(float side) { return {side * 1.502f, 4.038f, 13.14f}; }
    static constexpr V deckLamp(Type type) { return type == Pilot ? V(0, 2.398f, 1.218f) : V(0, 2.37f, 0.99f); }
    explicit HarbourBoat(Type kind)
        : type(kind), half(kind == Yacht   ? 20.f
                           : kind == Pilot ? 5.85f
                                           : 4.29f),
          beam(kind == Yacht   ? 4.16f
               : kind == Pilot ? 2.194f
                               : 1.39f),
          freeboard(kind == Yacht   ? 2.89f
                    : kind == Pilot ? 1.107f
                                    : 0.937f) {
        if (type == Yacht)
            yacht();
        else if (type == Pilot)
            helmStations = {pilotStation, pilotBridge};
        else
            helmStations.push_back(anglerStation);
        for (Mesh* part : {&mesh, &trim, &sole})
            for (auto& v : part->vertices)
                if (v.color.a == 0.f)
                    // Exterior only. Match the launch's signed side coordinates.
                    v.uv = {v.position.z, std::copysign(8.f + v.position.y, v.position.x)};
                else if (v.color.a == reedCode)
                    v.uv = {v.position.z + v.position.x, v.position.y};
                else if (v.color.a > 0.75f || v.color.a == liningCode)
                    v.uv = {v.position.z, v.position.x};
                else if (v.color.a == bulkheadCode)
                    v.uv = {v.position.z, v.position.y};
                else if (v.color.a < 0.25f || v.color.a > 0.5f)
                    v.uv = {v.position.z + 0.46f * v.position.x, v.position.y + 0.37f * v.position.x};
    }

private:
    static constexpr V white{0.855f, 0.837f, 0.766f}, rail{0.514f, 0.559f, 0.574f}, rubber{0.017f, 0.021f, 0.024f},
        red{0.346f, 0.051f, 0.034f}, sea{0.049f, 0.472f, 0.485f}, teak{0.382f, 0.216f, 0.108f},
        smoke{0.022f, 0.056f, 0.075f}, up{0, 1, 0}, across{1, 0, 0}, aft{0, 0, 1};
    enum Finish {
        Paint,
        Steel,
        Glass,
        Cabin,
        Canvas,
        Lens,
        Deck,
        Pool,
        Topsides,
        Lining,
        Joinery,
        SunDeck,
        Bulkhead,
        FlutedOak,
        Quartz
    };
    static constexpr float liningCode = 0.59f, bulkheadCode = 0.09375f, reedCode = 0.802f;
    // Keep fine fittings shared by both yachts and independently culled. Switch
    // destinations only between finished batches, so vertex codes stay local.
    template <class Make>
    void closeDetail(Make make) {
        std::swap(mesh, trim);
        next = mesh.vertices.size();
        make();
        std::swap(mesh, trim);
        next = mesh.vertices.size();
    }
    std::size_t next = 0;
    void finish(Finish f) {
        // Split the paint interval so only the exterior picks up wave caustics.
        // The lining shares canvas shading, joinery shares teak.
        float code = (float(f) + 0.5f) / 8.f;
        if (f == Topsides) code = 0.f;
        if (f == Lining) code = liningCode;
        if (f == SunDeck) code = 0.78f;
        if (f == FlutedOak) code = reedCode;
        if (f == Quartz) code = 0.045f;
        if (f == Bulkhead) code = bulkheadCode;
        if (f == Joinery) code = 0.86f;
        while (next < mesh.vertices.size()) mesh.vertices[next++].color.a = code;
    }
    void block(V at, V extent, V c, Finish f = Paint, float r = 0.f) {
        if (r > 0)
            roundPart(mesh, at, extent, r, c);
        else
            solid(mesh, at, extent, c);
        finish(f);
    }
    void bar(V a, V b, float r, V c = rail, Finish f = Steel) {
        tube(mesh, c, r, 1, [=](float t) { return glm::mix(a, b, t); }, std::abs(a.y - b.y) > 0.01f ? across : up);
        finish(f);
    }
    void globe(V p, V size, V c, Finish f = Paint) {
        patch(mesh, c, 16, 9, [=](float u, float v) {
            const float a = -u * 2 * pi, b = (v - 0.5f) * pi;
            return p + size * V(std::cos(a) * std::cos(b), std::sin(b), std::sin(a) * std::cos(b));
        });
        finish(f);
    }
    void cable(V p, V q, int count, float h, float r) {
        for (int i = 0; i <= count; ++i) {
            const V a = glm::mix(p, q, float(i) / count);
            bar(a, a + up * h, r);
        }
        for (float t : {0.49f, 1.f}) bar(p + up * h * t, q + up * h * t, r);
    }

    void throughHull(V centre, V out, float r) {
        bezel(mesh, centre, out, r, rail, false);
        finish(Steel);
        bezel(mesh, centre, out, r, rubber, true);
        finish(Glass);
    }
    // Horizontal sections have a long elliptical stem and a much tighter
    // radius at the transom. The fillets turn onto both faces of each deck.
    struct Plan {
        float w, front, back, nose, tail;
        V rim(float t, float y, float inset = 0) const {
            const float mid = (front + back) * 0.5f;
            // Flat topsides between the ends. Parameterize by perimeter
            // quarters so that a long straight side never starves the corners.
            const float f = t * 8.f;
            const int j = std::min(7, int(f));
            const float u = f - j;
            const float r = w - inset;
            const float a0 = u * 0.5f * pi;
            switch (j) {
            case 0: return {r, y, glm::mix(mid, back - tail, u)};
            case 1: return {r * std::cos(a0), y, back - tail + (tail - inset) * std::sin(a0)};
            case 2: return {-r * std::sin(a0), y, back - tail + (tail - inset) * std::cos(a0)};
            case 3: return {-r, y, glm::mix(back - tail, mid, u)};
            case 4: return {-r, y, glm::mix(mid, front + nose, u)};
            case 5: return {-r * std::cos(a0), y, front + nose - (nose - inset) * std::sin(a0)};
            case 6: return {r * std::sin(a0), y, front + nose - (nose - inset) * std::cos(a0)};
            default: return {r, y, glm::mix(front + nose, mid, u)};
            }
        }
    };
    void slab(Plan plan, float bottom, float top, V tint, Finish f = Paint) {
        const float r = std::min(0.117f, (top - bottom) * 0.33f);
        patch(mesh, tint, 6, 56, [&](float u, float v) {
            const float a = std::clamp((u - 0.5f) * 1.5f, -0.5f, 0.5f) * pi;
            const float q = glm::smoothstep(0.3334f, 0.6666f, u);
            return plan.rim(v, glm::mix(bottom + r, top - r, q) + r * std::sin(a), r * (1 - std::cos(a)));
        });
        for (float sign : {-1.f, 1.f}) {
            const auto first = mesh.vertices.size();
            patch(mesh, tint, 1, 56, [&](float u, float v) {
                const float y = sign > 0 ? top : bottom;
                return glm::mix(V(0, y, (plan.back + plan.front) * 0.5f), plan.rim(sign > 0 ? 1 - v : v, y, r), u);
            });
            for (auto i = first; i < mesh.vertices.size(); ++i) mesh.vertices[i].normal = sign * up;
        }
        finish(f);
    }

    void yacht();
    void transom();
    void salon();
    void bridge();
    void terraces();
    void loungeBar();
    void terraceSteps();
    void upholstered(V centre, V half, float radius, V cloth);
    void sunFrame(V base, V back);
    void pillow(V centre, V back, V colour, float roll, float tilt, float seed, float seat);
    void refreshmentTray(V centre);
    void foredeck();
    void dining(V centre, float width, float depth, bool chairs);
};
} // namespace demo
