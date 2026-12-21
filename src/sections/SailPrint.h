#pragma once

#include <cstddef>

namespace demo {
// A deployed cut has just one printed material. Near Mistral also
// carries the moving cordage and metalwork in the same skinned asset.
// The packer checks this layout after every platform-specific cook.
struct SailPrint {
    std::size_t part;
    float roughness;
    constexpr SailPrint(bool cat, bool jib, std::size_t parts)
        : part(parts == 1 ? 0
               : jib      ? 2
                          : 1),
          roughness(cat ? .81f : .78f) {}
};

// Only the near Mistral hull has both glass faces. The gelcoat and teak
// pairs precede the printed dials, followed by two locker pairs.
struct BulkheadPrint {
    static constexpr std::size_t part = 5, map = 4, textures = 9;
    static constexpr float roughness = .21f, metallic = .13f;
};
} // namespace demo
