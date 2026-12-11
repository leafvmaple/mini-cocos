#include "2d/ZCRenderTexture.h"

#include "base/ZCDirector.h"
#include "base/ZCRenderDevice.h"
#include "base/ZCStd.h"

namespace zocos {

RenderTexture::RenderTexture(RenderDevice& device) : _device(device) {}

RenderTexture::~RenderTexture() { releaseTexture(); }

RenderTexture* RenderTexture::create(RenderDevice& device, int width, int height) {
    auto* rt = new (mstd::nothrow) RenderTexture(device);
    if (rt && rt->initWithSize(width, height)) {
        rt->autorelease();
        return rt;
    }
    delete rt;
    return nullptr;
}

RenderTexture* RenderTexture::create(Director& director, int width, int height) {
    RenderDevice* device = director.getRenderDevice();
    if (!device) {
        return nullptr;
    }
    return create(*device, width, height);
}

bool RenderTexture::initWithSize(int width, int height) {
    if (!Node::init()) {
        return false;
    }

    // Apply this node's own opacity and tint once during final premultiplied
    // compositing so children render at full internal opacity without bleeding
    // through each other.
    setCascadeOpacityEnabled(false);
    setCascadeColorEnabled(false);
    return resize(width, height);
}

bool RenderTexture::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    if (_texture.isValid() && _pixelWidth == width && _pixelHeight == height) {
        return true;
    }

    TextureHandle nextTexture = _device.createRenderTargetTexture(width, height);
    if (!nextTexture.isValid()) {
        return false;
    }

    releaseTexture();
    _texture = nextTexture;
    _pixelWidth = width;
    _pixelHeight = height;
    setContentSize({static_cast<float>(width), static_cast<float>(height)});
    _dirty = true;
    _hasCapturedContent = false;
    return true;
}

void RenderTexture::releaseTexture() {
    if (_texture.isValid()) {
        _device.destroyTexture(_texture);
        _texture = {};
    }
    _pixelWidth = 0;
    _pixelHeight = 0;
    _hasCapturedContent = false;
    _capturing = false;
}

bool RenderTexture::beginWithClear(Color4B clearColor) {
    if (_capturing || !_texture.isValid() || _pixelWidth <= 0 || _pixelHeight <= 0) {
        return false;
    }

    _pendingClearColor = clearColor;
    _offscreenRenderer.beginFrame(
        Mat4::ortho(0.f, static_cast<float>(_pixelWidth), 0.f, static_cast<float>(_pixelHeight), -1.f, 1.f));
    _capturing = true;
    return true;
}

bool RenderTexture::end() {
    if (!_capturing) {
        return false;
    }

    const bool ok =
        _offscreenRenderer.flushToOffscreen(_device, _texture, _pixelWidth, _pixelHeight, _pendingClearColor);
    _offscreenRenderer.endFrame();
    _capturing = false;
    if (ok) {
        _hasCapturedContent = true;
        _dirty = false;
        ++_captureCount;
    }
    return ok;
}

bool RenderTexture::capture(Node& target, Color4B clearColor) {
    if (!beginWithClear(clearColor)) {
        return false;
    }
    target.visit(_offscreenRenderer, Mat4::identity());
    return end();
}

bool RenderTexture::captureChildren() {
    if (!beginWithClear(_clearColor)) {
        return false;
    }

    sortAllChildren();
    const Mat4 identity = Mat4::identity();
    for (Node* child : _children) {
        if (child) {
            child->visit(_offscreenRenderer, identity);
        }
    }
    return end();
}

bool RenderTexture::containsClippedWorldPoint(const Vec2& worldPoint) const {
    if (_contentSize.width <= 0.f || _contentSize.height <= 0.f) {
        return false;
    }

    Vec2 local;
    if (!convertToNodeSpace(worldPoint, local)) {
        return false;
    }

    return local.x >= 0.f && local.y >= 0.f && local.x <= _contentSize.width && local.y <= _contentSize.height;
}

void RenderTexture::visit(Renderer& renderer, const Mat4& parentWorld) {
    if (!_visible || !_texture.isValid() || _pixelWidth <= 0 || _pixelHeight <= 0) {
        return;
    }

    if (!_children.empty() && (_dirty || _autoRedraw)) {
        captureChildren();
    }

    if (!_hasCapturedContent) {
        return;
    }

    const Mat4 world = parentWorld * getNodeToParentTransform();
    draw(renderer, world);
}

void RenderTexture::draw(Renderer& renderer, const Mat4& world) {
    if (!_hasCapturedContent || !_texture.isValid()) {
        return;
    }

    renderer.addDrawSprite(world, _contentSize, _texture, Rect{0.f, 0.f, 1.f, 1.f}, getDisplayedOpacity(),
                           getRenderSortKey(), getDisplayedColor(), _blendMode);
}

} // namespace zocos
