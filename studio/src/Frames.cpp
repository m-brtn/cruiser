// Expose an uncompressed SDR path only in the filming executable. Keep the
// engine's PNG and file writers for screenshots, logs and offline sound.
// Quench ships these two functions in one static library member.
#include "AppState.h"
#define writePng writeStill
#include "Capture.cpp"
#undef writePng

namespace quench::app::detail {
Result<double> writePng(std::string_view path, std::span<const std::byte> pixels, std::uint32_t width,
                        std::uint32_t height, gpu::TextureFormat format, float paperWhite) {
    if (!path.ends_with(".raw")) return writeStill(path, pixels, width, height, format, paperWhite);
    using Format = gpu::TextureFormat;
    const bool bgra = format == Format::Bgra8Unorm || format == Format::Bgra8UnormSrgb;
    const bool rgba = format == Format::Rgba8Unorm || format == Format::Rgba8UnormSrgb;
    const size_t count = size_t(width) * height;
    if ((!bgra && !rgba) || pixels.size() != count * 4) return Error{"Studio needs a packed SDR frame"};
    // The edit uses RGB only. Drop alpha before writing to save a quarter of the scratch space.
    const auto* src = reinterpret_cast<const std::uint8_t*>(pixels.data());
    std::vector<std::uint8_t> rgb(3 * count);
    std::uint8_t peak = 0;
    for (size_t i = 0; i < count; ++i) {
        rgb[3 * i] = src[4 * i + (bgra ? 2 : 0)];
        rgb[3 * i + 1] = src[4 * i + 1];
        rgb[3 * i + 2] = src[4 * i + (bgra ? 0 : 2)];
        peak = std::max({peak, src[4 * i], src[4 * i + 1], src[4 * i + 2]});
    }
    if (auto result = writeCaptureFile(path, rgb); !result) return Error{result.error()};
    return std::pow(double(peak) / 255.0, 2.2);
}
} // namespace quench::app::detail
