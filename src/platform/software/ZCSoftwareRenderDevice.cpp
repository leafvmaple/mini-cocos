#include "platform/software/ZCSoftwareRenderDevice.h"

namespace zocos {
namespace {
bool finite(double n) {
    return n == n && n <= mstd::numeric_limits<double>::max() && n >= -mstd::numeric_limits<double>::max();
}
unsigned char byte(double n) { return static_cast<unsigned char>(mstd::clamp(n, 0.0, 255.0) + 0.5); }
// Fixed subpixel grid makes the same shared edge exactly complementary in
// either direction, including after viewport clipping and reversed winding.
constexpr mstd::int64_t subpixel = 256;
struct Point {
    mstd::int64_t x{};
    mstd::int64_t y{};
};
Point point(double x, double y) {
    return {static_cast<mstd::int64_t>(x * subpixel + 0.5), static_cast<mstd::int64_t>(y * subpixel + 0.5)};
}
mstd::int64_t edge(Point a, Point b, Point p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); }
bool topLeft(Point a, Point b) { return b.y < a.y || (b.y == a.y && b.x > a.x); }
} // namespace

bool SoftwareRenderDevice::validBuffer(const PixelBuffer& b) {
    // Limit guarantees exact fixed-point edge arithmetic within int64_t.
    if (!b.pixels || b.width <= 0 || b.height <= 0 || b.width > 32768 || b.height > 32768 ||
        b.format != PixelFormat::RGBA8Unorm || b.rowPitchBytes < static_cast<mstd::size_t>(b.width) * 4)
        return false;
    const auto row = static_cast<mstd::size_t>(b.width) * 4;
    return b.sizeBytes >= row && static_cast<mstd::size_t>(b.height - 1) <= (b.sizeBytes - row) / b.rowPitchBytes;
}
bool SoftwareRenderDevice::setOutputBuffer(const PixelBuffer& buffer) {
    if (!validBuffer(buffer))
        return false;
    _output = buffer;
    _borrowed = true;
    _frameReady = false;
    return true;
}
void SoftwareRenderDevice::useOwnedOutputBuffer() {
    _borrowed = false;
    _output = {};
    _frameReady = false;
}
SoftwareRenderDevice::ClipBounds SoftwareRenderDevice::resolveTopLeftBounds(const ScissorRect& rect) const {
    if (rect.width <= 0 || rect.height <= 0 || _output.width <= 0 || _output.height <= 0) {
        return {};
    }
    const mstd::int64_t x0 = mstd::max<mstd::int64_t>(0, rect.x);
    const mstd::int64_t x1 = mstd::min<mstd::int64_t>(_output.width, static_cast<mstd::int64_t>(rect.x) + rect.width);
    const mstd::int64_t yTop =
        static_cast<mstd::int64_t>(_output.height) - (static_cast<mstd::int64_t>(rect.y) + rect.height);
    const mstd::int64_t yBottom = static_cast<mstd::int64_t>(_output.height) - static_cast<mstd::int64_t>(rect.y);
    const mstd::int64_t y0 = mstd::max<mstd::int64_t>(0, yTop);
    const mstd::int64_t y1 = mstd::min<mstd::int64_t>(_output.height, yBottom);
    return {static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1)};
}

SoftwareRenderDevice::ClipBounds SoftwareRenderDevice::intersectBounds(const ClipBounds& a, const ClipBounds& b) {
    return {mstd::max(a.x0, b.x0), mstd::max(a.y0, b.y0), mstd::min(a.x1, b.x1), mstd::min(a.y1, b.y1)};
}

void SoftwareRenderDevice::clearOutputRect(const ClipBounds& clearBounds, Color4B color) {
    if (clearBounds.empty()) {
        return;
    }

    const bool uniformBytes = (color.r == color.g) && (color.g == color.b) && (color.b == color.a);
    const mstd::size_t clearRowBytes = static_cast<mstd::size_t>(clearBounds.x1 - clearBounds.x0) * 4;
    for (int y = clearBounds.y0; y < clearBounds.y1; ++y) {
        auto* row = _output.pixels + y * _output.rowPitchBytes + static_cast<mstd::size_t>(clearBounds.x0) * 4;
        if (uniformBytes) {
            mstd::memset(row, color.r, clearRowBytes);
        } else {
            for (int x = 0; x < clearBounds.x1 - clearBounds.x0; ++x) {
                row[x * 4] = color.r;
                row[x * 4 + 1] = color.g;
                row[x * 4 + 2] = color.b;
                row[x * 4 + 3] = color.a;
            }
        }
    }
}

void SoftwareRenderDevice::beginFrame(const Mat4& projection, int width, int height) {
    _frameReady = false;
    _projection = projection;
    if (width <= 0 || height <= 0 || width > 32768 || height > 32768)
        return;
    if (!_borrowed) {
        const auto pitch = static_cast<mstd::size_t>(width) * 4;
        _ownedPixels.resize(pitch * height);
        _output = {_ownedPixels.data(), width, height, pitch, _ownedPixels.size()};
    }
    if (!validBuffer(_output) || _output.width != width || _output.height != height)
        return;
    _frameReady = true;

    ClipBounds clearBounds{0, 0, width, height};
    if (_hasDirtyRect) {
        clearBounds = intersectBounds(clearBounds, resolveTopLeftBounds(_dirtyRect));
    }
    clearOutputRect(clearBounds, _clearColor);
}
void SoftwareRenderDevice::endFrame() {
    if (_frameReady && _presenter)
        _presenter->present(_output);
}
TextureHandle SoftwareRenderDevice::createRenderTargetTexture(int width, int height) {
    if (width <= 0 || height <= 0 || width > 32768 || height > 32768 || !_nextTextureHandle) {
        return {};
    }
    const auto row = static_cast<mstd::size_t>(width) * 4;
    if (static_cast<mstd::size_t>(height) > mstd::numeric_limits<mstd::size_t>::max() / row) {
        return {};
    }

    Texture texture{width, height, 4, mstd::vector<unsigned char>(row * static_cast<mstd::size_t>(height), 0)};
    const TextureHandle handle{_nextTextureHandle++};
    _textures.emplace(handle.value, mstd::move(texture));
    return handle;
}
bool SoftwareRenderDevice::beginOffscreenPass(TextureHandle target, const Mat4& projection, Color4B clearColor) {
    auto it = _textures.find(target.value);
    if (it == _textures.end()) {
        return false;
    }
    Texture& tex = it->second;
    if (tex.bytesPerPixel != 4 || tex.width <= 0 || tex.height <= 0 || tex.pixels.empty()) {
        return false;
    }

    _offscreenStack.push_back(SavedPassState{_output, _projection, _dirtyRect, _hasDirtyRect, _frameReady});

    const auto pitch = static_cast<mstd::size_t>(tex.width) * 4;
    _output = PixelBuffer{tex.pixels.data(), tex.width, tex.height, pitch, tex.pixels.size()};
    _projection = projection;
    _dirtyRect = {};
    _hasDirtyRect = false;
    _frameReady = true;

    clearOutputRect(ClipBounds{0, 0, tex.width, tex.height}, clearColor);
    return true;
}
void SoftwareRenderDevice::endOffscreenPass() {
    if (_offscreenStack.empty()) {
        return;
    }
    const SavedPassState saved = _offscreenStack.back();
    _offscreenStack.pop_back();
    _output = saved.output;
    _projection = saved.projection;
    _dirtyRect = saved.dirtyRect;
    _hasDirtyRect = saved.hasDirtyRect;
    _frameReady = saved.frameReady;
}
bool SoftwareRenderDevice::validUpload(int w, int h, int bpp, const TextureUploadData& data) {
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || !data.pixels || data.rowPitchBytes < 0 ||
        (data.rowPitchBytes && data.rowPitchBytes < w * bpp) ||
        (data.origin != TextureDataOrigin::TopLeft && data.origin != TextureDataOrigin::BottomLeft))
        return false;
    const auto row = static_cast<mstd::size_t>(w) * bpp;
    const auto pitch = data.rowPitchBytes ? static_cast<mstd::size_t>(data.rowPitchBytes) : row;
    const auto maximum = mstd::numeric_limits<mstd::size_t>::max();
    return static_cast<mstd::size_t>(h) <= maximum / row && static_cast<mstd::size_t>(h - 1) <= (maximum - row) / pitch;
}
TextureHandle SoftwareRenderDevice::createTexture(const TextureCreateInfo& info) {
    const int bpp = info.format == TextureFormat::RGBA8Unorm ? 4 : info.format == TextureFormat::A8Unorm ? 1 : 0;
    if (!bpp || !_nextTextureHandle || !validUpload(info.width, info.height, bpp, info.initialData))
        return {};
    Texture texture;
    texture.width = info.width;
    texture.height = info.height;
    texture.bytesPerPixel = bpp;
    texture.pixels.resize(static_cast<mstd::size_t>(info.width) * info.height * bpp);
    const TextureHandle handle{_nextTextureHandle++};
    _textures.emplace(handle.value, mstd::move(texture));
    updateTextureRegion(handle, 0, 0, info.width, info.height, info.initialData);
    return handle;
}
void SoftwareRenderDevice::destroyTexture(TextureHandle texture) {
    _textures.erase(texture.value); // handles never recycled; stale handles stay invalid
}
void SoftwareRenderDevice::updateTextureRegion(TextureHandle handle, int x, int y, int w, int h,
                                               const TextureUploadData& data) {
    auto it = _textures.find(handle.value);
    if (it == _textures.end())
        return;
    auto& t = it->second;
    if (!validUpload(w, h, t.bytesPerPixel, data) || x < 0 || y < 0 || w > t.width || h > t.height || x > t.width - w ||
        y > t.height - h)
        return;
    const auto pitch = static_cast<mstd::size_t>(data.rowPitchBytes ? data.rowPitchBytes : w * t.bytesPerPixel);
    for (int row = 0; row < h; ++row) {
        const int srcRow = data.origin == TextureDataOrigin::TopLeft ? row : h - row - 1;
        mstd::memcpy(t.pixels.data() + (static_cast<mstd::size_t>(y + row) * t.width + x) * t.bytesPerPixel,
                     data.pixels + srcRow * pitch, static_cast<mstd::size_t>(w) * t.bytesPerPixel);
    }
}
void SoftwareRenderDevice::submit(const RenderCommand& command) {
    if (!_frameReady || !finite(command.opacity))
        return;
    const Texture* texture = nullptr;
    if (command.texture.isValid()) {
        auto it = _textures.find(command.texture.value);
        if (it == _textures.end())
            return;
        texture = &it->second;
    }
    const Mat4 mvp = _projection * command.world;
    // Existing RenderCommand/Renderer is an affine 2D pipeline. Do not silently
    // pretend to support perspective interpolation.
    if (mvp.m[3] != 0 || mvp.m[7] != 0 || mvp.m[15] != 1)
        return;
    ClipBounds clip{0, 0, _output.width, _output.height};
    if (_hasDirtyRect) {
        clip = intersectBounds(clip, resolveTopLeftBounds(_dirtyRect));
    }
    if (command.hasScissor) {
        clip = intersectBounds(clip, resolveTopLeftBounds(command.scissor));
    }
    if (clip.empty()) {
        return;
    }

    const double opacity = mstd::clamp(static_cast<double>(command.opacity), 0.0, 1.0);
    for (mstd::size_t i = 0; i + 2 < command.vertices.size(); i += 3) {
        Vertex v[3];
        bool valid = true;
        for (int j = 0; j < 3; ++j) {
            const auto& s = command.vertices[i + j];
            const double nx =
                static_cast<double>(mvp.m[0]) * s.position.x + static_cast<double>(mvp.m[4]) * s.position.y + mvp.m[12];
            const double ny =
                static_cast<double>(mvp.m[1]) * s.position.x + static_cast<double>(mvp.m[5]) * s.position.y + mvp.m[13];
            v[j] = {(nx + 1) * _output.width * 0.5,
                    (1 - ny) * _output.height * 0.5,
                    s.uv.x,
                    s.uv.y,
                    double(s.color.r),
                    double(s.color.g),
                    double(s.color.b),
                    double(byte(s.color.a * opacity))};
            valid = valid && finite(v[j].x) && finite(v[j].y) && finite(v[j].u) && finite(v[j].v);
        }
        if (valid)
            drawTriangle(v[0], v[1], v[2], texture, clip, command.blendMode);
    }
}
void SoftwareRenderDevice::drawTriangle(Vertex a, Vertex b, Vertex c, const Texture* texture, const ClipBounds& clip,
                                        BlendMode blendMode) {
    Vertex polygon[12] = {a, b, c};
    int count = 3;
    // Clip before fixed-point conversion, so large offscreen coordinates cannot
    // overflow edge arithmetic or float-to-integer conversions.
    for (int plane = 0; plane < 4 && count; ++plane) {
        Vertex clipped[12];
        int n = 0;
        const double bound = plane == 0 ? clip.x0 : plane == 1 ? clip.x1 : plane == 2 ? clip.y0 : clip.y1;
        auto distance = [plane, bound](const Vertex& v) {
            const double p = plane < 2 ? v.x : v.y;
            return plane % 2 ? bound - p : p - bound;
        };
        Vertex prev = polygon[count - 1];
        double pd = distance(prev);
        for (int i = 0; i < count; ++i) {
            const Vertex cur = polygon[i];
            const double cd = distance(cur);
            if ((pd >= 0) != (cd >= 0)) {
                const double t = pd / (pd - cd);
                auto mix = [t](double x, double y) { return x + (y - x) * t; };
                Vertex v{mix(prev.x, cur.x), mix(prev.y, cur.y), mix(prev.u, cur.u), mix(prev.v, cur.v),
                         mix(prev.r, cur.r), mix(prev.g, cur.g), mix(prev.b, cur.b), mix(prev.a, cur.a)};
                if (plane < 2)
                    v.x = bound;
                else
                    v.y = bound;
                clipped[n++] = v;
            }
            if (cd >= 0)
                clipped[n++] = cur;
            prev = cur;
            pd = cd;
        }
        count = n;
        for (int i = 0; i < count; ++i)
            polygon[i] = clipped[i];
    }
    for (int i = 1; i + 1 < count; ++i)
        rasterize(polygon[0], polygon[i], polygon[i + 1], texture, clip, blendMode);
}
void SoftwareRenderDevice::rasterize(Vertex a, Vertex b, Vertex c, const Texture* texture, const ClipBounds& clip,
                                     BlendMode blendMode) {
    Point pa = point(a.x, a.y), pb = point(b.x, b.y), pc = point(c.x, c.y);
    auto area = edge(pa, pb, pc);
    if (!area)
        return;
    if (area < 0) {
        mstd::swap(b, c);
        mstd::swap(pb, pc);
        area = -area;
    }
    const int x0 = mstd::max(clip.x0, static_cast<int>(mstd::min(pa.x, mstd::min(pb.x, pc.x)) / subpixel));
    const int y0 = mstd::max(clip.y0, static_cast<int>(mstd::min(pa.y, mstd::min(pb.y, pc.y)) / subpixel));
    const int x1 = mstd::min(clip.x1 - 1, static_cast<int>(mstd::max(pa.x, mstd::max(pb.x, pc.x)) / subpixel));
    const int y1 = mstd::min(clip.y1 - 1, static_cast<int>(mstd::max(pa.y, mstd::max(pb.y, pc.y)) / subpixel));
    if (x0 > x1 || y0 > y1)
        return;

    const double invArea = 1.0 / static_cast<double>(area);
    const bool tlA = topLeft(pb, pc);
    const bool tlB = topLeft(pc, pa);
    const bool tlC = topLeft(pa, pb);
    const mstd::int64_t deaDx = -(pc.y - pb.y) * subpixel;
    const mstd::int64_t debDx = -(pa.y - pc.y) * subpixel;
    const mstd::int64_t decDx = -(pb.y - pa.y) * subpixel;
    const mstd::int64_t deaDy = (pc.x - pb.x) * subpixel;
    const mstd::int64_t debDy = (pa.x - pc.x) * subpixel;
    const mstd::int64_t decDy = (pb.x - pa.x) * subpixel;

    const Point p0{x0 * subpixel + subpixel / 2, y0 * subpixel + subpixel / 2};
    mstd::int64_t rowEa = edge(pb, pc, p0);
    mstd::int64_t rowEb = edge(pc, pa, p0);
    mstd::int64_t rowEc = edge(pa, pb, p0);

    const bool hasTexture = texture != nullptr;
    const bool isA8 = hasTexture && texture->bytesPerPixel == 1;
    const double texW = hasTexture ? static_cast<double>(texture->width) : 0.0;
    const double texH = hasTexture ? static_cast<double>(texture->height) : 0.0;
    const int maxTexX = hasTexture ? texture->width - 1 : 0;
    const int maxTexY = hasTexture ? texture->height - 1 : 0;

    for (int y = y0; y <= y1; ++y) {
        mstd::int64_t ea = rowEa;
        mstd::int64_t eb = rowEb;
        mstd::int64_t ec = rowEc;
        auto* rowDst = _output.pixels + static_cast<mstd::size_t>(y) * _output.rowPitchBytes;
        for (int x = x0; x <= x1; ++x, ea += deaDx, eb += debDx, ec += decDx) {
            if (ea < 0 || (!ea && !tlA) || eb < 0 || (!eb && !tlB) || ec < 0 || (!ec && !tlC))
                continue;
            const double wa = static_cast<double>(ea) * invArea;
            const double wb = static_cast<double>(eb) * invArea;
            const double wc = static_cast<double>(ec) * invArea;
            auto interpolate = [wa, wb, wc](double va, double vb, double vc) { return va * wa + vb * wb + vc * wc; };
            const double vAlpha = interpolate(a.a, b.a, c.a);
            if ((blendMode == BlendMode::AlphaBlend || blendMode == BlendMode::Additive) && vAlpha <= 0.0) {
                continue;
            }

            const double r = interpolate(a.r, b.r, c.r);
            const double g = interpolate(a.g, b.g, c.g);
            const double bl = interpolate(a.b, b.b, c.b);
            unsigned char texAlpha = 255;
            double srcR = r;
            double srcG = g;
            double srcB = bl;

            if (hasTexture) {
                const double u = mstd::clamp(interpolate(a.u, b.u, c.u), 0.0, 1.0);
                const double v = mstd::clamp(interpolate(a.v, b.v, c.v), 0.0, 1.0);
                const int tx = mstd::min(maxTexX, static_cast<int>(u * texW));
                const int ty = maxTexY - mstd::min(maxTexY, static_cast<int>(v * texH));
                const auto* texel = texture->pixels.data() +
                                    (static_cast<mstd::size_t>(ty) * texture->width + tx) * texture->bytesPerPixel;
                texAlpha = isA8 ? texel[0] : texel[3];
                if ((blendMode == BlendMode::AlphaBlend || blendMode == BlendMode::Additive) && texAlpha == 0) {
                    continue;
                }
                if (!isA8) {
                    srcR = r * (texel[0] * (1.0 / 255.0));
                    srcG = g * (texel[1] * (1.0 / 255.0));
                    srcB = bl * (texel[2] * (1.0 / 255.0));
                }
            }

            auto* dst = rowDst + static_cast<mstd::size_t>(x) * 4;
            const double alpha = (vAlpha * (1.0 / 255.0)) * (texAlpha * (1.0 / 255.0));
            switch (blendMode) {
            case BlendMode::Opaque:
                dst[0] = byte(srcR);
                dst[1] = byte(srcG);
                dst[2] = byte(srcB);
                dst[3] = byte(alpha * 255.0);
                break;
            case BlendMode::AlphaBlend:
                if (vAlpha >= 255.0 && texAlpha == 255) {
                    dst[0] = byte(srcR);
                    dst[1] = byte(srcG);
                    dst[2] = byte(srcB);
                    dst[3] = 255;
                } else {
                    const double invAlpha = 1.0 - alpha;
                    dst[0] = byte(srcR * alpha + dst[0] * invAlpha);
                    dst[1] = byte(srcG * alpha + dst[1] * invAlpha);
                    dst[2] = byte(srcB * alpha + dst[2] * invAlpha);
                    // Straight-alpha source-over, matching Vulkan. GL historically
                    // uses SRC_ALPHA for alpha too; RGB results are identical.
                    dst[3] = byte(255.0 * alpha + dst[3] * invAlpha);
                }
                break;
            case BlendMode::Additive:
                dst[0] = byte(srcR * alpha + dst[0]);
                dst[1] = byte(srcG * alpha + dst[1]);
                dst[2] = byte(srcB * alpha + dst[2]);
                dst[3] = byte(255.0 * alpha + dst[3]);
                break;
            case BlendMode::Premultiplied: {
                const double invAlpha = 1.0 - alpha;
                dst[0] = byte(srcR + dst[0] * invAlpha);
                dst[1] = byte(srcG + dst[1] * invAlpha);
                dst[2] = byte(srcB + dst[2] * invAlpha);
                dst[3] = byte(255.0 * alpha + dst[3] * invAlpha);
                break;
            }
            }
        }
        rowEa += deaDy;
        rowEb += debDy;
        rowEc += decDy;
    }
}
} // namespace zocos
