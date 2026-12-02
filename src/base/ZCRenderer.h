#pragma once

#include "base/ZCRenderCommand.h"

#include "base/ZCStd.h"

namespace zocos {

class RenderDevice;

class Renderer {
public:
    void beginFrame(const Mat4& projection);
    void setGlobalOpacity(float opacity) { _globalOpacity = mstd::clamp(opacity, 0.f, 1.f); }
    float getGlobalOpacity() const { return _globalOpacity; }
    void pushScissor(const ScissorRect& rect);
    void popScissor();
    bool hasActiveScissor() const { return !_scissorStack.empty(); }
    ScissorRect getActiveScissor() const {
        return _scissorStack.empty() ? ScissorRect{} : _scissorStack.back();
    }
    void addDrawSprite(const Mat4& world, const Size& contentSize, TextureHandle texture,
                       float opacity, RenderSortKey sortKey = 0);
    void addDrawSprite(const Mat4& world, const Size& contentSize, TextureHandle texture,
                       const Rect& uvRect = Rect{0.f, 0.f, 1.f, 1.f}, float opacity = 1.f,
                       RenderSortKey sortKey = 0);
    void addDrawQuads(const Mat4& world, TextureHandle texture,
                      const mstd::vector<QuadVertex>& vertices, float opacity = 1.f,
                      RenderSortKey sortKey = 0);
    void flush(RenderDevice& device, int framebufferWidth, int framebufferHeight);
    void endFrame();

private:
    RenderCommand& acquireCommandSlot();
    RenderCommand& acquireMergedSlot();

    Mat4 _projection = Mat4::identity();
    mstd::vector<RenderCommand> _commands;
    mstd::size_t _commandCount = 0;
    mstd::vector<RenderCommand> _mergedCommands;
    mstd::size_t _mergedCount = 0;
    mstd::vector<ScissorRect> _scissorStack;
    mstd::uint32_t _submissionCounter = 0;
    float _globalOpacity = 1.f;
};

} // namespace zocos
