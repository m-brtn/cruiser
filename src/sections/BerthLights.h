#pragma once

#include "Bowrider.h"
#include "Cruiser.h"
#include "HarbourBoat.h"

// The same fittings light the water and decks in Free cruise and in the boat selector.
namespace demo::berth {
using quench::render::LightDesc;
using quench::render::LightType;

inline LightDesc deckLamp(HarbourBoat::Type type, float pool = 1.f, float sos = 0.f) {
    // A recessed downlight below Pilot's solid roof. Keep the rescue
    // signal omnidirectional so it can still be found from outside.
    if (type == HarbourBoat::Pilot && sos <= 0.f)
        return {.type = LightType::Spot,
                .color = {1, .69f, .385f},
                .intensity = 4.4f * pool,
                .position = HarbourBoat::deckLamp(type),
                .direction = {0, -1, 0},
                .range = 2.15f, // up to her walls: without shadows it lay on the side decks
                .innerAngle = .76f,
                .outerAngle = 1.31f,
                .castsShadows = false,
                .sourceRadius = .067f};
    return {.type = LightType::Point,
            .color = {1, .62f - .43f * sos, .31f - .29f * sos},
            .intensity = 2.6f * pool + 115.f * sos,
            .position = HarbourBoat::deckLamp(type),
            .range = 4.7f + 6.f * sos,
            .castsShadows = false};
}

// Seat Saltwind's paired lenses inside the two rings on Angler's teal band.
// The ring centres come from angler_deck.fittings. The hull face is 5.6 mm aft of the rings' datum.
// The lens fit, beam spread and brightness are visual estimates.
inline glm::mat4 anglerMount() {
    const auto pad = glm::translate(glm::mat4(1), glm::vec3(0, .174f, 4.2466f));
    const auto seat = glm::rotate(pad, std::atan(.05f), glm::vec3(1, 0, 0));
    return glm::translate(glm::scale(seat, glm::vec3(.371f / 1.24f)),
                          HelmStation::express.origin + glm::vec3(0, .155f, -Cruiser::transom));
}

inline LightDesc anglerWash(float side) {
    const auto glass = glm::vec3(1.24f * side, -.155f, Cruiser::transom + .0138f) - HelmStation::express.origin;
    return {.type = LightType::Spot,
            .color = {.105f, .94f, 1},
            .intensity = 10.f,
            .position = glm::vec3(anglerMount() * glm::vec4(glass, 1)),
            .direction = glm::normalize(glm::vec3(.06f * side, -.52f, 1)),
            .range = 4.7f,
            .innerAngle = .46f,
            .outerAngle = 1.02f,
            .castsShadows = false,
            .sourceRadius = .23f};
}

inline LightDesc bowStaff() {
    return {.type = LightType::Point,
            .color = {1.f, .94f, .84f},
            .intensity = .40f,
            .position = Bowrider::staffLamp,
            .range = 7.f};
}
inline LightDesc bowWash(float side) {
    const auto at = [&](glm::vec3 p) { return Bowrider::mirror(p, side); };
    return {.type = LightType::Spot,
            .color = {.30f, .88f, 1.f},
            .intensity = 5.f,
            .position = at(Bowrider::transomLamp + glm::vec3(0, 0, .012f)),
            .direction = glm::normalize(at({.10f, -.30f, .95f})),
            .range = 3.6f,
            .innerAngle = .46f,
            .outerAngle = 1.15f};
}
inline LightDesc sportMast() {
    return {.type = LightType::Point,
            .color = {0.91f, 0.97f, 1.0f},
            .intensity = 0.45f,
            .position = Cruiser::masthead,
            .range = 2.5f};
}
inline LightDesc sportRoof() {
    return {.type = LightType::Spot,
            .color = {1, .775f, .56f},
            .intensity = 7.f,
            .position = {0, 2.50f, 1.328f},
            .direction = {0, -1, 0},
            .range = 3.1f,
            .innerAngle = .62f,
            .outerAngle = 1.24f,
            .castsShadows = false,
            .sourceRadius = .24f};
}
inline LightDesc sportSteps(float side) {
    return {.type = LightType::Spot,
            .color = {1, 0.76f, 0.52f},
            .intensity = 0.92f,
            .position = {side * 1.301f, 0.91f, Cruiser::transom - 0.83f},
            .direction = glm::normalize(glm::vec3(0, -0.54f, 1.f)),
            .range = 1.86f,
            .innerAngle = 0.25f,
            .outerAngle = 1.04f};
}
inline LightDesc sportCockpit(float side) {
    return {.type = LightType::Spot,
            .color = {1, .735f, .48f},
            .intensity = 9.5f,
            .position = Cruiser::rigOffset + glm::vec3(side * 1.115f, 2.66f, 3.47f),
            .direction = glm::normalize(glm::vec3(-side * .64f, -1, -.62f)),
            .range = 4.65f,
            .innerAngle = .45f,
            .outerAngle = 1.32f,
            .castsShadows = false,
            .sourceRadius = .18f};
}
inline LightDesc sportWash(float side) {
    return {.type = LightType::Spot,
            .color = {.105f, .94f, 1},
            .intensity = 47.f,
            // Aimed outboard, so that the pool lies behind her and not on the drives.
            .position = {side * 1.24f, -.155f, Cruiser::transom + .02f},
            .direction = glm::normalize(glm::vec3(side * .36f, -.24f, 1)),
            .range = 6.4f,
            .innerAngle = .51f,
            .outerAngle = 1.10f,
            .castsShadows = false,
            .sourceRadius = .39f};
}
} // namespace demo::berth
