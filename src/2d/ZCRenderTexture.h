#pragma once

#include "2d/ZCNode.h"
#include "base/ZCRenderCommand.h"
#include "base/ZCRenderer.h"
#include "base/ZCStd.h"

namespace zocos {

class Director;
class RenderDevice;

// Offscreen render-target surface node.
// Supports two workflows:
//   1. Retained container / group-opacity surface: attach children directly to
//      RenderTexture. Its children render into the offscreen buffer at their
//      full internal opacity, and the flattened surface composites onto the
//      parent renderer as a single premultiplied-alpha quad (preventing child
//      overlap bleed-through when fading a window and caching static contents
//      across frames until markDirty() is called or autoRedraw is enabled).
//   2. Explicit capture (Cocos2d-x style): call capture(node, clearColor) or
//      beginWithClear() / getOffscreenRenderer() / end() to bake any node tree
//      into the texture on demand.
class RenderTexture : public Node {
public:
    [[nodiscard]] static RenderTexture* create(RenderDevice& device, int width, int height);
    [[nodiscard]] static RenderTexture* create(Director& director, int width, int height);

    ~RenderTexture() override;

    bool initWithSize(int width, int height);
    bool resize(int width, int height);

    [[nodiscard]] TextureHandle getTexture() const noexcept { return _texture; }
    int getPixelWidth() const noexcept { return _pixelWidth; }
    int getPixelHeight() const noexcept { return _pixelHeight; }

    void setClearColor(Color4B color) noexcept { _clearColor = color; }
    Color4B getClearColor() const noexcept { return _clearColor; }

    void setBlendMode(BlendMode mode) noexcept { _blendMode = mode; }
    BlendMode getBlendMode() const noexcept { return _blendMode; }

    void setAutoRedraw(bool enabled) noexcept { _autoRedraw = enabled; }
    bool isAutoRedraw() const noexcept { return _autoRedraw; }

    void markDirty() noexcept { _dirty = true; }
    bool isDirty() const noexcept { return _dirty; }
    mstd::size_t getCaptureCount() const noexcept { return _captureCount; }

    bool beginWithClear(Color4B clearColor = Color4B{0, 0, 0, 0});
    Renderer& getOffscreenRenderer() noexcept { return _offscreenRenderer; }
    bool end();
    bool capture(Node& target, Color4B clearColor = Color4B{0, 0, 0, 0});

    [[nodiscard]] bool containsClippedWorldPoint(const Vec2& worldPoint) const override;
    void visit(Renderer& renderer, const Mat4& parentWorld) override;
    void draw(Renderer& renderer, const Mat4& world) override;

protected:
    explicit RenderTexture(RenderDevice& device);

private:
    void releaseTexture();
    bool captureChildren();

    RenderDevice& _device;
    Renderer _offscreenRenderer;
    TextureHandle _texture{};
    int _pixelWidth{};
    int _pixelHeight{};
    Color4B _clearColor{0, 0, 0, 0};
    Color4B _pendingClearColor{0, 0, 0, 0};
    BlendMode _blendMode{BlendMode::Premultiplied};
    mstd::size_t _captureCount{};
    bool _autoRedraw{};
    bool _dirty{true};
    bool _capturing{};
    bool _hasCapturedContent{};
};

} // namespace zocos
