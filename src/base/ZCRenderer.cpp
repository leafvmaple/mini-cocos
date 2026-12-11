#include "base/ZCRenderer.h"
#include "base/ZCRenderDevice.h"
#include "base/ZCStd.h"

namespace zocos {

namespace {
ScissorRect intersectScissor(const ScissorRect& a, const ScissorRect& b) {
    if (a.width <= 0 || a.height <= 0 || b.width <= 0 || b.height <= 0) {
        return {};
    }
    const mstd::int64_t x0 = mstd::max<mstd::int64_t>(a.x, b.x);
    const mstd::int64_t y0 = mstd::max<mstd::int64_t>(a.y, b.y);
    const mstd::int64_t x1 =
        mstd::min<mstd::int64_t>(static_cast<mstd::int64_t>(a.x) + a.width, static_cast<mstd::int64_t>(b.x) + b.width);
    const mstd::int64_t y1 = mstd::min<mstd::int64_t>(static_cast<mstd::int64_t>(a.y) + a.height,
                                                      static_cast<mstd::int64_t>(b.y) + b.height);
    if (x1 <= x0 || y1 <= y0) {
        return {};
    }
    return {static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1 - x0), static_cast<int>(y1 - y0)};
}
} // namespace

void Renderer::beginFrame(const Mat4& projection) {
    _projection = projection;
    _commandCount = 0;
    _mergedCount = 0;
    _scissorStack.clear();
    _submissionCounter = 0;
    _globalOpacity = 1.f;
}

void Renderer::pushScissor(const ScissorRect& rect) {
    if (_scissorStack.empty()) {
        _scissorStack.push_back(rect);
    } else {
        _scissorStack.push_back(intersectScissor(_scissorStack.back(), rect));
    }
}

void Renderer::popScissor() {
    if (!_scissorStack.empty()) {
        _scissorStack.pop_back();
    }
}

RenderCommand& Renderer::acquireCommandSlot() {
    if (_commandCount == _commands.size()) {
        _commands.emplace_back();
    }
    RenderCommand& cmd = _commands[_commandCount++];
    cmd.vertices.clear();
    return cmd;
}

RenderCommand& Renderer::acquireMergedSlot() {
    if (_mergedCount == _mergedCommands.size()) {
        _mergedCommands.emplace_back();
    }
    RenderCommand& cmd = _mergedCommands[_mergedCount++];
    cmd.vertices.clear();
    return cmd;
}

void Renderer::addDrawSprite(const Mat4& world, const Size& contentSize, TextureHandle texture, float opacity,
                             RenderSortKey sortKey, const Color4B& tint, BlendMode blendMode) {
    addDrawSprite(world, contentSize, texture, Rect{0.f, 0.f, 1.f, 1.f}, opacity, sortKey, tint, blendMode);
}

void Renderer::addDrawSprite(const Mat4& world, const Size& contentSize, TextureHandle texture, const Rect& uvRect,
                             float opacity, RenderSortKey sortKey, const Color4B& tint, BlendMode blendMode) {
    if (!texture.isValid()) {
        return;
    }

    const float w = contentSize.width;
    const float h = contentSize.height;
    const float u0 = uvRect.x;
    const float v0 = uvRect.y;
    const float u1 = uvRect.x + uvRect.width;
    const float v1 = uvRect.y + uvRect.height;

    // A sprite is just a one-quad batch. Fold opacity into per-vertex alpha (and
    // RGB too for premultiplied-alpha textures so fading scales color and alpha
    // equally without brightening halos) and emit it through the same DrawQuads
    // path as Labels so consecutive same-texture sprites collapse into one draw.
    const float clampedOpacity = mstd::clamp(opacity * _globalOpacity, 0.f, 1.f);
    const Color4B color =
        (blendMode == BlendMode::Premultiplied)
            ? Color4B{
                  static_cast<mstd::uint8_t>(static_cast<float>(tint.r) * clampedOpacity + 0.5f),
                  static_cast<mstd::uint8_t>(static_cast<float>(tint.g) * clampedOpacity + 0.5f),
                  static_cast<mstd::uint8_t>(static_cast<float>(tint.b) * clampedOpacity + 0.5f),
                  static_cast<mstd::uint8_t>(static_cast<float>(tint.a) * clampedOpacity + 0.5f),
              }
            : Color4B{
                  tint.r, tint.g, tint.b,
                  static_cast<mstd::uint8_t>(static_cast<float>(tint.a) * clampedOpacity + 0.5f),
              };
    const QuadVertex verts[] = {
        {{0.f, 0.f}, {u0, v0}, color}, {{w, 0.f}, {u1, v0}, color}, {{w, h}, {u1, v1}, color},
        {{0.f, 0.f}, {u0, v0}, color}, {{w, h}, {u1, v1}, color},   {{0.f, h}, {u0, v1}, color},
    };

    RenderCommand& cmd = acquireCommandSlot();
    cmd.sortKey = sortKey;
    cmd.submissionIndex = _submissionCounter++;
    cmd.world = world;
    cmd.texture = texture;
    cmd.opacity = 1.f;
    cmd.blendMode = blendMode;
    cmd.hasScissor = !_scissorStack.empty();
    cmd.scissor = cmd.hasScissor ? _scissorStack.back() : ScissorRect{};
    cmd.vertices.reserve(6);
    for (const QuadVertex& v : verts) {
        cmd.vertices.push_back(v);
    }
}

void Renderer::addDrawQuads(const Mat4& world, TextureHandle texture, const mstd::vector<QuadVertex>& vertices,
                            float opacity, RenderSortKey sortKey, BlendMode blendMode) {
    if (!texture.isValid() || vertices.empty()) {
        return;
    }

    const float clampedOpacity = mstd::clamp(opacity * _globalOpacity, 0.f, 1.f);
    RenderCommand& cmd = acquireCommandSlot();
    cmd.sortKey = sortKey;
    cmd.submissionIndex = _submissionCounter++;
    cmd.world = world;
    cmd.texture = texture;
    cmd.opacity = 1.f;
    cmd.blendMode = blendMode;
    cmd.hasScissor = !_scissorStack.empty();
    cmd.scissor = cmd.hasScissor ? _scissorStack.back() : ScissorRect{};
    cmd.vertices.reserve(vertices.size());
    for (const QuadVertex& src : vertices) {
        QuadVertex v = src;
        if (clampedOpacity < 1.f) {
            v.color.a = static_cast<mstd::uint8_t>(static_cast<float>(v.color.a) * clampedOpacity + 0.5f);
        }
        cmd.vertices.push_back(v);
    }
}

void Renderer::addDrawSolidRect(const Mat4& world, const Size& contentSize, const Color4B& color, float opacity,
                                RenderSortKey sortKey, BlendMode blendMode) {
    const float w = contentSize.width;
    const float h = contentSize.height;
    if (w <= 0.f || h <= 0.f) {
        return;
    }

    const float clampedOpacity = mstd::clamp(opacity * _globalOpacity, 0.f, 1.f);
    const Color4B finalColor{color.r, color.g, color.b,
                             static_cast<mstd::uint8_t>(static_cast<float>(color.a) * clampedOpacity + 0.5f)};
    const QuadVertex verts[] = {
        {{0.f, 0.f}, {0.f, 0.f}, finalColor}, {{w, 0.f}, {1.f, 0.f}, finalColor}, {{w, h}, {1.f, 1.f}, finalColor},
        {{0.f, 0.f}, {0.f, 0.f}, finalColor}, {{w, h}, {1.f, 1.f}, finalColor},   {{0.f, h}, {0.f, 1.f}, finalColor},
    };

    RenderCommand& cmd = acquireCommandSlot();
    cmd.sortKey = sortKey;
    cmd.submissionIndex = _submissionCounter++;
    cmd.world = world;
    cmd.texture = {};
    cmd.opacity = 1.f;
    cmd.blendMode = blendMode;
    cmd.hasScissor = !_scissorStack.empty();
    cmd.scissor = cmd.hasScissor ? _scissorStack.back() : ScissorRect{};
    cmd.vertices.reserve(6);
    for (const QuadVertex& v : verts) {
        cmd.vertices.push_back(v);
    }
}

void Renderer::addDrawSolidQuads(const Mat4& world, const mstd::vector<QuadVertex>& vertices, float opacity,
                                 RenderSortKey sortKey, BlendMode blendMode) {
    if (vertices.empty()) {
        return;
    }

    const float clampedOpacity = mstd::clamp(opacity * _globalOpacity, 0.f, 1.f);
    RenderCommand& cmd = acquireCommandSlot();
    cmd.sortKey = sortKey;
    cmd.submissionIndex = _submissionCounter++;
    cmd.world = world;
    cmd.texture = {};
    cmd.opacity = 1.f;
    cmd.blendMode = blendMode;
    cmd.hasScissor = !_scissorStack.empty();
    cmd.scissor = cmd.hasScissor ? _scissorStack.back() : ScissorRect{};
    cmd.vertices.reserve(vertices.size());
    for (const QuadVertex& src : vertices) {
        QuadVertex v = src;
        if (clampedOpacity < 1.f) {
            v.color.a = static_cast<mstd::uint8_t>(static_cast<float>(v.color.a) * clampedOpacity + 0.5f);
        }
        cmd.vertices.push_back(v);
    }
}

void Renderer::sortAndBatchCommands() {
    auto commandsEnd = _commands.begin() + static_cast<mstd::ptrdiff_t>(_commandCount);
    mstd::stable_sort(_commands.begin(), commandsEnd, [](const RenderCommand& a, const RenderCommand& b) {
        if (a.sortKey != b.sortKey) {
            return a.sortKey < b.sortKey;
        }
        return a.submissionIndex < b.submissionIndex;
    });

    auto transformVerts = [](const Mat4& world, const mstd::vector<QuadVertex>& src, mstd::vector<QuadVertex>& dst) {
        dst.reserve(dst.size() + src.size());
        for (const auto& v : src) {
            dst.push_back(QuadVertex{world.transformPoint(v.position), v.uv, v.color});
        }
    };

    _mergedCount = 0;
    for (mstd::size_t i = 0; i < _commandCount; ++i) {
        auto& command = _commands[i];
        if (_mergedCount > 0) {
            RenderCommand& prev = _mergedCommands[_mergedCount - 1];
            const bool sameScissor =
                (prev.hasScissor == command.hasScissor) && (!command.hasScissor || prev.scissor == command.scissor);
            if (getRenderLayer(prev.sortKey) == getRenderLayer(command.sortKey) &&
                prev.texture.value == command.texture.value && prev.opacity == command.opacity &&
                prev.blendMode == command.blendMode && sameScissor) {
                transformVerts(command.world, command.vertices, prev.vertices);
                continue;
            }
        }

        RenderCommand& out = acquireMergedSlot();
        out.sortKey = command.sortKey;
        out.submissionIndex = command.submissionIndex;
        out.world = Mat4::identity();
        out.texture = command.texture;
        out.opacity = command.opacity;
        out.blendMode = command.blendMode;
        out.hasScissor = command.hasScissor;
        out.scissor = command.scissor;
        transformVerts(command.world, command.vertices, out.vertices);
    }
}

void Renderer::flush(RenderDevice& device, int framebufferWidth, int framebufferHeight) {
    sortAndBatchCommands();

    device.beginFrame(_projection, framebufferWidth, framebufferHeight);
    for (mstd::size_t i = 0; i < _mergedCount; ++i) {
        device.submit(_mergedCommands[i]);
    }
    device.endFrame();
}

bool Renderer::flushToOffscreen(RenderDevice& device, TextureHandle target, int width, int height, Color4B clearColor) {
    if (!target.isValid() || width <= 0 || height <= 0) {
        return false;
    }

    sortAndBatchCommands();

    if (!device.beginOffscreenPass(target, _projection, clearColor)) {
        return false;
    }
    for (mstd::size_t i = 0; i < _mergedCount; ++i) {
        device.submit(_mergedCommands[i]);
    }
    device.endOffscreenPass();
    return true;
}

void Renderer::endFrame() {
    _commandCount = 0;
    _mergedCount = 0;
    _scissorStack.clear();
    _submissionCounter = 0;
    _globalOpacity = 1.f;
}

} // namespace zocos
