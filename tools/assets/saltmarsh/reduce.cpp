// Build as a shared library against the same meshoptimizer as Quench.
#include <meshoptimizer.h>
#include <algorithm>
#include <cstring>
#include <vector>

extern "C" size_t reduceMesh(const void* src, int bits, size_t count, const float* p, const float* n,
                             const float* uv, size_t vertices, float ratio, float error,
                             unsigned* dst, float* packed, size_t* used, float* bounds) {
    std::vector<unsigned> indices(count);
    for (size_t i = 0; i < count; ++i)
        indices[i] = bits == 32 ? static_cast<const unsigned*>(src)[i] :
                     bits == 16 ? static_cast<const unsigned short*>(src)[i] : static_cast<const unsigned char*>(src)[i];
    for (size_t i = 0; i < vertices; ++i) {
        memcpy(packed + 8*i, p + 3*i, 12);
        memcpy(packed + 8*i + 3, n + 3*i, 12);
        memcpy(packed + 8*i + 6, uv + 2*i, 8);
    }
    const float weights[] = {0.045f,0.045f,0.045f,0.001f,0.001f};
    size_t target = std::min(count, std::max<size_t>(36, size_t(count / 3 * ratio) * 3));
    size_t length = meshopt_simplifyWithAttributes(dst, indices.data(), count, packed, vertices, 32,
        packed + 3, 32, weights, 5, nullptr, target, error,
        meshopt_SimplifyPermissive | meshopt_SimplifyPrune | meshopt_SimplifyErrorAbsolute);
    if (!length) return 0;
    *used = meshopt_optimizeVertexFetch(packed, dst, length, packed, vertices, 32);
    for (int j = 0; j < 3; ++j) {
        bounds[j] = bounds[j+3] = packed[j];
        for (size_t i = 1; i < *used; ++i) {
            bounds[j] = std::min(bounds[j], packed[i*8+j]);
            bounds[j+3] = std::max(bounds[j+3], packed[i*8+j]);
        }
    }
    return length;
}
