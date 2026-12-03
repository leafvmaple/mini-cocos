#include "2d/ZCLayerColor.h"

#include "base/ZCRenderer.h"
#include "base/ZCStd.h"

namespace zocos {

namespace {

constexpr float kHalfPi = 1.57079632679f;

void appendRoundedPerimeter(float x0, float y0, float x1, float y1, float radius, int segments,
                            mstd::vector<Vec2>& out) {
    const float w = x1 - x0;
    const float h = y1 - y0;
    const float r = mstd::clamp(radius, 0.f, mstd::min(w, h) * 0.5f);
    out.clear();
    if (r <= 0.f) {
        out.reserve(4);
        out.push_back({x0, y0});
        out.push_back({x1, y0});
        out.push_back({x1, y1});
        out.push_back({x0, y1});
        return;
    }

    const int segs = mstd::clamp(segments, 1, 32);
    out.reserve(static_cast<mstd::size_t>(segs + 1) * 4);

    // Counter-clockwise starting at bottom-right corner arc (-pi/2 .. 0),
    // top-right (0 .. pi/2), top-left (pi/2 .. pi), bottom-left (pi .. 3pi/2).
    const Vec2 centers[4] = {
        {x1 - r, y0 + r},
        {x1 - r, y1 - r},
        {x0 + r, y1 - r},
        {x0 + r, y0 + r},
    };
    const float startAngles[4] = {-kHalfPi, 0.f, kHalfPi, kHalfPi * 2.f};

    for (int corner = 0; corner < 4; ++corner) {
        const float a0 = startAngles[corner];
        for (int i = 0; i <= segs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            const float angle = a0 + t * kHalfPi;
            out.push_back({centers[corner].x + mstd::cos(angle) * r,
                           centers[corner].y + mstd::sin(angle) * r});
        }
    }
}

void appendRingSegment(const Vec2& o0, const Vec2& o1, const Vec2& i0, const Vec2& i1,
                       const Color4B& color, mstd::vector<QuadVertex>& out) {
    out.push_back({o0, {0.f, 0.f}, color});
    out.push_back({o1, {1.f, 0.f}, color});
    out.push_back({i1, {1.f, 1.f}, color});
    out.push_back({o0, {0.f, 0.f}, color});
    out.push_back({i1, {1.f, 1.f}, color});
    out.push_back({i0, {0.f, 1.f}, color});
}

} // namespace

LayerColor* LayerColor::create(const Color4B& color, float width, float height) {
    auto* layer = new (mstd::nothrow) LayerColor();
    if (layer && layer->initWithColor(color, width, height)) {
        layer->autorelease();
        return layer;
    }
    delete layer;
    return nullptr;
}

LayerColor* LayerColor::create(const Color4B& color) { return create(color, 0.f, 0.f); }

bool LayerColor::initWithColor(const Color4B& color, float width, float height) {
    if (!Node::init()) {
        return false;
    }
    setContentSize({mstd::max(0.f, width), mstd::max(0.f, height)});
    setColor(color);
    setOpacity(static_cast<float>(color.a) / 255.f);
    return true;
}

void LayerColor::setCornerRadius(float radius) {
    const float clamped = mstd::max(0.f, radius);
    if (_cornerRadius != clamped) {
        _cornerRadius = clamped;
        _geometryValid = false;
    }
}

void LayerColor::setCornerSegments(int segments) {
    const int clamped = mstd::clamp(segments, 1, 32);
    if (_cornerSegments != clamped) {
        _cornerSegments = clamped;
        _geometryValid = false;
    }
}

void LayerColor::setBorderWidth(float width) {
    const float clamped = mstd::max(0.f, width);
    if (_borderWidth != clamped) {
        _borderWidth = clamped;
        _geometryValid = false;
    }
}

void LayerColor::setBorderColor(const Color4B& color) {
    if (_borderColor != color) {
        _borderColor = color;
        _geometryValid = false;
    }
}

void LayerColor::rebuildGeometry(const Color4B& fillColor, const Color4B& borderColor) const {
    _cachedVertices.clear();
    const float w = _contentSize.width;
    const float h = _contentSize.height;
    if (w <= 0.f || h <= 0.f) {
        _geometryValid = true;
        return;
    }

    const float r = mstd::clamp(_cornerRadius, 0.f, mstd::min(w, h) * 0.5f);
    const float bw = mstd::clamp(_borderWidth, 0.f, mstd::min(w, h) * 0.5f);
    const bool hasBorder = bw > 0.f && (borderColor.a > 0 || _blendMode == BlendMode::Opaque);

    // Emit the interior fill shrunk by border width when a border is present, so
    // fill and border never overlap and semi-transparent borders avoid double-blending.
    const float fx0 = hasBorder ? bw : 0.f;
    const float fy0 = hasBorder ? bw : 0.f;
    const float fx1 = hasBorder ? (w - bw) : w;
    const float fy1 = hasBorder ? (h - bw) : h;
    const float fillRadius = hasBorder ? mstd::max(0.f, r - bw) : r;

    mstd::vector<Vec2> fillPerimeter;
    if (fx1 > fx0 && fy1 > fy0 && (fillColor.a > 0 || _blendMode == BlendMode::Opaque)) {
        appendRoundedPerimeter(fx0, fy0, fx1, fy1, fillRadius, _cornerSegments, fillPerimeter);
        const Vec2 center{(fx0 + fx1) * 0.5f, (fy0 + fy1) * 0.5f};
        const mstd::size_t n = fillPerimeter.size();
        _cachedVertices.reserve(n * 3);
        for (mstd::size_t i = 0; i < n; ++i) {
            const Vec2& p0 = fillPerimeter[i];
            const Vec2& p1 = fillPerimeter[(i + 1) % n];
            _cachedVertices.push_back({center, {0.5f, 0.5f}, fillColor});
            _cachedVertices.push_back({p0, {0.f, 0.f}, fillColor});
            _cachedVertices.push_back({p1, {1.f, 1.f}, fillColor});
        }
    }

    if (hasBorder) {
        mstd::vector<Vec2> outerPerimeter;
        mstd::vector<Vec2> innerPerimeter;
        appendRoundedPerimeter(0.f, 0.f, w, h, r, _cornerSegments, outerPerimeter);
        if (fx1 > fx0 && fy1 > fy0) {
            // Keep matching vertex count between outer and inner rings: when outer is rounded
            // but inner radius reaches 0, sample the inner corners with the same segment count.
            if (r > 0.f && fillRadius <= 0.f) {
                const int segs = mstd::clamp(_cornerSegments, 1, 32);
                innerPerimeter.reserve(outerPerimeter.size());
                const Vec2 innerCorners[4] = {
                    {fx1, fy0},
                    {fx1, fy1},
                    {fx0, fy1},
                    {fx0, fy0},
                };
                for (int c = 0; c < 4; ++c) {
                    for (int i = 0; i <= segs; ++i) {
                        innerPerimeter.push_back(innerCorners[c]);
                    }
                }
            } else {
                appendRoundedPerimeter(fx0, fy0, fx1, fy1, fillRadius, _cornerSegments,
                                       innerPerimeter);
            }

            const mstd::size_t n = outerPerimeter.size();
            _cachedVertices.reserve(_cachedVertices.size() + n * 6);
            for (mstd::size_t i = 0; i < n; ++i) {
                const mstd::size_t next = (i + 1) % n;
                appendRingSegment(outerPerimeter[i], outerPerimeter[next], innerPerimeter[i],
                                  innerPerimeter[next], borderColor, _cachedVertices);
            }
        } else {
            // Border consumes the entire area; emit solid outer fan in borderColor.
            const Vec2 center{w * 0.5f, h * 0.5f};
            const mstd::size_t n = outerPerimeter.size();
            _cachedVertices.reserve(_cachedVertices.size() + n * 3);
            for (mstd::size_t i = 0; i < n; ++i) {
                _cachedVertices.push_back({center, {0.5f, 0.5f}, borderColor});
                _cachedVertices.push_back({outerPerimeter[i], {0.f, 0.f}, borderColor});
                _cachedVertices.push_back({outerPerimeter[(i + 1) % n], {1.f, 1.f}, borderColor});
            }
        }
    }

    _cachedSize = _contentSize;
    _cachedCornerRadius = _cornerRadius;
    _cachedCornerSegments = _cornerSegments;
    _cachedBorderWidth = _borderWidth;
    _cachedFillColor = fillColor;
    _cachedBorderColor = borderColor;
    _geometryValid = true;
}

void LayerColor::draw(Renderer& renderer, const Mat4& world) {
    if (_contentSize.width <= 0.f || _contentSize.height <= 0.f) {
        return;
    }

    const float displayedOpacity = mstd::clamp(getDisplayedOpacity(), 0.f, 1.f);
    const Color4B displayedColor = getDisplayedColor();
    const Color4B fillColor{displayedColor.r, displayedColor.g, displayedColor.b,
                            static_cast<mstd::uint8_t>(displayedOpacity * 255.f + 0.5f)};

    if (_cornerRadius <= 0.f && _borderWidth <= 0.f) {
        if (fillColor.a == 0 && _blendMode != BlendMode::Opaque) {
            return;
        }
        renderer.addDrawSolidRect(world, _contentSize, fillColor, 1.f, getRenderSortKey(),
                                  _blendMode);
        return;
    }

    const Color4B borderColor{
        _borderColor.r, _borderColor.g, _borderColor.b,
        static_cast<mstd::uint8_t>(static_cast<float>(_borderColor.a) * displayedOpacity + 0.5f)};

    if (!_geometryValid || _cachedSize != _contentSize || _cachedCornerRadius != _cornerRadius ||
        _cachedCornerSegments != _cornerSegments || _cachedBorderWidth != _borderWidth ||
        _cachedFillColor != fillColor || _cachedBorderColor != borderColor) {
        rebuildGeometry(fillColor, borderColor);
    }

    if (!_cachedVertices.empty()) {
        renderer.addDrawSolidQuads(world, _cachedVertices, 1.f, getRenderSortKey(), _blendMode);
    }
}

} // namespace zocos
