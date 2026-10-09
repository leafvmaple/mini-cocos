#include "platform/software/ZCSoftwareRenderDevice.h"

namespace zocos {
namespace {
bool finite(double n) {
    return n == n && n <= mstd::numeric_limits<double>::max() &&
           n >= -mstd::numeric_limits<double>::max();
}
unsigned char byte(double n) {
    return static_cast<unsigned char>(mstd::clamp(n, 0.0, 255.0) + 0.5);
}
// Fixed subpixel grid makes the same shared edge exactly complementary in
// either direction, including after viewport clipping and reversed winding.
constexpr mstd::int64_t subpixel = 256;
struct Point {
    mstd::int64_t x, y;
};
Point point(double x, double y) {
    return {static_cast<mstd::int64_t>(x * subpixel + 0.5),
            static_cast<mstd::int64_t>(y * subpixel + 0.5)};
}
mstd::int64_t edge(Point a, Point b, Point p) {
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}
bool topLeft(Point a, Point b) { return b.y < a.y || (b.y == a.y && b.x > a.x); }
} // namespace

bool SoftwareRenderDevice::validBuffer(const PixelBuffer& b) {
    // Limit guarantees exact fixed-point edge arithmetic within int64_t.
    if (!b.pixels || b.width <= 0 || b.height <= 0 || b.width > 32768 || b.height > 32768 ||
        b.format != PixelFormat::RGBA8Unorm ||
        b.rowPitchBytes < static_cast<mstd::size_t>(b.width) * 4)
        return false;
    const auto row = static_cast<mstd::size_t>(b.width) * 4;
    return b.sizeBytes >= row &&
           static_cast<mstd::size_t>(b.height - 1) <= (b.sizeBytes - row) / b.rowPitchBytes;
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
    for (int y = 0; y < height; ++y) {
        auto* row = _output.pixels + y * _output.rowPitchBytes;
        for (int x = 0; x < width; ++x) {
            row[x * 4] = _clearColor.r;
            row[x * 4 + 1] = _clearColor.g;
            row[x * 4 + 2] = _clearColor.b;
            row[x * 4 + 3] = _clearColor.a;
        }
    }
}
void SoftwareRenderDevice::endFrame() {
    if (_frameReady && _presenter)
        _presenter->present(_output);
}
bool SoftwareRenderDevice::validUpload(int w, int h, int bpp, const TextureUploadData& data) {
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || !data.pixels || data.rowPitchBytes < 0 ||
        (data.rowPitchBytes && data.rowPitchBytes < w * bpp) ||
        (data.origin != TextureDataOrigin::TopLeft && data.origin != TextureDataOrigin::BottomLeft))
        return false;
    const auto row = static_cast<mstd::size_t>(w) * bpp;
    const auto pitch = data.rowPitchBytes ? static_cast<mstd::size_t>(data.rowPitchBytes) : row;
    const auto maximum = mstd::numeric_limits<mstd::size_t>::max();
    return static_cast<mstd::size_t>(h) <= maximum / row &&
           static_cast<mstd::size_t>(h - 1) <= (maximum - row) / pitch;
}
TextureHandle SoftwareRenderDevice::createTexture(const TextureCreateInfo& info) {
    const int bpp = info.format == TextureFormat::RGBA8Unorm ? 4
                    : info.format == TextureFormat::A8Unorm  ? 1
                                                             : 0;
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
    if (!validUpload(w, h, t.bytesPerPixel, data) || x < 0 || y < 0 || w > t.width ||
        h > t.height || x > t.width - w || y > t.height - h)
        return;
    const auto pitch =
        static_cast<mstd::size_t>(data.rowPitchBytes ? data.rowPitchBytes : w * t.bytesPerPixel);
    for (int row = 0; row < h; ++row) {
        const int srcRow = data.origin == TextureDataOrigin::TopLeft ? row : h - row - 1;
        mstd::memcpy(t.pixels.data() +
                         (static_cast<mstd::size_t>(y + row) * t.width + x) * t.bytesPerPixel,
                     data.pixels + srcRow * pitch, static_cast<mstd::size_t>(w) * t.bytesPerPixel);
    }
}
void SoftwareRenderDevice::submit(const RenderCommand& command) {
    if (!_frameReady || !finite(command.opacity))
        return;
    auto it = _textures.find(command.texture.value);
    if (it == _textures.end())
        return;
    const Mat4 mvp = _projection * command.world;
    // Existing RenderCommand/Renderer is an affine 2D pipeline. Do not silently
    // pretend to support perspective interpolation.
    if (mvp.m[3] != 0 || mvp.m[7] != 0 || mvp.m[15] != 1)
        return;
    const double opacity = mstd::clamp(static_cast<double>(command.opacity), 0.0, 1.0);
    for (mstd::size_t i = 0; i + 2 < command.vertices.size(); i += 3) {
        Vertex v[3];
        bool valid = true;
        for (int j = 0; j < 3; ++j) {
            const auto& s = command.vertices[i + j];
            const double nx = static_cast<double>(mvp.m[0]) * s.position.x +
                              static_cast<double>(mvp.m[4]) * s.position.y + mvp.m[12];
            const double ny = static_cast<double>(mvp.m[1]) * s.position.x +
                              static_cast<double>(mvp.m[5]) * s.position.y + mvp.m[13];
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
            drawTriangle(v[0], v[1], v[2], it->second);
    }
}
void SoftwareRenderDevice::drawTriangle(Vertex a, Vertex b, Vertex c, const Texture& texture) {
    Vertex polygon[12] = {a, b, c};
    int count = 3;
    // Clip before fixed-point conversion, so large offscreen coordinates cannot
    // overflow edge arithmetic or float-to-integer conversions.
    for (int plane = 0; plane < 4 && count; ++plane) {
        Vertex clipped[12];
        int n = 0;
        const double bound = plane == 1 ? _output.width : plane == 3 ? _output.height : 0;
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
                Vertex v{mix(prev.x, cur.x), mix(prev.y, cur.y), mix(prev.u, cur.u),
                         mix(prev.v, cur.v), mix(prev.r, cur.r), mix(prev.g, cur.g),
                         mix(prev.b, cur.b), mix(prev.a, cur.a)};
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
        rasterize(polygon[0], polygon[i], polygon[i + 1], texture);
}
void SoftwareRenderDevice::rasterize(Vertex a, Vertex b, Vertex c, const Texture& texture) {
    Point pa = point(a.x, a.y), pb = point(b.x, b.y), pc = point(c.x, c.y);
    auto area = edge(pa, pb, pc);
    if (!area)
        return;
    if (area < 0) {
        mstd::swap(b, c);
        mstd::swap(pb, pc);
        area = -area;
    }
    const int x0 =
        mstd::max(0, static_cast<int>(mstd::min(pa.x, mstd::min(pb.x, pc.x)) / subpixel));
    const int y0 =
        mstd::max(0, static_cast<int>(mstd::min(pa.y, mstd::min(pb.y, pc.y)) / subpixel));
    const int x1 = mstd::min(_output.width - 1,
                             static_cast<int>(mstd::max(pa.x, mstd::max(pb.x, pc.x)) / subpixel));
    const int y1 = mstd::min(_output.height - 1,
                             static_cast<int>(mstd::max(pa.y, mstd::max(pb.y, pc.y)) / subpixel));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const Point p{x * subpixel + subpixel / 2, y * subpixel + subpixel / 2};
            const auto ea = edge(pb, pc, p), eb = edge(pc, pa, p), ec = edge(pa, pb, p);
            if (ea < 0 || (!ea && !topLeft(pb, pc)) || eb < 0 || (!eb && !topLeft(pc, pa)) ||
                ec < 0 || (!ec && !topLeft(pa, pb)))
                continue;
            const double wa = double(ea) / area, wb = double(eb) / area, wc = double(ec) / area;
            auto interpolate = [wa, wb, wc](double va, double vb, double vc) {
                return va * wa + vb * wb + vc * wc;
            };
            const double u = mstd::clamp(interpolate(a.u, b.u, c.u), 0.0, 1.0);
            const double v = mstd::clamp(interpolate(a.v, b.v, c.v), 0.0, 1.0);
            const int tx = mstd::min(texture.width - 1, static_cast<int>(u * texture.width));
            const int ty = texture.height - 1 -
                           mstd::min(texture.height - 1, static_cast<int>(v * texture.height));
            const auto* texel =
                texture.pixels.data() +
                (static_cast<mstd::size_t>(ty) * texture.width + tx) * texture.bytesPerPixel;
            const double alpha = interpolate(a.a, b.a, c.a) / 255.0 *
                                 (texture.bytesPerPixel == 1 ? texel[0] : texel[3]) / 255.0;
            auto* dst = _output.pixels + y * _output.rowPitchBytes + x * 4;
            const double colors[] = {interpolate(a.r, b.r, c.r), interpolate(a.g, b.g, c.g),
                                     interpolate(a.b, b.b, c.b)};
            for (int k = 0; k < 3; ++k) {
                const double src =
                    colors[k] * (texture.bytesPerPixel == 1 ? 1.0 : texel[k] / 255.0);
                dst[k] = byte(src * alpha + dst[k] * (1 - alpha));
            }
            // Straight-alpha source-over, matching Vulkan. GL historically
            // uses SRC_ALPHA for alpha too; RGB results are identical.
            dst[3] = byte(255 * alpha + dst[3] * (1 - alpha));
        }
    }
}
} // namespace zocos
