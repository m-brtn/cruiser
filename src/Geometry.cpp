#include "Demo.h"

#include <glm/ext/matrix_transform.hpp>

namespace demo {

glm::mat4 placed(const glm::vec3& position, const glm::vec3& scale, float yaw) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
    if (yaw != 0.0f) m = glm::rotate(m, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    return glm::scale(m, scale);
}

std::uint32_t Random::next() {
    // xorshift32
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

float Random::uniform(float lo, float hi) { return lo + (hi - lo) * float(next() >> 8) / float(1u << 24); }

} // namespace demo
