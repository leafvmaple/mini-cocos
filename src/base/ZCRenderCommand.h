#pragma once

#include "math/ZCMath.h"

#include "base/ZCStd.h"

namespace zocos {

using RenderSortKey = mstd::uint64_t;
using RenderLayer = mstd::uint16_t;

inline constexpr RenderLayer kDefaultRenderLayer = 0;
inline constexpr int kMinGlobalZOrder = -32768;
inline constexpr int kMaxGlobalZOrder = 32767;

[[nodiscard]] inline mstd::uint16_t encodeGlobalZOrder(int globalZOrder) noexcept {
    const int clamped = mstd::clamp(globalZOrder, kMinGlobalZOrder, kMaxGlobalZOrder);
    return static_cast<mstd::uint16_t>(clamped - kMinGlobalZOrder);
}

struct TextureHandle {
    mstd::uint32_t value{};

    [[nodiscard]] constexpr bool isValid() const noexcept { return value != 0; }
    constexpr bool operator==(const TextureHandle& other) const noexcept {
        return value == other.value;
    }
    constexpr bool operator!=(const TextureHandle& other) const noexcept {
        return !(*this == other);
    }
};

enum class BlendMode : mstd::uint8_t {
    AlphaBlend = 0,
    Additive = 1,
    Premultiplied = 2,
    Opaque = 3,
};

inline constexpr mstd::size_t kBlendModeCount = 4;

struct Color4B {
    mstd::uint8_t r{255};
    mstd::uint8_t g{255};
    mstd::uint8_t b{255};
    mstd::uint8_t a{255};

    constexpr bool operator==(const Color4B& other) const noexcept {
        return r == other.r && g == other.g && b == other.b && a == other.a;
    }
    constexpr bool operator!=(const Color4B& other) const noexcept { return !(*this == other); }
};

[[nodiscard]] inline constexpr mstd::uint8_t modulateChannel(mstd::uint8_t a,
                                                             mstd::uint8_t b) noexcept {
    return static_cast<mstd::uint8_t>((static_cast<unsigned int>(a) * b + 127u) / 255u);
}

[[nodiscard]] inline constexpr Color4B modulateColorRGB(const Color4B& a,
                                                        const Color4B& b) noexcept {
    return {modulateChannel(a.r, b.r), modulateChannel(a.g, b.g), modulateChannel(a.b, b.b), a.a};
}

struct QuadVertex {
    Vec2 position{};
    Vec2 uv{};
    Color4B color{};
};

// Framebuffer-space clip rectangle in bottom-left pixel coordinates, matching
// the engine's Y-up 2D orthographic projection and glScissor.
struct ScissorRect {
    int x{};
    int y{};
    int width{};
    int height{};

    constexpr bool operator==(const ScissorRect& other) const noexcept {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }
    constexpr bool operator!=(const ScissorRect& other) const noexcept { return !(*this == other); }
};

// The renderer speaks a single batchable primitive: a list of triangles (6
// vertices per quad) sharing one texture and opacity, drawn in the space given
// by `world`. Sprites and Labels both lower to this. flush() stably sorts by
// `sortKey` (preserving submission order within the same key) and merges
// adjacent compatible commands within the same render layer and scissor rect,
// pre-transforming vertices into world space and leaving `world` identity so
// each contiguous batch issues as one draw.
struct RenderCommand {
    RenderSortKey sortKey{};
    mstd::uint32_t submissionIndex{};
    Mat4 world{Mat4::identity()};
    TextureHandle texture{};
    mstd::vector<QuadVertex> vertices;
    float opacity{1.f};
    BlendMode blendMode{BlendMode::AlphaBlend};
    bool hasScissor{};
    ScissorRect scissor{};
};

[[nodiscard]] inline constexpr RenderSortKey
makeRenderSortKey(RenderLayer layer, mstd::uint16_t globalZOrder,
                  mstd::uint32_t material = 0) noexcept {
    return (static_cast<RenderSortKey>(layer) << 48) |
           (static_cast<RenderSortKey>(globalZOrder) << 32) |
           static_cast<RenderSortKey>(material);
}

[[nodiscard]] inline constexpr RenderLayer getRenderLayer(RenderSortKey key) noexcept {
    return static_cast<RenderLayer>(key >> 48);
}

} // namespace zocos
