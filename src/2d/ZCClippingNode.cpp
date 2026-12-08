#include "2d/ZCClippingNode.h"

#include "base/ZCRenderer.h"
#include "base/ZCStd.h"

namespace zocos {

ClippingNode* ClippingNode::create() {
    auto* node = new (mstd::nothrow) ClippingNode();
    if (node && node->init()) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

ClippingNode* ClippingNode::create(const Rect& clippingRegion) {
    auto* node = new (mstd::nothrow) ClippingNode();
    if (node && node->initWithClippingRegion(clippingRegion)) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

bool ClippingNode::initWithClippingRegion(const Rect& clippingRegion) {
    if (!Node::init()) {
        return false;
    }
    setContentSize({mstd::max(0.f, clippingRegion.width), mstd::max(0.f, clippingRegion.height)});
    setClippingRegion(clippingRegion);
    return true;
}

ScissorRect ClippingNode::computeWorldScissorRect(const Mat4& world) const noexcept {
    const Rect region = getClippingRegion();
    if (region.width <= 0.f || region.height <= 0.f) {
        return {};
    }

    const Vec2 corners[4] = {
        world.transformPoint({region.x, region.y}),
        world.transformPoint({region.x + region.width, region.y}),
        world.transformPoint({region.x + region.width, region.y + region.height}),
        world.transformPoint({region.x, region.y + region.height}),
    };

    float minX = corners[0].x;
    float maxX = corners[0].x;
    float minY = corners[0].y;
    float maxY = corners[0].y;
    for (int i = 1; i < 4; ++i) {
        minX = mstd::min(minX, corners[i].x);
        maxX = mstd::max(maxX, corners[i].x);
        minY = mstd::min(minY, corners[i].y);
        maxY = mstd::max(maxY, corners[i].y);
    }

    const int x0 = static_cast<int>(mstd::lround(minX));
    const int y0 = static_cast<int>(mstd::lround(minY));
    const int x1 = static_cast<int>(mstd::lround(maxX));
    const int y1 = static_cast<int>(mstd::lround(maxY));
    if (x1 <= x0 || y1 <= y0) {
        return {};
    }
    return ScissorRect{x0, y0, x1 - x0, y1 - y0};
}

bool ClippingNode::containsClippedWorldPoint(const Vec2& worldPoint) const {
    if (!_clippingEnabled) {
        return true;
    }

    const Rect region = getClippingRegion();
    if (region.width <= 0.f || region.height <= 0.f) {
        return false;
    }

    Vec2 local;
    if (!convertToNodeSpace(worldPoint, local)) {
        return false;
    }

    return local.x >= region.x && local.y >= region.y && local.x <= region.x + region.width &&
           local.y <= region.y + region.height;
}

void ClippingNode::visit(Renderer& renderer, const Mat4& parentWorld) {
    if (!_visible) {
        return;
    }

    if (!_clippingEnabled) {
        Node::visit(renderer, parentWorld);
        return;
    }

    const Mat4 world = parentWorld * getNodeToParentTransform();
    renderer.pushScissor(computeWorldScissorRect(world));
    const ScissorRect active = renderer.getActiveScissor();
    if (active.width > 0 && active.height > 0) {
        Node::visit(renderer, parentWorld);
    }
    renderer.popScissor();
}

} // namespace zocos
