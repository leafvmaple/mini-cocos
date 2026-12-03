#pragma once

#include "2d/ZCNode.h"
#include "base/ZCRenderCommand.h"
#include "base/ZCStd.h"

namespace zocos {

class Renderer;

// Solid or translucent rectangular panel with optional rounded corners and
// non-overlapping border ring. Requires no texture allocation and batches
// with adjacent solid primitives of the same layer, scissor, and blend mode.
class LayerColor : public Node {
public:
    [[nodiscard]] static LayerColor* create(const Color4B& color, float width, float height);
    [[nodiscard]] static LayerColor* create(const Color4B& color);

    ~LayerColor() override = default;

    bool initWithColor(const Color4B& color, float width, float height);

    void setCornerRadius(float radius);
    float getCornerRadius() const noexcept { return _cornerRadius; }

    void setCornerSegments(int segments);
    int getCornerSegments() const noexcept { return _cornerSegments; }

    void setBorderWidth(float width);
    float getBorderWidth() const noexcept { return _borderWidth; }

    void setBorderColor(const Color4B& color);
    const Color4B& getBorderColor() const noexcept { return _borderColor; }

    void setBlendMode(BlendMode mode) noexcept { _blendMode = mode; }
    BlendMode getBlendMode() const noexcept { return _blendMode; }

    void draw(Renderer& renderer, const Mat4& world) override;

protected:
    LayerColor() = default;

private:
    void rebuildGeometry(const Color4B& fillColor, const Color4B& borderColor) const;

    float _cornerRadius{};
    int _cornerSegments{6};
    float _borderWidth{};
    Color4B _borderColor{255, 255, 255, 255};
    BlendMode _blendMode{BlendMode::AlphaBlend};

    mutable mstd::vector<QuadVertex> _cachedVertices;
    mutable Size _cachedSize{};
    mutable float _cachedCornerRadius{-1.f};
    mutable int _cachedCornerSegments{};
    mutable float _cachedBorderWidth{-1.f};
    mutable Color4B _cachedFillColor{};
    mutable Color4B _cachedBorderColor{};
    mutable bool _geometryValid{};
};

} // namespace zocos
