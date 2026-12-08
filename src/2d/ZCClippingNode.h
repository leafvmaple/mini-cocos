#pragma once

#include "2d/ZCNode.h"
#include "base/ZCRenderCommand.h"
#include "base/ZCStd.h"

namespace zocos {

class Renderer;

// Rectangular clipping container backed by Renderer's scissor stack.
// By default clips to {0, 0, contentSize.width, contentSize.height}; callers
// may also set an explicit node-local clipping region via setClippingRegion().
// Nested ClippingNodes automatically intersect their scissor rectangles, and
// descendant Widgets respect ancestor clipping bounds during hitTest().
class ClippingNode : public Node {
public:
    [[nodiscard]] static ClippingNode* create();
    [[nodiscard]] static ClippingNode* create(const Rect& clippingRegion);

    ~ClippingNode() override = default;

    bool initWithClippingRegion(const Rect& clippingRegion);

    void setClippingRegion(const Rect& clippingRegion) noexcept {
        _clippingRegion = clippingRegion;
        _hasCustomClippingRegion = true;
    }
    void resetClippingRegionToContentSize() noexcept { _hasCustomClippingRegion = false; }
    [[nodiscard]] Rect getClippingRegion() const noexcept {
        return _hasCustomClippingRegion ? _clippingRegion
                                        : Rect{0.f, 0.f, _contentSize.width, _contentSize.height};
    }

    void setClippingEnabled(bool enabled) noexcept { _clippingEnabled = enabled; }
    bool isClippingEnabled() const noexcept { return _clippingEnabled; }

    [[nodiscard]] bool containsClippedWorldPoint(const Vec2& worldPoint) const override;
    void visit(Renderer& renderer, const Mat4& parentWorld) override;

protected:
    ClippingNode() = default;

private:
    [[nodiscard]] ScissorRect computeWorldScissorRect(const Mat4& world) const noexcept;

    Rect _clippingRegion{};
    bool _hasCustomClippingRegion{};
    bool _clippingEnabled{true};
};

} // namespace zocos
