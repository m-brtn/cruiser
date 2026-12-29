#include "BoatWater.h"
#include "Gloss.h"
#include "Livery.h"
#include "PilotSurfaces.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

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

int main(int argc, char** argv) {
    // The names of Saltwind's finishes. A new one that lands in the wrong group shows here first.
    check(kind("Cruiser / Gelcoat") == Beads, "gelcoat beads");
    check(kind("Cruiser / Stainless") == Beads, "steel beads");
    check(kind("Tiki / Varnished teak") == Beads, "varnish beads");
    check(kind("Cruiser / Teak") == Soaks, "teak soaks");
    check(kind("Sloop / Mainsail") == Soaks, "sailcloth soaks");
    check(kind("marine vinyl") == Film, "vinyl carries a film");
    check(kind("Helm / Graphics") == Dry, "the dials stay dry");
    check(kind("Helm / Binnacle") == Dry, "Angler's overhead handset and cable stay dry");
    check(kind("Cruiser / Lounge display") == Dry, "the plotter stays dry");
    check(kind("Cruiser / Pointer") == Dry, "what lies behind glass stays dry");

    check(kind("Cruiser / Squall collar") == Beads && kind("Cruiser / Squall livery film") == Beads, "her tube beads");
    check(kind("Cruiser / Squall chafe") == Film && kind("Cruiser / Squall covers") == Film, "rubber and seats a film");
    check(kind("Cruiser / Squall display") == Dry && kind("Cruiser / Squall dials") == Dry, "her helm stays dry");
    check(kind("Cruiser / Squall cabin") == Dry, "no rain falls under her roof");
    check(kind("Cruiser / Saltwind 400 Enamel") == Beads, "the cowls bead");

    // All Squall finishes share the rigid sides and their inlaid name. Both rubber finishes keep the factory maps.
    constexpr auto squall = "vessels/squall-33-hull-lod0.qmodel";
    using demo::ShowModel;
    using demo::livery::finish;
    check(finish(squall, "Cruiser / Gelcoat") == ShowModel::Squall &&
              finish(squall, "Cruiser / Squall livery") == ShowModel::Squall,
          "the alternate finishes follow the house sides");
    check(demo::livery::count(ShowModel::Squall) == 4, "the selector offers Ivory, Sprint, Apex and Mint");
    for (auto name : {"Cruiser / Squall collar", "Cruiser / Squall chafe", "Cruiser / Squall livery film",
                      "Cruiser / Squall stencil"})
        check(finish(squall, name) == ShowModel::Count, name);
    check(finish("vessels/squall-33-door-lod0.qmodel", "Cruiser / Gelcoat") == ShowModel::Count,
          "the cabin door stays in its own finish");

    check(kind("Pilot / Deck grip") == Film && kind("Pilot / Boarding deck") == Film &&
              kind("Pilot / Cabin sole") == Dry,
          "Pilot working deck takes spray, the laid cabin sole stays dry");
    for (auto name : {"Pilot / Cabin sole", "Pilot / Cabin vinyl", "Pilot / Cabin upholstery",
                      "Pilot / Cabin belts", "Pilot / Cabin rubber", "Pilot / Cabin stainless"})
        check(kind(name) == Dry && demo::gloss::indoors(name), "Pilot sheltered fittings stay dry and free of sea light");
    check(kind("Pilot / Bridge vinyl") == Film && kind("Pilot / Bridge upholstery") == Film &&
              kind("Pilot / Bridge belts") == Soaks && !demo::gloss::indoors("Pilot / Bridge vinyl"),
          "the flybridge upholstery and webbing take spray");
    check(kind("Pilot / Bridge trim") == Film && kind("Cruiser / Radar") == Beads && kind("yacht rails") == Beads,
          "the pad of the open console, a radar antenna and the rails of the yacht lie in the rain");
    demo::boatwater::Coat sheltered;
    sheltered.wet = .8f;
    sheltered.soaked = .5f;
    check(sheltered.rainOnly().wet == 0.f && sheltered.rainOnly().soaked == .5f, "rain alone leaves the spray out");
    MaterialDesc shelfInside, deckOutside;
    demo::boatwater::finish(shelfInside, SurfaceId{1, 1}, demo::boatwater::pilot, "Pilot / Console");
    demo::boatwater::finish(deckOutside, SurfaceId{1, 1}, demo::boatwater::pilot, "Pilot / Deck grip");
    check(shelfInside.wetness == 0.f && shelfInside.snow == 0.f && deckOutside.wetness == 1.f && deckOutside.snow == 1.f,
          "neither rain nor snow lies on what stands inside");
    check(kind("Cruiser / Cordage") == Soaks &&
              finish("vessels/pilot-boat-deck-lod0.qmodel", "Cruiser / Cordage") == ShowModel::Count,
          "Pilot grablines and raft lashings take water and retain their own colour");
    check(kind("Pilot / Fender") == Film && kind("Pilot / Belting") == Film &&
              kind("Pilot / Lettering") == Beads && kind("Cruiser / Work paint") == Beads,
          "Pilot rubber, house print and hull paint");
    check(kind("Pilot / Lining") == Dry && kind("Pilot / Screen") == Dry && kind("Pilot / Fascia") == Dry &&
              kind("Pilot / Pointer") == Dry && kind("Pilot / Radio") == Dry &&
              kind("Pilot / Dial glass") == Dry && kind("Pilot / Console") == Dry, "Pilot protected equipment");
    constexpr auto launch = "vessels/pilot-boat-lod3.qmodel";
    check(finish(launch, "Pilot / Boarding deck") == ShowModel::Count,
          "the anti-slip working lanes keep their green safety stripes");
    check(finish(launch, "Pilot / Belting") == ShowModel::Count &&
              finish(launch, "Cruiser / Cordage") == ShowModel::Count, "Shoulder guard and ties stay unpainted");
    check(finish(launch, "Cruiser / Work paint") == ShowModel::Pilot &&
              finish("vessels/pilot-boat-deck-lod3.qmodel", "Pilot / Landing") == ShowModel::Pilot &&
              finish("vessels/pilot-boat-deck-lod3.qmodel", "Pilot / Waterway") == ShowModel::Pilot &&
              finish("vessels/pilot-boat-deck-lod3.qmodel", "Pilot / Coaming") == ShowModel::Pilot,
          "the sides and roof take the same choice at a distance");
    check(finish("vessels/pilot-boat-deck-lod0.qmodel", "Pilot / Lettering") == ShowModel::Count,
          "the black lettering on the white house is common to all Pilot colours");
    // The slot and the chart must agree for both render paths. Verify that only
    // the three red finishes accept the selection and all printed surfaces keep their relief.
    namespace kit = demo::pilotfinish;
    struct DryFinish {
        float roughness{}, metallic{};
        std::array<std::string_view, 4> textures{};
    };
    DryFinish rail{.18f, .85f};
    kit::polished(rail, std::string_view{});
    check(rail.roughness == .18f && rail.metallic == .85f, "steel without a map keeps the mesh finish");
    const std::string_view stainless = "materials/cruiser_stainless_mr.ktx2";
    kit::polished(rail, stainless);
    check(rail.roughness == 1.f && rail.metallic == 1.f && rail.textures[1] == stainless,
          "the rail takes roughness and metallic from the map once");
    for (const auto& spec : kit::finishes) {
        const auto name = spec.name;
        check(kit::find(name) == &spec, name);
        const auto expected = name == "Pilot / Lashing" ? Soaks :
            name == "Pilot / Landing" || name == "Pilot / Deck grip" ? Film : Beads;
        check(kind(name) == expected, name);
        const auto painted = name == "Pilot / Coaming" || name == "Pilot / Landing" || name == "Pilot / Waterway";
        check(finish("vessels/pilot-boat-deck-lod0.qmodel", name) ==
              (painted ? ShowModel::Pilot : ShowModel::Count), name);
        DryFinish dry;
        dry.textures[3] = "livery";
        spec.bind(dry, [](auto tile, auto j) { return kit::charts[tile][j]; });
        const float minimum = name == "Pilot / Waterway" || name == "Pilot / Landing" ? .2f : .35f;
        check(dry.roughness > minimum && dry.roughness < .85f && dry.textures[0].ends_with(".ktx2") &&
              dry.textures[2].ends_with("_n.ktx2") && dry.textures[3] == "livery", name);
        if (name == "Pilot / Waterway") check(spec.tile == kit::Laminate && dry.roughness < .32f, name);
        if (name == "Pilot / Landing")
            check(spec.tile == kit::Grit && dry.roughness > .22f && dry.roughness < .26f, name);
        check((spec.tile == kit::Grit) == dry.textures[1].empty(), name);
        if (spec.tile != kit::Grit) check(dry.textures[1].ends_with("_mr.ktx2"), name);
        if (name == "Pilot / Brushed") check(dry.metallic > .8f, name);
        if (name == "Pilot / Buoy") check(dry.metallic == 0.f && dry.roughness > .5f, name);
    }
    for (auto name : {"Cruiser / Enamel", "Cruiser / Topsides", "Cruiser / Lens", "Cruiser / Smoke"})
        check(finish(launch, name) == ShowModel::Count, name);
    check(demo::livery::count(ShowModel::Pilot) == 5, "Pilot offers two original finishes and three service colours");
    for (int i = 2; i < 5; ++i) {
        const auto& paint = demo::livery::finishes[int(ShowModel::Pilot)][i];
        check(paint.sheet == demo::livery::pilotPaint && paint.extraSwatch == 15 + i,
              "the three service colours use the last swatches and share one sheet");
    }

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
    auto acrylic = demo::gloss::pilotPane(demo::gloss::PilotGlass::Deflector);
    auto wheelhouse = demo::gloss::pilotPane(demo::gloss::PilotGlass::Wheelhouse);
    auto hatch = demo::gloss::pilotPane(demo::gloss::PilotGlass::Hatch);
    check(acrylic.baseColor.a > .07f && acrylic.baseColor.a < .09f && acrylic.baseColor.a < wheelhouse.baseColor.a,
          "the flybridge deflector transmits more light than the tinted cabin windows");
    check(hatch.baseColor.a > wheelhouse.baseColor.a && hatch.baseColor.a < .65f,
          "the foredeck hatch has smoked acrylic");
    for (auto window : {acrylic, wheelhouse, hatch}) {
        finish(window, surface, pilot);
        check(window.surface == surface && window.params[1].x == paneCode && window.params[2].x == pilot.half,
              "both Pilot stations use the shared glass water shader in the hull frame");
    }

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
    check(later.wet < wet.wet && later.wet > .7f * wet.wet, "still wet after a minute", later.wet);
    check(later.clock == wet.clock, "the drops stand still in dry air", later.clock - wet.clock);
    check(sail(wet, 600, 0, .5f, 0, 60).wet < .1f, "nearly dry after ten");
    check(sail(wet, 1800, 0, .5f, 0, 60).wet == 0.f, "dry after half an hour");
    Coat over;
    over.flood(1.6f);
    check(over.wet == 1.f, "a sea over the bow wets all of her", over.wet);

    // Rain replaces the drops of a moored boat too. The rest of the rain is the shader's.
    const Coat rained = sail({}, 10, 0, .1f, 1, 60);
    check(rained.clock > 1.f && rained.wet == 0.f, "rain runs the clock", rained.clock);

    // Where it rains in passing showers, a boat has rain of her own: she takes it along and dries beyond the shower.
    check(Coat{}.custom().y == 0.f && wet.custom().y == wet.wet, "without it the vector holds the spray alone");
    const auto shower = [](Coat coat, float seconds, float rain) {
        for (int i = 0; i < int(seconds * 30); ++i) coat.rained(1.f / 30, rain);
        return coat;
    };
    const Coat soaked = shower({}, 40, .8f);
    check(soaked.soaked > .85f, "covered within a minute", soaked.soaked);
    check(shower({}, 40, .05f).soaked < .4f, "a drizzle wets her little", shower({}, 40, .05f).soaked);
    const Coat drying = shower(soaked, 60, 0);
    check(drying.soaked > .4f && drying.soaked < .7f, "half dry after a minute in the sun", drying.soaked);
    check(shower(soaked, 700, 0).soaked == 0.f, "then dry", shower(soaked, 700, 0).soaked);
    // As the shader takes them apart (boatWet in BoatWater.hlsli).
    for (const float spray : {0.f, .37f, 1.f}) {
        Coat both = drying;
        both.wet = spray;
        const float y = both.custom().y, whole = std::floor(y / 2.f);
        check(std::abs(y - 2.f * whole - spray) < 1e-4f, "the spray comes back", y);
        check(std::abs((whole - 1.f) / 255.f - both.soaked) < .003f, "so does the rain", whole);
    }

    // The seas ride on the heading and the switches of the lamps, which come back untouched (boatSeas in
    // BoatWater.hlsli).
    Seas seas;
    const glm::vec4 lamps(.9996f, .5f, 7.f, 1027.f);
    const glm::vec4 calm = seas.over(lamps, 100.);
    check(unsigned(calm.x) == 128u && calm.w == lamps.w, "without a sea there is only the air", calm.x);
    seas.air = 17.3f;
    seas.strike(100.05, .5f);
    seas.strike(100.2, .6f);
    check(seas.last.size(100.3) == 2u && seas.before.size(100.3) == 0u, "one blow is one sea", seas.last.mm);
    seas.strike(102.71, 2.f);
    const glm::vec4 packed = seas.over(lamps, 103.);
    const auto x = unsigned(packed.x), w = unsigned(packed.w + .5f);
    const auto age = [](unsigned step) { return std::fmod(103. - .2 * step + 640., 6.4); };
    check(std::abs(packed.x - float(x) - .998f) < 1e-3f, "the heading comes back", packed.x);
    check((w & 2047u) == 1027u && packed.y == lamps.y && packed.z == lamps.z, "so do the lamps", w);
    check(((x >> 5) & 3u) == 3u && std::abs(age(x & 31u) - .4) < .11, "the last sea", age(x & 31u));
    check((((w >> 11) >> 5) & 3u) == 2u && std::abs(age((w >> 11) & 31u) - 3.) < .11, "the one before",
          age((w >> 11) & 31u));
    check(x >> 7 == 17u, "the air that drives them", x >> 7);
    check(seas.over(lamps, 110.).w == lamps.w, "they run off");
    // An open gate rides above them, and a sea keeps its size and its age beside it.
    for (const auto& [share, step] : {std::pair{0.f, 0u}, {.3f, 1u}, {.6f, 2u}, {1.f, 3u}}) {
        seas.gate = share;
        const glm::vec4 open = seas.over(lamps, 103.);
        const auto g = unsigned(open.w + .5f);
        check(g >> 18 == step && (g & 0x3ffffu) == w && open.x == packed.x, "the gate comes back", g >> 18);
        check(unsigned(Seas::single(seas.apart(103.))) == unsigned(packed.x) + 4096u * (g >> 11), "in one number too");
    }
    seas.gate = 0.f;
    // Whole centimetres of the wheelhouse survive as floats.
    const Cabin house = cabin("vessels/squall-33-hull-lod0.qmodel");
    const glm::vec3 box = house.packed();
    check(house.half > 0.f && cabin("vessels/bowrider-hull-lod0.qmodel").half == 0.f, "a parked launch has none");
    // The open boats with a gate are told apart by a number below that of the Sport Cruiser (hull.hlsl).
    check(sportHouse.packed().x == -1.f && cabin("vessels/jet-190-hull-lod0.qmodel").packed().x == -2.f &&
              launchScreen.packed().x == -3.f && cabin("vessels/jet-190-wheel-lod0.qmodel").open == 1,
          "the screen of an open boat");
    check(galeHouse.packed().x == -4.f, "the wheelhouse of Gale 38", galeHouse.packed().x);
    // The white gelcoat keeps its own shader and learns only whose house it is. Another shader's numbers stay as they are.
    for (const float code : {gelcoatCode, -7.f}) {
        MaterialDesc gelcoat;
        gelcoat.surface = {2, 1};
        gelcoat.params[1] = glm::vec4(code, .25f, 0.f, 0.f);
        finish(gelcoat, SurfaceId{1, 1}, pilot, "Pilot / Gelcoat", galeHouse);
        check(gelcoat.params[1].y == (code == gelcoatCode ? -4.f : .25f) && gelcoat.surface == SurfaceId{2, 1},
              "the gelcoat knows her house", gelcoat.params[1].y);
    }
    // The console of the Angler shelters her helm, in the same frame as her hull, and it survives the packing too.
    const Cabin console = cabin("vessels/angler-deck-lod0.qmodel");
    const Hull deck = hull("vessels/angler-deck-lod2.qmodel"), drive = hull("vessels/angler-drive-lod0.qmodel");
    check(console.half > .6f && console.half < .75f && console.foot < deck.middle, "her console", console.half);
    check(deck.waterline == .914f && drive.waterline == .731f && drive.middle < deck.middle - 4.f,
          "her engines have an origin of their own", drive.middle);
    check(unsigned(console.packed().x) > 0u && cabin("vessels/angler-drive-lod0.qmodel").half == 0.f,
          "only the deck has it");
    // For the finishes that the harbour's shader draws: the same numbers without the heading and the lamps.
    seas.strike(200., 2.f);
    const glm::vec2 apart = seas.apart(200.4);
    const glm::vec4 joined = seas.over(glm::vec4(.5f, 0, 0, 3.f), 200.4);
    check(unsigned(apart.x) == unsigned(joined.x) && unsigned(apart.y + .5f) >> 11 == unsigned(joined.w + .5f) >> 11,
          "a sea rides in a material as well", apart.x);
    const auto bx = unsigned(box.x), bz = unsigned(box.z);
    check(std::abs(.01f * float(bx & 4095u) - 20.48f - house.foot) < .006f &&
              std::abs(.01f * float(bx >> 12) - house.sill) < .006f &&
              std::abs(.01f * float(bz & 1023u) - house.half) < .006f &&
              std::abs(.01f * float(bz >> 10) - house.top) < .006f,
          "her wheelhouse comes back");

    // The light of the waves stays outside her gunwale. The shader finds her row by half her length.
    std::vector<float> rows;
    std::ifstream table(argc > 1 ? argv[1] : "shaders/WaveLight.hlsli");
    for (std::string line; std::getline(table, line);) {
        float half = 0, bow = 0, stern = 0, house = 0;
        if (std::sscanf(line.c_str(), " float4(%f,%f,%f,%f),", &half, &bow, &stern, &house) != 4) continue;
        rows.push_back(half);
        check(bow > -1.45f * half && stern < 1.45f * half && stern > bow && house > .5f, "a row of the gunwales", half);
    }
    check(rows.size() == 8, "the boats with a gunwale", double(rows.size()));
    for (const char* boat : {"jet-190-hull", "bowrider-hull", "angler-deck", "sport-cruiser-shell", "squall-33-hull",
                             "sloop-22", "thunder-hull", "pilot-boat"}) {
        int found = 0;
        for (const float half : rows) found += std::abs(half - hull(std::string("vessels/") + boat).half) < .004f;
        check(found == 1, boat, found);
    }
    // What lies behind glass has the engine's own shader, which knows no gunwale.
    quench::render::MaterialDesc dial{.name = "Cruiser / Jet instruments", .waterLight = true};
    finish(dial, SurfaceId{0, 1}, hull("vessels/jet-190-hull"), dial.name);
    check(!dial.waterLight, "no light of the waves on her dials");

    if (!failures) std::cout << "boat water: ok\n";
    return failures ? 1 : 0;
}
