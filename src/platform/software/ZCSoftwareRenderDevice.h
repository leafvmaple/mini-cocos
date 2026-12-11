#pragma once

#include "base/ZCRenderDevice.h"

namespace zocos {

enum class PixelFormat { RGBA8Unorm };

// Top-left address, rows down, RGBA byte channels (no endian-dependent
// packed integers). Padding is never touched. sizeBytes covers the accessible
// allocation, including the last row. The owner must keep it alive while bound.
struct PixelBuffer {
    unsigned char* pixels{};
    int width{};
    int height{};
    mstd::size_t rowPitchBytes{};
    mstd::size_t sizeBytes{};
    PixelFormat format{PixelFormat::RGBA8Unorm};
};

class PixelBufferPresenter {
public:
    virtual ~PixelBufferPresenter() = default;
    // Synchronous borrowed view; the presenter must copy before returning if
    // it needs to retain pixels. CPU rendering has no window/API dependency.
    virtual void present(const PixelBuffer& buffer) = 0;
};

class SoftwareRenderDevice final : public RenderDevice {
public:
    explicit SoftwareRenderDevice(PixelBufferPresenter* presenter = nullptr) : _presenter(presenter) {}
    // Owns texture/storage state and keeps pointers into its output storage.
    // Keep the device at a stable address rather than duplicating these bindings.
    SoftwareRenderDevice(const SoftwareRenderDevice&) = delete;
    SoftwareRenderDevice& operator=(const SoftwareRenderDevice&) = delete;
    SoftwareRenderDevice(SoftwareRenderDevice&&) = delete;
    SoftwareRenderDevice& operator=(SoftwareRenderDevice&&) = delete;

    // Binding is transactional. Invalid buffers leave the old binding intact.
    // A bound buffer must match beginFrame's dimensions or that frame is skipped.
    bool setOutputBuffer(const PixelBuffer& buffer);
    void useOwnedOutputBuffer();
    // Owned storage stays valid until resize, rebinding, or device destruction.
    // Borrowed storage retains its caller-defined lifetime. Empty on skipped frames.
    PixelBuffer getOutputBuffer() const { return _frameReady ? _output : PixelBuffer{}; }
    void setClearColor(Color4B color) { _clearColor = color; }
    // Restricts both beginFrame() clear and submit() rasterization to a
    // bottom-left framebuffer pixel rect for partial-screen UI repaints.
    void setDirtyRect(const ScissorRect& rect) {
        _dirtyRect = rect;
        _hasDirtyRect = true;
    }
    void clearDirtyRect() {
        _dirtyRect = {};
        _hasDirtyRect = false;
    }
    mstd::size_t getTextureCount() const { return _textures.size(); }

    void beginFrame(const Mat4& projection, int width, int height) override;
    void submit(const RenderCommand& command) override;
    void endFrame() override;
    TextureHandle createTexture(const TextureCreateInfo& info) override;
    void destroyTexture(TextureHandle texture) override;
    void updateTextureRegion(TextureHandle texture, int x, int y, int width, int height,
                             const TextureUploadData& data) override;
    TextureHandle createRenderTargetTexture(int width, int height) override;
    bool beginOffscreenPass(TextureHandle target, const Mat4& projection, Color4B clearColor) override;
    void endOffscreenPass() override;

private:
    struct Texture {
        int width{};
        int height{};
        int bytesPerPixel{};
        // Canonical TopLeft storage; UV v=0 still addresses the bottom row,
        // just as on the existing GL/Vulkan backends.
        mstd::vector<unsigned char> pixels;
    };
    struct Vertex {
        double x{};
        double y{};
        double u{};
        double v{};
        double r{};
        double g{};
        double b{};
        double a{};
    };
    struct ClipBounds {
        int x0{};
        int y0{};
        int x1{};
        int y1{};
        bool empty() const { return x0 >= x1 || y0 >= y1; }
    };
    struct SavedPassState {
        PixelBuffer output{};
        Mat4 projection{Mat4::identity()};
        ScissorRect dirtyRect{};
        bool hasDirtyRect{};
        bool frameReady{};
    };
    void clearOutputRect(const ClipBounds& bounds, Color4B color);
    ClipBounds resolveTopLeftBounds(const ScissorRect& rect) const;
    static ClipBounds intersectBounds(const ClipBounds& a, const ClipBounds& b);
    void drawTriangle(Vertex a, Vertex b, Vertex c, const Texture* texture, const ClipBounds& clip,
                      BlendMode blendMode);
    void rasterize(Vertex a, Vertex b, Vertex c, const Texture* texture, const ClipBounds& clip, BlendMode blendMode);
    static bool validBuffer(const PixelBuffer& buffer);
    static bool validUpload(int width, int height, int bpp, const TextureUploadData& data);

    mstd::unordered_map<mstd::uint32_t, Texture> _textures;
    mstd::uint32_t _nextTextureHandle{1};
    mstd::vector<SavedPassState> _offscreenStack;
    mstd::vector<unsigned char> _ownedPixels;
    PixelBuffer _output{};
    PixelBufferPresenter* _presenter{}; // borrowed, outlives device
    Mat4 _projection{Mat4::identity()};
    Color4B _clearColor{31, 31, 38, 255};
    ScissorRect _dirtyRect{};
    bool _hasDirtyRect{};
    bool _borrowed{};
    bool _frameReady{};
};

} // namespace zocos
