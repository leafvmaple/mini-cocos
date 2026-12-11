#include "ZCTestFramework.h"
#include "base/ZCRenderer.h"
#include "2d/ZCClippingNode.h"
#include "2d/ZCLayerColor.h"
#include "2d/ZCRenderTexture.h"
#include "base/ZCAutoreleasePool.h"
#include "base/ZCRenderer.h"
#include "platform/software/ZCSoftwareRenderDevice.h"
#include "platform/software/ZCSoftwareViewImpl.h"
#include <limits>
#include <type_traits>

static_assert(!std::is_copy_constructible<zocos::SoftwareRenderDevice>::value);
static_assert(!std::is_copy_assignable<zocos::SoftwareRenderDevice>::value);
static_assert(!std::is_move_constructible<zocos::SoftwareRenderDevice>::value);
static_assert(!std::is_move_assignable<zocos::SoftwareRenderDevice>::value);
static_assert(!std::is_copy_constructible<zocos::SoftwareViewImpl>::value);
static_assert(!std::is_copy_assignable<zocos::SoftwareViewImpl>::value);
static_assert(!std::is_move_constructible<zocos::SoftwareViewImpl>::value);
static_assert(!std::is_move_assignable<zocos::SoftwareViewImpl>::value);

using namespace zocos;
namespace {
Mat4 projection(int w = 4, int h = 4) { return Mat4::ortho(0, float(w), 0, float(h), -1, 1); }
TextureHandle solid(SoftwareRenderDevice& device, Color4B color = {}) {
    unsigned char pixels[] = {color.r, color.g, color.b, color.a};
    return device.createTexture({1, 1, TextureFormat::RGBA8Unorm, {pixels}});
}
RenderCommand quad(TextureHandle texture, float x = 0, float y = 0, float w = 4, float h = 4, Color4B color = {}) {
    RenderCommand cmd;
    cmd.texture = texture;
    cmd.vertices = {{{x, y}, {0, 0}, color}, {{x + w, y}, {1, 0}, color},     {{x + w, y + h}, {1, 1}, color},
                    {{x, y}, {0, 0}, color}, {{x + w, y + h}, {1, 1}, color}, {{x, y + h}, {0, 1}, color}};
    return cmd;
}
const unsigned char* pixel(const SoftwareRenderDevice& d, int x, int topY) {
    auto b = d.getOutputBuffer();
    return b.pixels + topY * b.rowPitchBytes + x * 4;
}
void start(SoftwareRenderDevice& d) {
    d.setClearColor({0, 0, 0, 0});
    d.beginFrame(projection(), 4, 4);
}
} // namespace

ZC_TEST(software_clipping_and_padding_sentinels) {
    unsigned char storage[16 + 4 * 23 + 16];
    mstd::memset(storage, 0xcd, sizeof(storage));
    SoftwareRenderDevice d;
    ZC_CHECK(d.setOutputBuffer({storage + 16, 4, 4, 23, 4 * 23}));
    const float extents[] = {1000.f, 1e25f};
    const Color4B colors[] = {{255, 80, 12, 255}, {21, 170, 240, 255}};
    for (int draw = 0; draw < 2; ++draw) {
        // Each magnitude must cover a freshly cleared framebuffer by itself.
        // Different colors also expose stale output from an earlier draw.
        start(d);
        const float extent = extents[draw];
        const Color4B expected = colors[draw];
        d.submit(quad(solid(d, expected), -extent, -extent, extent * 2, extent * 2));
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                const auto* result = pixel(d, x, y);
                ZC_CHECK_EQ(result[0], expected.r);
                ZC_CHECK_EQ(result[1], expected.g);
                ZC_CHECK_EQ(result[2], expected.b);
                ZC_CHECK_EQ(result[3], expected.a);
            }
            for (int x = 16; x < 23; ++x)
                ZC_CHECK_EQ(storage[16 + y * 23 + x], 0xcd);
        }
        for (int i = 0; i < 16; ++i) {
            ZC_CHECK_EQ(storage[i], 0xcd);
            ZC_CHECK_EQ(storage[16 + 4 * 23 + i], 0xcd);
        }
    }
    auto invalid = d.getOutputBuffer();
    invalid.sizeBytes = 3;
    ZC_CHECK(!d.setOutputBuffer(invalid));
    d.beginFrame(projection(), 5, 4);
    ZC_CHECK(d.getOutputBuffer().pixels == nullptr);
    d.useOwnedOutputBuffer();
    start(d);
    ZC_CHECK(d.getOutputBuffer().pixels != storage + 16);
}

ZC_TEST(software_alpha_color_and_opacity) {
    SoftwareRenderDevice d;
    start(d);
    d.submit(quad(solid(d, {255, 0, 0, 128})));
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 128);
    ZC_CHECK_EQ(pixel(d, 0, 0)[3], 128);
    d.submit(quad(solid(d, {0, 0, 255, 128})));
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 64);
    ZC_CHECK_EQ(pixel(d, 0, 0)[2], 128);
    ZC_CHECK_EQ(pixel(d, 0, 0)[3], 192);
    start(d);
    auto cmd = quad(solid(d, {255, 255, 255, 128}), 0, 0, 4, 4, {128, 64, 255, 128});
    cmd.opacity = 0.5f;
    d.submit(cmd);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 16);
    ZC_CHECK_EQ(pixel(d, 0, 0)[1], 8);
    ZC_CHECK_EQ(pixel(d, 0, 0)[2], 32);
    ZC_CHECK_EQ(pixel(d, 0, 0)[3], 32);
}

ZC_TEST(software_shared_edges_and_reversed_winding) {
    SoftwareRenderDevice d;
    auto t = solid(d, {255, 255, 255, 128});
    for (int reverse = 0; reverse < 2; ++reverse) {
        start(d);
        auto cmd = quad(t);
        if (reverse) {
            mstd::swap(cmd.vertices[0], cmd.vertices[2]);
            mstd::swap(cmd.vertices[3], cmd.vertices[5]);
        }
        d.submit(cmd);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                ZC_CHECK_EQ(pixel(d, x, y)[0], 128);
    }
    // Clipped fan triangles must also shade each covered sample once.
    start(d);
    auto cmd = quad(t, -2, -2, 8, 8);
    cmd.world = Mat4::translate(2, 2) * Mat4::rotateZ(31) * Mat4::translate(-2, -2);
    d.submit(cmd);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            ZC_CHECK_EQ(pixel(d, x, y)[0], 128);
}

ZC_TEST(software_texture_origins_and_strides) {
    // Two RGBA pixels per row plus four sentinel padding bytes.
    unsigned char top[] = {255, 0, 0, 255, 0, 255, 0, 255, 7, 7, 7, 7, 0, 0, 255, 255, 255, 255, 0, 255, 7, 7, 7, 7};
    unsigned char bottom[24];
    mstd::memcpy(bottom, top + 12, 12);
    mstd::memcpy(bottom + 12, top, 12);
    SoftwareRenderDevice d;
    for (int origin = 0; origin < 2; ++origin) {
        const auto t = d.createTexture(
            {2,
             2,
             TextureFormat::RGBA8Unorm,
             {origin ? bottom : top, 12, origin ? TextureDataOrigin::BottomLeft : TextureDataOrigin::TopLeft}});
        start(d);
        d.submit(quad(t));
        ZC_CHECK_EQ(pixel(d, 0, 0)[0], 255);
        ZC_CHECK_EQ(pixel(d, 3, 0)[1], 255);
        ZC_CHECK_EQ(pixel(d, 0, 3)[2], 255);
        ZC_CHECK_EQ(pixel(d, 3, 3)[0], 255);
        ZC_CHECK_EQ(pixel(d, 3, 3)[1], 255);
        // Upload is copied; modifying caller memory doesn't change the texture.
        d.destroyTexture(t);
    }
    ZC_CHECK_EQ(top[8], 7);
}

ZC_TEST(software_a8_updates_and_lifetime) {
    unsigned char source[] = {255, 0, 19, 0, 255, 19};
    SoftwareRenderDevice d;
    auto t = d.createTexture({2, 2, TextureFormat::A8Unorm, {source, 3}});
    ZC_CHECK(t.isValid());
    ZC_CHECK_EQ(d.getTextureCount(), 1u);
    mstd::memset(source, 0, sizeof(source));
    start(d);
    d.submit(quad(t, 0, 0, 4, 4, {30, 60, 90, 255}));
    ZC_CHECK_EQ(pixel(d, 0, 0)[1], 60);
    ZC_CHECK_EQ(pixel(d, 3, 0)[3], 0);
    unsigned char update[] = {128, 9, 64, 9}; // bottom row first
    d.updateTextureRegion(t, 1, 0, 1, 2, {update, 2, TextureDataOrigin::BottomLeft});
    start(d);
    d.submit(quad(t));
    ZC_CHECK_EQ(pixel(d, 3, 0)[0], 64);
    ZC_CHECK_EQ(pixel(d, 3, 3)[0], 128);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 255);
    ZC_CHECK_EQ(pixel(d, 0, 3)[0], 0);
    d.updateTextureRegion(t, 2147483647, 0, 1, 1, {update});
    d.updateTextureRegion(t, 0, 0, 2, 1, {update, 1});
    d.destroyTexture(t);
    d.destroyTexture(t);
    d.updateTextureRegion(t, 0, 0, 1, 1, {update});
    ZC_CHECK_EQ(d.getTextureCount(), 0u);
    auto next = solid(d);
    ZC_CHECK(next.value != t.value);
    start(d);
    d.submit(quad(t));
    ZC_CHECK_EQ(pixel(d, 0, 0)[3], 0);
    ZC_CHECK(!d.createTexture({2, 2, TextureFormat::RGBA8Unorm, {update, 1}}).isValid());
}

ZC_TEST(software_transform_batch_and_degenerate_triangles) {
    SoftwareRenderDevice d;
    auto t = solid(d, {255, 0, 0, 255});
    Renderer renderer;
    d.setClearColor({0, 0, 0, 0});
    renderer.beginFrame(projection());
    renderer.addDrawSprite(Mat4::translate(1, 1) * Mat4::scale(2, 2), {1, 1}, t, 1);
    renderer.flush(d, 4, 4);
    ZC_CHECK_EQ(pixel(d, 1, 1)[0], 255);
    ZC_CHECK_EQ(pixel(d, 2, 2)[0], 255);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 0);
    start(d);
    auto cmd = quad(t, 0, 0, 0, 4);
    cmd.vertices.push_back({{0, 0}}); // incomplete trailing primitive
    d.submit(cmd);
    cmd.vertices[0].position.x = std::numeric_limits<float>::quiet_NaN();
    d.submit(cmd);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 0);
}

ZC_TEST(software_vertex_color_interpolation_and_presenter) {
    struct Presenter : PixelBufferPresenter {
        int count{};
        void present(const PixelBuffer& b) override {
            if (b.width == 4 && b.pixels)
                ++count;
        }
    } presenter;
    SoftwareRenderDevice d(&presenter);
    start(d);
    auto cmd = quad(solid(d));
    for (auto& v : cmd.vertices)
        v.color = v.position.x == 0 ? Color4B{0, 0, 0, 255} : Color4B{};
    d.submit(cmd);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 32);
    ZC_CHECK_EQ(pixel(d, 3, 0)[0], 223);
    d.endFrame();
    ZC_CHECK_EQ(presenter.count, 1);
    d.beginFrame(projection(), 0, 4);
    d.endFrame();
    ZC_CHECK_EQ(presenter.count, 1);
}

ZC_TEST(software_rgba_subrectangle_and_uv_clamping) {
    SoftwareRenderDevice d;
    unsigned char data[16] = {};
    auto t = d.createTexture({2, 2, TextureFormat::RGBA8Unorm, {data}});
    unsigned char top[] = {12, 34, 56, 255, 78, 90, 123, 255, 9, 9, 9, 9};
    d.updateTextureRegion(t, 0, 0, 2, 1, {top, 12});
    start(d);
    d.submit(quad(t));
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 12);
    ZC_CHECK_EQ(pixel(d, 3, 0)[2], 123);
    ZC_CHECK_EQ(pixel(d, 0, 3)[3], 0);
    // Invalid update cannot partially damage the existing texture.
    d.updateTextureRegion(t, 1, 0, 2, 1, {top, 12});
    d.updateTextureRegion(t, 0, 0, 2, 1, {top, -1});
    start(d);
    auto cmd = quad(t);
    for (auto& v : cmd.vertices)
        v.uv = {-10, 10};
    d.submit(cmd);
    ZC_CHECK_EQ(pixel(d, 3, 3)[0], 12);
    ZC_CHECK_EQ(pixel(d, 3, 3)[1], 34);
}

ZC_TEST(software_scissor_and_dirty_rect_clip_clear_and_rasterization) {
    SoftwareRenderDevice d;
    auto red = solid(d, {255, 0, 0, 255});
    auto green = solid(d, {0, 255, 0, 255});

    // Full-frame draw of red across 4x4.
    d.setClearColor({0, 0, 0, 255});
    d.beginFrame(projection(4, 4), 4, 4);
    d.submit(quad(red, 0, 0, 4, 4));
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 255);
    ZC_CHECK_EQ(pixel(d, 3, 3)[0], 255);

    // Scissor bottom-left (x=1, y=0, w=2, h=2) -> TopLeft rows y=2..3, cols x=1..2.
    auto greenCmd = quad(green, 0, 0, 4, 4);
    greenCmd.hasScissor = true;
    greenCmd.scissor = ScissorRect{1, 0, 2, 2};
    d.submit(greenCmd);
    ZC_CHECK_EQ(pixel(d, 1, 2)[1], 255);
    ZC_CHECK_EQ(pixel(d, 2, 3)[1], 255);
    ZC_CHECK_EQ(pixel(d, 0, 2)[0], 255); // left of scissor stays red
    ZC_CHECK_EQ(pixel(d, 1, 1)[0], 255); // above scissor stays red

    // Dirty rect restricts beginFrame clear and subsequent draws to (x=0, y=2, w=2, h=2)
    // which is TopLeft rows y=0..1, cols x=0..1; pixels outside remain untouched.
    d.setClearColor({10, 20, 30, 255});
    d.setDirtyRect(ScissorRect{0, 2, 2, 2});
    d.beginFrame(projection(4, 4), 4, 4);
    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 10);
    ZC_CHECK_EQ(pixel(d, 0, 0)[2], 30);
    ZC_CHECK_EQ(pixel(d, 1, 2)[1], 255); // outside dirty rect preserved
    ZC_CHECK_EQ(pixel(d, 3, 0)[0], 255); // outside dirty rect preserved
    d.clearDirtyRect();
}

ZC_TEST(software_blend_modes_and_layer_color_translucent_rounded_border) {
    AutoreleasePool pool("layer color pool");
    SoftwareRenderDevice d;
    Renderer r;

    // 1. Verify all 4 BlendModes on untextured solid rects over (100, 50, 20, 255).
    d.setClearColor({100, 50, 20, 255});
    r.beginFrame(projection(16, 4));
    // AlphaBlend: (200, 100, 0) @ ~50% over (100, 50, 20) -> ~(150, 75, 10).
    r.addDrawSolidRect(Mat4::translate(0.f, 0.f), Size{4.f, 4.f}, Color4B{200, 100, 0, 128}, 1.f, 0,
                       BlendMode::AlphaBlend);
    // Additive: (100, 100, 255) @ ~50% + (100, 50, 20) -> ~(150, 100, 148).
    r.addDrawSolidRect(Mat4::translate(4.f, 0.f), Size{4.f, 4.f}, Color4B{100, 100, 255, 128}, 1.f, 0,
                       BlendMode::Additive);
    // Premultiplied: src=(80, 40, 20), a=0.5 -> 80 + 100*0.5 = 130, 40 + 50*0.5 = 65, 20 + 20*0.5 = 30.
    r.addDrawSolidRect(Mat4::translate(8.f, 0.f), Size{4.f, 4.f}, Color4B{80, 40, 20, 128}, 1.f, 0,
                       BlendMode::Premultiplied);
    // Opaque: overwrites directly without blending even when alpha < 255.
    r.addDrawSolidRect(Mat4::translate(12.f, 0.f), Size{4.f, 4.f}, Color4B{12, 34, 56, 80}, 1.f, 0, BlendMode::Opaque);
    r.flush(d, 16, 4);
    r.endFrame();

    ZC_CHECK_NEAR(pixel(d, 1, 1)[0], 150, 2);
    ZC_CHECK_NEAR(pixel(d, 1, 1)[1], 75, 2);
    ZC_CHECK_NEAR(pixel(d, 5, 1)[0], 150, 2);
    ZC_CHECK_NEAR(pixel(d, 5, 1)[1], 100, 2);
    ZC_CHECK_NEAR(pixel(d, 5, 1)[2], 148, 2);
    ZC_CHECK_NEAR(pixel(d, 9, 1)[0], 130, 2);
    ZC_CHECK_NEAR(pixel(d, 9, 1)[1], 65, 2);
    ZC_CHECK_NEAR(pixel(d, 9, 1)[2], 30, 2);
    ZC_CHECK_EQ(pixel(d, 13, 1)[0], 12);
    ZC_CHECK_EQ(pixel(d, 13, 1)[1], 34);
    ZC_CHECK_EQ(pixel(d, 13, 1)[2], 56);
    ZC_CHECK_EQ(pixel(d, 13, 1)[3], 80);

    // 2. LayerColor with rounded corners + translucent border + parent cascade opacity.
    auto* container = Node::create();
    container->setOpacity(0.5f);

    auto* panel = LayerColor::create(Color4B{200, 0, 0, 255}, 32.f, 32.f);
    panel->setAnchorPoint({0.f, 0.f});
    panel->setPosition(0.f, 0.f);
    panel->setCornerRadius(10.f);
    panel->setCornerSegments(8);
    panel->setBorderWidth(4.f);
    panel->setBorderColor(Color4B{0, 0, 200, 255});
    container->addChild(panel);

    // Background is black (0, 0, 0, 255). Container opacity 0.5 cascades to panel:
    // - Corner pixel (0, 0) lies outside the r=10 arc -> stays black (0, 0, 0).
    // - Border pixel (16, 1) -> blue @ 50% over black -> ~(0, 0, 100) (no fill overlap!).
    // - Interior center pixel (16, 16) -> red @ 50% over black -> ~(100, 0, 0).
    d.setClearColor({0, 0, 0, 255});
    r.beginFrame(projection(32, 32));
    container->visit(r, Mat4::identity());
    r.flush(d, 32, 32);
    r.endFrame();

    ZC_CHECK_EQ(pixel(d, 0, 0)[0], 0);
    ZC_CHECK_EQ(pixel(d, 0, 0)[2], 0);
    ZC_CHECK_EQ(pixel(d, 16, 1)[0], 0);
    ZC_CHECK_NEAR(pixel(d, 16, 1)[2], 100, 2);
    ZC_CHECK_NEAR(pixel(d, 16, 16)[0], 100, 2);
    ZC_CHECK_EQ(pixel(d, 16, 16)[2], 0);
}

ZC_TEST(software_clipping_node_nested_and_toggle) {
    AutoreleasePool pool("clipping node pool");
    SoftwareRenderDevice d;
    Renderer r;

    auto* root = Node::create();

    // Outer ClippingNode covers bottom-left [4..28, 4..28] in a 32x32 framebuffer.
    auto* outerClip = ClippingNode::create();
    outerClip->setAnchorPoint({0.f, 0.f});
    outerClip->setPosition(4.f, 4.f);
    outerClip->setContentSize({24.f, 24.f});
    root->addChild(outerClip);

    // Oversized red panel spanning the entire 32x32 framebuffer in world space.
    auto* redPanel = LayerColor::create(Color4B{255, 0, 0, 255}, 32.f, 32.f);
    redPanel->setAnchorPoint({0.f, 0.f});
    redPanel->setPosition(-4.f, -4.f);
    outerClip->addChild(redPanel);

    // Nested inner ClippingNode at world [12..30, 12..30]; intersection with outer is [12..28, 12..28].
    auto* innerClip = ClippingNode::create(Rect{0.f, 0.f, 18.f, 18.f});
    innerClip->setAnchorPoint({0.f, 0.f});
    innerClip->setPosition(8.f, 8.f); // world (12, 12)
    outerClip->addChild(innerClip);

    auto* bluePanel = LayerColor::create(Color4B{0, 0, 255, 255}, 32.f, 32.f);
    bluePanel->setAnchorPoint({0.f, 0.f});
    bluePanel->setPosition(-12.f, -12.f);
    innerClip->addChild(bluePanel);

    // Disjoint nested ClippingNode outside outerClip: intersection is empty -> culled completely.
    auto* disjointClip = ClippingNode::create(Rect{0.f, 0.f, 2.f, 2.f});
    disjointClip->setAnchorPoint({0.f, 0.f});
    disjointClip->setPosition(-4.f, -4.f); // world [0..2, 0..2]
    outerClip->addChild(disjointClip);

    auto* greenPanel = LayerColor::create(Color4B{0, 255, 0, 255}, 32.f, 32.f);
    greenPanel->setAnchorPoint({0.f, 0.f});
    disjointClip->addChild(greenPanel);

    // Sibling after outerClip must be unclipped (scissor properly popped).
    auto* cornerDot = LayerColor::create(Color4B{0, 200, 0, 255}, 2.f, 2.f);
    cornerDot->setAnchorPoint({0.f, 0.f});
    cornerDot->setPosition(0.f, 30.f); // TopLeft y=0..1, x=0..1
    root->addChild(cornerDot);

    d.setClearColor({0, 0, 0, 255});
    r.beginFrame(projection(32, 32));
    root->visit(r, Mat4::identity());
    r.flush(d, 32, 32);
    r.endFrame();

    // Note: pixel(d, x, topLeftY); worldY = 31 - topLeftY.
    // (1, 30) -> world (1, 1): outside outerClip, disjoint green culled -> stays black.
    ZC_CHECK_EQ(pixel(d, 1, 30)[0], 0);
    ZC_CHECK_EQ(pixel(d, 1, 30)[1], 0);
    ZC_CHECK_EQ(pixel(d, 1, 30)[2], 0);
    // (8, 23) -> world (8, 8): inside outerClip [4..28], outside innerClip [12..28] -> red.
    ZC_CHECK_EQ(pixel(d, 8, 23)[0], 255);
    ZC_CHECK_EQ(pixel(d, 8, 23)[2], 0);
    // (16, 15) -> world (16, 16): inside intersection [12..28, 12..28] -> blue.
    ZC_CHECK_EQ(pixel(d, 16, 15)[0], 0);
    ZC_CHECK_EQ(pixel(d, 16, 15)[2], 255);
    // (29, 2) -> world (29, 29): inside innerClip [12..30] but outside outerClip [4..28] -> black.
    ZC_CHECK_EQ(pixel(d, 29, 2)[0], 0);
    ZC_CHECK_EQ(pixel(d, 29, 2)[2], 0);
    // (0, 0) -> world (0, 31): sibling cornerDot rendered unclipped -> green.
    ZC_CHECK_EQ(pixel(d, 0, 0)[1], 200);

    // Disabling clipping on outerClip lets both redPanel (at world (3, 1)) and
    // disjointClip's greenPanel (at world (1, 1), previously culled) render.
    outerClip->setClippingEnabled(false);
    d.setClearColor({0, 0, 0, 255});
    r.beginFrame(projection(32, 32));
    root->visit(r, Mat4::identity());
    r.flush(d, 32, 32);
    r.endFrame();

    ZC_CHECK_EQ(pixel(d, 3, 30)[0], 255);
    ZC_CHECK_EQ(pixel(d, 1, 30)[1], 255);
}

ZC_TEST(software_render_texture_group_opacity_no_bleed_and_caching) {
    SoftwareRenderDevice d;
    Renderer r;
    {
        AutoreleasePool pool("render texture window pool");
        auto* root = Node::create();

        // 16x16 offscreen window surface at world (4, 4) with 50% window-level opacity.
        auto* window = RenderTexture::create(d, 16, 16);
        ZC_CHECK(window != nullptr);
        window->setAnchorPoint({0.f, 0.f});
        window->setPosition(4.f, 4.f);
        window->setOpacity(0.5f);
        root->addChild(window);

        // Full red background inside window (z=0), overlapped on its top half [y=8..16]
        // by an opaque blue header (z=1).
        auto* bg = LayerColor::create(Color4B{200, 0, 0, 255}, 16.f, 16.f);
        bg->setAnchorPoint({0.f, 0.f});
        window->addChild(bg, 0);

        auto* header = LayerColor::create(Color4B{0, 0, 200, 255}, 16.f, 8.f);
        header->setAnchorPoint({0.f, 0.f});
        header->setPosition(0.f, 8.f);
        window->addChild(header, 1);

        // Frame 1: capture children once and composite at 50% over green desktop (0, 100, 0).
        d.setClearColor({0, 100, 0, 255});
        r.beginFrame(projection(32, 32));
        root->visit(r, Mat4::identity());
        r.flush(d, 32, 32);
        r.endFrame();

        ZC_CHECK_EQ(window->getCaptureCount(), static_cast<mstd::size_t>(1));

        // Top half of window: world (10, 16) -> TopLeft (10, 15).
        // True group opacity: blue completely occludes red inside the offscreen buffer,
        // so compositing at 50% over (0, 100, 0) yields (0, 50, 100) with ZERO red bleed!
        ZC_CHECK_EQ(pixel(d, 10, 15)[0], 0);
        ZC_CHECK_NEAR(pixel(d, 10, 15)[1], 50, 2);
        ZC_CHECK_NEAR(pixel(d, 10, 15)[2], 100, 2);

        // Bottom half of window: world (10, 8) -> TopLeft (10, 23).
        // Red @ 50% over green (0, 100, 0) yields (100, 50, 0) and proves upright Y orientation.
        ZC_CHECK_NEAR(pixel(d, 10, 23)[0], 100, 2);
        ZC_CHECK_NEAR(pixel(d, 10, 23)[1], 50, 2);
        ZC_CHECK_EQ(pixel(d, 10, 23)[2], 0);

        // Outside window: desktop green untouched.
        ZC_CHECK_EQ(pixel(d, 1, 30)[1], 100);

        // Frame 2: dragging and changing opacity reuses the cached surface (no recapture).
        window->setPosition(12.f, 4.f);
        window->setOpacity(1.f);
        d.setClearColor({0, 100, 0, 255});
        r.beginFrame(projection(32, 32));
        root->visit(r, Mat4::identity());
        r.flush(d, 32, 32);
        r.endFrame();

        ZC_CHECK_EQ(window->getCaptureCount(), static_cast<mstd::size_t>(1));
        ZC_CHECK_EQ(pixel(d, 20, 15)[0], 0);
        ZC_CHECK_EQ(pixel(d, 20, 15)[2], 200);
        ZC_CHECK_EQ(pixel(d, 20, 23)[0], 200);
        ZC_CHECK_EQ(pixel(d, 6, 23)[1], 100); // old area back to desktop green

        // Frame 3: markDirty() triggers recapture with updated child color.
        bg->setColor(Color4B{0, 220, 0, 255});
        window->markDirty();
        d.setClearColor({0, 0, 0, 255});
        r.beginFrame(projection(32, 32));
        root->visit(r, Mat4::identity());
        r.flush(d, 32, 32);
        r.endFrame();

        ZC_CHECK_EQ(window->getCaptureCount(), static_cast<mstd::size_t>(2));
        ZC_CHECK_EQ(pixel(d, 20, 23)[1], 220);
    }
    // RenderTexture destructor destroys its offscreen texture cleanly.
    ZC_CHECK_EQ(d.getTextureCount(), static_cast<mstd::size_t>(0));
}

ZC_TEST(software_render_texture_premultiplied_translucent_and_nested) {
    SoftwareRenderDevice d;
    Renderer r;
    AutoreleasePool pool("render texture premultiplied pool");

    // 1. Explicit capture of a 50% translucent red panel into transparent offscreen buffer,
    // then composited at 50% window opacity over white (255, 255, 255).
    // Effective alpha = 0.25 -> expected RGB = (200*0.25 + 255*0.75, 255*0.75, 255*0.75) = (241, 191, 191).
    auto* rt = RenderTexture::create(d, 16, 16);
    ZC_CHECK(rt != nullptr);
    rt->setAnchorPoint({0.f, 0.f});
    rt->setPosition(0.f, 0.f);
    rt->setOpacity(0.5f);

    auto* translucentPanel = LayerColor::create(Color4B{200, 0, 0, 128}, 16.f, 16.f);
    translucentPanel->setAnchorPoint({0.f, 0.f});
    ZC_CHECK(rt->capture(*translucentPanel, Color4B{0, 0, 0, 0}));

    d.setClearColor({255, 255, 255, 255});
    r.beginFrame(projection(16, 16));
    rt->visit(r, Mat4::identity());
    r.flush(d, 16, 16);
    r.endFrame();

    ZC_CHECK_NEAR(pixel(d, 8, 8)[0], 241, 3);
    ZC_CHECK_NEAR(pixel(d, 8, 8)[1], 191, 3);
    ZC_CHECK_NEAR(pixel(d, 8, 8)[2], 191, 3);

    // 2. Nested RenderTexture: inner opaque blue surface at 50% inside outer surface at 100%
    // over black background -> (0, 0, 100).
    auto* outer = RenderTexture::create(d, 16, 16);
    auto* inner = RenderTexture::create(d, 8, 8);
    outer->setAnchorPoint({0.f, 0.f});
    inner->setAnchorPoint({0.f, 0.f});
    inner->setPosition(4.f, 4.f);
    inner->setOpacity(0.5f);

    auto* blueBox = LayerColor::create(Color4B{0, 0, 200, 255}, 8.f, 8.f);
    blueBox->setAnchorPoint({0.f, 0.f});
    inner->addChild(blueBox);
    outer->addChild(inner);

    d.setClearColor({0, 0, 0, 255});
    r.beginFrame(projection(16, 16));
    outer->visit(r, Mat4::identity());
    r.flush(d, 16, 16);
    r.endFrame();

    ZC_CHECK_EQ(pixel(d, 8, 8)[0], 0);
    ZC_CHECK_NEAR(pixel(d, 8, 8)[2], 100, 2);
    ZC_CHECK_EQ(pixel(d, 1, 1)[2], 0);
}
