#pragma once

// Metres east, up and south of a flock's home. Only the boat, the birds
// and local weather drive the simulation. The view schedules the animation.
#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace demo::gulls {

// Position of a Highland boulder in metres east and south of the yard.
bool supportsPerch(glm::vec2 centre);

enum class Place { Water, Pier, Landing, Crane, Roof, Boulder };
struct Site {
    Place kind;
    glm::vec3 at;
    glm::vec3 out; // clear way off the perch, also the final approach in reverse
    bool refuge = false;
    constexpr bool exposed() const {
        return kind == Place::Pier || kind == Place::Landing || kind == Place::Boulder;
    }
};

struct Conditions {
    glm::vec2 boat{5000.f}, velocity{}, breeze{};
    bool engine = false, quiet = false, breakers = false;
    float sun = 45.f, rain = 0;

    // Activity thresholds are game estimates. Shelter through a squall
    // and roost after dusk. A close boat can always force a bird to move.
    float activity() const;
    bool roosting() const { return activity() <= .02f; }
};

struct Bird {
    enum Phase { Settled, Alert, Lift, Roam, Approach, Land };
    Phase phase = Settled;
    int site = 0;
    glm::vec3 at{}, last{}, velocity{}, heading{1, 0, 0};
    float bank = 0, pitch = 0, age = 0, stay = 0, activity = 0;
    std::string_view clip = "Perch";
    float clipTime = 0, flightDistance = 0, sleepRate = 0;
    glm::vec3 facing{};
    float arc = 0, orbit = 0;
    float tempo = 1, surveyOffset = 0; // individual timing of idle actions and glances

    // One trip, with the last bend leading into the landing animation.
    glm::vec3 from{}, tangent{}, goal{}, course{};
    float duration = 0, contact = 0, cruise = 0;
    bool scared = false, water = false;
    glm::vec3 scale{1.f}; // span, height, length in the Saltwind frame
    glm::vec3 tint{1.f};
    float mantle = 1.f; // relative brightness of the grey upperparts
    unsigned splashes = 0;

    int call = -1, take = 0;
    float voiceTime = 0, quiet = 0;
    unsigned phrase = 0;

    void appearance(std::uint32_t key);
    void play(std::string_view motion);
    bool airborne() const {
        return phase == Roam || phase == Approach || (phase == Land && age < contact) ||
               (phase == Lift && age > contact);
    }
    float wingspan() const { return 1.416f * scale.x; } // Saltwind adult in a glide, metres
    float waveShare() const;
    float rate() const;
};

struct Flock {
    static constexpr int count = 32;
    std::vector<Bird> birds;
    unsigned flushed = 0, landed = 0, settledHigh = 0, touchedWater = 0;

    Flock(); // Saltwind yard, including its outlying skerry
    Flock(glm::vec2 offshore, std::uint32_t key); // a cove elsewhere in Great Bay
    static Flock fromCrossing(Bird bird, glm::vec2 landing, std::uint32_t key);
    void circle(glm::vec2 centre, float radius); // arrive over a small islet
    void step(float dt, const Conditions& weather);
    const Site& site(int index) const { return sites[index]; }
    int places() const { return int(sites.size()); }
    static constexpr float callLength[] = {2.8f, 3.1f, 4.4f};

private:
    std::vector<Site> sites;
    glm::vec3 seaward{};
    bool cove() const { return seaward != glm::vec3(0); }
    std::uint32_t seed = 0x7d13acf1u;
    float silence = 3.f, nextTrip = 0;
    bool firstStep = true;
    int answer = -1, nextBird = 0;
    float pick(float lo, float hi);
    void start(int index, int place, std::string_view action);
    glm::vec3 facing(const Bird& bird, glm::vec3 centre, float spread) const;
    bool watch(const Bird& bird, bool roosting) const;
    glm::vec3 circuit(const Bird& bird);
    void depart(Bird& bird, const Conditions& weather);
    void trip(Bird& bird, const Conditions& weather);
    void fly(Bird& bird, float dt, const Conditions& weather);
    void settle(Bird& bird, float dt, const Conditions& weather);
    void drift(Bird& bird, float dt, const Conditions& weather);
    glm::vec3 openWater(const Bird& bird, glm::vec3 direction) const;
    float climbClear(const Bird& bird, glm::vec3 velocity) const;
    void loaf(Bird& bird, const Conditions& weather);
    void call(Bird& bird, int kind);
    void voices(float dt, float activity);
};

} // namespace demo::gulls
