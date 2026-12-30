#include "GullSound.h"

#include <array>
#include <cmath>
#include <iostream>

using namespace demo::gulls;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, const char* message) {
        if (!ok) {
            ++failures;
            std::cerr << "FAIL " << message << '\n';
        }
    };
    struct Workshop {
        glm::vec3 door;
        float width, depth, opening, lintel, rise, base;
    };
    // Centre workshop from yard.txt in coordinates relative to the quay.
    const std::array shops{Workshop{{-34, 15.85f, 8}, 42, 45, 21, 13.85f, 4.7f, 1.65f}};
    const auto ray = [&](glm::vec3 from, glm::vec3 to, float cabin = 0.f) {
        return Acoustics::trace(from, to, 0, cabin, 0, 0, .43f, {0, 0}, shops);
    };
    const glm::vec3 bird(4, 3, 8);
    const auto door = ray(bird, {-49, 3, 8});
    const auto wall = ray(bird, {-49, 3, 25});
    const auto roof = ray({-42, 21, 8}, {-42, 4, 8});
    check(door.cutoff > 4000 && wall.gain < .4f * door.gain, "sound cannot pass the open gable");
    check(roof.cutoff < 1500 && wall.cutoff < 1500, "missing roof or side wall screening");
    check(ray(bird, {5, 2, 8}, 1).cutoff < door.cutoff, "cabin as bright as open air");
    check(ray(bird, {5, -.8f, 8}).gain == 0, "underwater call");
    check(ray(bird, {152, 1, 8}).gain == 0, "out of hearing range");
    const auto atSea = ray({501, 2, 0}, {509, 2, 0});
    const auto inside = ray({4, 1, 0}, {12, 1, 0});
    check(atSea.wallGain == 0 && inside.send > atSea.send, "same room on shore and at sea");
    check(inside.wallGain > 0 && inside.wallAt.x < 0 && inside.wall == 16, "wrong reflection at the quay");
    check(atSea.bounce > 0 && std::abs(atSea.reflected - std::sqrt(80.f)) < 1e-4f, "wrong water reflection");
    const auto far = ray({501, 2, 0}, {620, 2, 0});
    check(far.cutoff < atSea.cutoff && far.gain < atSea.gain, "no air loss over distance");

    // A unit impulse tests propagation without relying on the spectrum of
    // a particular call. The render callback may split the path anywhere.
    auto data = std::make_shared<quench::audio::SoundData>();
    data->samples = {1.f};
    for (bool panel : {false, true}) {
        GullNote voice(data, inside, 343, panel);
        std::array<float, 4096> out{};
        auto n = voice.generate(out.data(), 320);
        n += voice.generate(out.data() + n, unsigned(out.size() - n));
        const int first = int(std::round((panel ? inside.wall : inside.distance) * 48000 / 343));
        check(n > unsigned(first) && n < out.size() && !voice.generate(out.data(), 1), "tail length");
        check(std::all_of(out.begin(), out.begin() + first, [](float s) { return s == 0; }) &&
              out[first] > .1f, "wrong arrival time");
        if (!panel) {
            const int echo = int(std::round(inside.reflected * 48000 / 343));
            check(out[echo] > .04f, "missing surface return");
        }
    }
    return failures ? 1 : 0;
}
