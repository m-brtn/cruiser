#include "BoatWater.h"

#include <iostream>
#include <string_view>

namespace {
using namespace demo::boatwater;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// As the shader reads it back (packedSea in BoatWater.hlsli).
glm::vec3 unpacked(float v) {
    const auto u = unsigned(std::round(v));
    const glm::vec3 c(float((u >> 12) & 63u) / 63.f, float((u >> 6) & 63u) / 63.f, float(u & 63u) / 63.f);
    return c * c;
}

Coat sail(Coat coat, float seconds, float speed, float sea, float rain, float hz) {
    for (int i = 0; i < int(seconds * hz); ++i) coat.update(1.f / hz, speed, sea, rain);
    return coat;
}
} // namespace

int main() {
    // The names of Saltwind's finishes. A new one that lands in the wrong group shows here first.
    check(kind("Cruiser / Gelcoat") == Beads, "gelcoat beads");
    check(kind("Cruiser / Stainless") == Beads, "steel beads");
    check(kind("Tiki / Varnished teak") == Beads, "varnish beads");
    check(kind("Cruiser / Teak") == Soaks, "teak soaks");
    check(kind("Sloop / Mainsail") == Soaks, "sailcloth soaks");
    check(kind("marine vinyl") == Film, "vinyl carries a film");
    check(kind("Helm / Graphics") == Dry, "the dials stay dry");
    check(kind("Cruiser / Lounge display") == Dry, "the plotter stays dry");
    check(kind("Cruiser / Pointer") == Dry, "what lies behind glass stays dry");

    // Each boat by the path of her model.
    check(hull("vessels/jet-190-lod2.qmodel").half < 3.f, "the Jet 190 is a small boat");
    check(hull("vessels/sloop-22-lod0.qmodel").waterline > 1.5f, "the origin of Mistral is her keel");
    check(hull("vessels/pilot-boat-deck-lod0.qmodel").half == pilot.half, "the Pilot's deck has her size");

    // The light in a cabin shares the vector.
    MaterialDesc m;
    m.params[2].y = .4f;
    reach(m, angler);
    check(m.params[2].y == .4f && m.params[2].x == angler.half, "the reach keeps the cabin's roof");

    // Glass is told by its blend, not by the alpha of a texture or a colour.
    const SurfaceId surface{1, 1};
    MaterialDesc paint, pane;
    paint.baseColor.a = .9f;
    finish(paint, surface, bowrider, "Spark / Gelcoat");
    pane.blend = quench::render::BlendMode::AlphaBlend;
    finish(pane, surface, bowrider, "Cruiser / Screen");
    check(paint.surface == surface && paint.params[1].x == float(Beads), "paint stays paint", paint.params[1].x);
    check(pane.surface == surface && pane.params[1].x == paneCode, "a blended finish is a pane", pane.params[1].x);

    // The sea's colour survives the trip through one number, and stays exact as a float.
    for (const glm::vec3 c : {glm::vec3(0), glm::vec3(1), glm::vec3(.02f, .31f, .44f), glm::vec3(.6f, .01f, .9f)}) {
        const float v = packed(c);
        check(v == std::round(v) && v < 262144.f, "a whole number below 2^18", v);
        check(glm::length(unpacked(v) - c) < .03f, "the colour comes back", glm::length(unpacked(v) - c));
    }

    // A dry boat at rest stays dry. Under way she is wet within seconds, at every frame rate, also slowly.
    check(sail({}, 30, 0, .5f, 0, 60).wet == 0.f, "a boat at rest throws no spray");
    const float fast = sail({}, 12, 14, .5f, 0, 60).wet;
    check(fast > .6f && fast < 1.f, "wet at speed", fast);
    check(std::abs(sail({}, 12, 14, .5f, 0, 240).wet - fast) < .01f, "the frame rate does not matter");
    const float slow = sail({}, 15, 5, .1f, 0, 120).wet;
    check(slow > .05f && slow < .35f, "a little wet at low speed", slow);
    check(sail({}, 12, 14, 1.5f, 0, 60).wet > fast, "a rough sea wets her more");

    // She dries in minutes, and the drops stand still while she does.
    const Coat wet = sail({}, 12, 14, .5f, 0, 60);
    const Coat later = sail(wet, 60, 0, .5f, 0, 60);
    check(later.wet < wet.wet && later.wet > .4f * wet.wet, "half dry after a minute", later.wet);
    check(later.clock == wet.clock, "the drops stand still in dry air", later.clock - wet.clock);
    check(sail(wet, 900, 0, .5f, 0, 60).wet == 0.f, "dry after a quarter of an hour");

    // Rain replaces the drops of a moored boat too. The rest of the rain is the shader's.
    const Coat rained = sail({}, 10, 0, .1f, 1, 60);
    check(rained.clock > 1.f && rained.wet == 0.f, "rain runs the clock", rained.clock);

    if (!failures) std::cout << "boat water: ok\n";
    return failures ? 1 : 0;
}
