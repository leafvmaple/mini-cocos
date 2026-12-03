#include "ZCTestFramework.h"

#include "base/ZCRenderDevice.h"
#include "base/ZCRenderer.h"
#include "base/ZCStd.h"

using namespace zocos;

namespace {
// Records what the Renderer hands the device after sorting and batching.
struct FakeDevice : public RenderDevice {
    int beginFrames{};
    int endFrames{};
    mstd::vector<mstd::uint32_t> drawTextureValues;
    mstd::vector<mstd::size_t> drawVertexCounts;
    mstd::vector<float> drawOpacities;
    mstd::vector<mstd::uint8_t> firstVertexAlphas;
    mstd::vector<mstd::vector<mstd::uint8_t>> vertexAlphasPerDraw;
    mstd::vector<bool> drawHasScissor;
    mstd::vector<ScissorRect> drawScissors;
    mstd::vector<BlendMode> drawBlendModes;

    void beginFrame(const Mat4&, int, int) override { ++beginFrames; }
    void submit(const RenderCommand& command) override {
        drawTextureValues.push_back(command.texture.value);
        drawVertexCounts.push_back(command.vertices.size());
        drawOpacities.push_back(command.opacity);
        firstVertexAlphas.push_back(command.vertices.empty() ? 0 : command.vertices[0].color.a);
        mstd::vector<mstd::uint8_t> alphas;
        alphas.reserve(command.vertices.size());
        for (const auto& v : command.vertices) {
            alphas.push_back(v.color.a);
        }
        vertexAlphasPerDraw.push_back(mstd::move(alphas));
        drawHasScissor.push_back(command.hasScissor);
        drawScissors.push_back(command.scissor);
        drawBlendModes.push_back(command.blendMode);
    }
    void endFrame() override { ++endFrames; }

    TextureHandle createTexture(const TextureCreateInfo&) override { return {}; }
    void destroyTexture(TextureHandle) override {}
    void updateTextureRegion(TextureHandle, int, int, int, int, const TextureUploadData&) override {
    }
};

mstd::vector<QuadVertex> unitQuad() {
    mstd::vector<QuadVertex> quad;
    const float pts[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (const auto& p : pts) {
        QuadVertex v;
        v.position = {p[0], p[1]};
        quad.push_back(v);
    }
    return quad;
}
} // namespace

ZC_TEST(renderer_merges_same_texture_quads) {
    Renderer renderer;
    FakeDevice device;
    TextureHandle tex;
    tex.value = 7;
    const auto quad = unitQuad();

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), tex, quad, 1.f);
    renderer.addDrawQuads(Mat4::identity(), tex, quad, 1.f);
    renderer.addDrawQuads(Mat4::identity(), tex, quad, 1.f);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.beginFrames, 1);
    ZC_CHECK_EQ(device.endFrames, 1);
    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(1)); // one merged draw
    ZC_CHECK_EQ(device.drawVertexCounts[0], static_cast<mstd::size_t>(18));    // 3 quads * 6
}

ZC_TEST(renderer_splits_different_textures) {
    Renderer renderer;
    FakeDevice device;
    const auto quad = unitQuad();
    TextureHandle a;
    a.value = 1;
    TextureHandle b;
    b.value = 2;

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), a, quad, 1.f);
    renderer.addDrawQuads(Mat4::identity(), b, quad, 1.f);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(2));
}

ZC_TEST(renderer_preserves_submission_order_across_interleaved_textures) {
    Renderer renderer;
    FakeDevice device;
    const auto quad = unitQuad();
    TextureHandle lowId;
    lowId.value = 1;
    TextureHandle highId;
    highId.value = 2;

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), highId, quad, 1.f, makeRenderSortKey(0, 0, 0));
    renderer.addDrawQuads(Mat4::identity(), highId, quad, 1.f, makeRenderSortKey(0, 0, 0));
    renderer.addDrawQuads(Mat4::identity(), lowId, quad, 1.f, makeRenderSortKey(0, 0, 0));
    renderer.addDrawQuads(Mat4::identity(), highId, quad, 1.f, makeRenderSortKey(0, 0, 0));
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawTextureValues.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK_EQ(device.drawTextureValues[0], static_cast<mstd::uint32_t>(2));
    ZC_CHECK_EQ(device.drawTextureValues[1], static_cast<mstd::uint32_t>(1));
    ZC_CHECK_EQ(device.drawTextureValues[2], static_cast<mstd::uint32_t>(2));
    ZC_CHECK_EQ(device.drawVertexCounts[0], static_cast<mstd::size_t>(12));
    ZC_CHECK_EQ(device.drawVertexCounts[1], static_cast<mstd::size_t>(6));
    ZC_CHECK_EQ(device.drawVertexCounts[2], static_cast<mstd::size_t>(6));
}

ZC_TEST(renderer_orders_by_layer_and_signed_global_z_without_merging_across_layers) {
    constexpr RenderLayer kLayer0 = 0;
    constexpr RenderLayer kLayer1 = 1;
    constexpr RenderLayer kLayer2 = 2;
    constexpr RenderLayer kLayer3 = 3;

    Renderer renderer;
    FakeDevice device;
    const auto quad = unitQuad();
    TextureHandle texLayer2{10};
    TextureHandle texLayer1Neg{20};
    TextureHandle texLayer1Zero{30};
    TextureHandle texLayer1Pos{40};
    TextureHandle texLayer0{50};
    TextureHandle texLayer3{60};
    TextureHandle sharedTex{77};

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), texLayer3, quad, 1.f,
                          makeRenderSortKey(kLayer3, encodeGlobalZOrder(-5)));
    renderer.addDrawQuads(Mat4::identity(), texLayer2, quad, 1.f,
                          makeRenderSortKey(kLayer2, encodeGlobalZOrder(-100)));
    renderer.addDrawQuads(Mat4::identity(), texLayer1Pos, quad, 1.f,
                          makeRenderSortKey(kLayer1, encodeGlobalZOrder(5)));
    renderer.addDrawQuads(Mat4::identity(), texLayer1Neg, quad, 1.f,
                          makeRenderSortKey(kLayer1, encodeGlobalZOrder(-10)));
    renderer.addDrawQuads(Mat4::identity(), texLayer1Zero, quad, 1.f,
                          makeRenderSortKey(kLayer1, encodeGlobalZOrder(0)));
    renderer.addDrawQuads(Mat4::identity(), texLayer0, quad, 1.f,
                          makeRenderSortKey(kLayer0, encodeGlobalZOrder(100)));
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawTextureValues.size(), static_cast<mstd::size_t>(6));
    ZC_CHECK_EQ(device.drawTextureValues[0], static_cast<mstd::uint32_t>(50)); // layer 0
    ZC_CHECK_EQ(device.drawTextureValues[1], static_cast<mstd::uint32_t>(20)); // layer 1, z=-10
    ZC_CHECK_EQ(device.drawTextureValues[2], static_cast<mstd::uint32_t>(30)); // layer 1, z=0
    ZC_CHECK_EQ(device.drawTextureValues[3], static_cast<mstd::uint32_t>(40)); // layer 1, z=+5
    ZC_CHECK_EQ(device.drawTextureValues[4], static_cast<mstd::uint32_t>(10)); // layer 2
    ZC_CHECK_EQ(device.drawTextureValues[5], static_cast<mstd::uint32_t>(60)); // layer 3

    // Same texture across different render layers stays split at layer boundaries.
    FakeDevice layerDevice;
    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), sharedTex, quad, 1.f,
                          makeRenderSortKey(kLayer1, encodeGlobalZOrder(0)));
    renderer.addDrawQuads(Mat4::identity(), sharedTex, quad, 1.f,
                          makeRenderSortKey(kLayer1, encodeGlobalZOrder(1)));
    renderer.addDrawQuads(Mat4::identity(), sharedTex, quad, 1.f,
                          makeRenderSortKey(kLayer2, encodeGlobalZOrder(0)));
    renderer.flush(layerDevice, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(layerDevice.drawVertexCounts.size(), static_cast<mstd::size_t>(2));
    ZC_CHECK_EQ(layerDevice.drawVertexCounts[0], static_cast<mstd::size_t>(12));
    ZC_CHECK_EQ(layerDevice.drawVertexCounts[1], static_cast<mstd::size_t>(6));
}

ZC_TEST(renderer_batches_sprites_sharing_a_texture) {
    Renderer renderer;
    FakeDevice device;
    TextureHandle tex;
    tex.value = 5;

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 1.f);
    renderer.addDrawSprite(Mat4::translate(20.f, 0.f), Size{10.f, 10.f}, tex, 1.f);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(1)); // 2 sprites, 1 draw
    ZC_CHECK_EQ(device.drawVertexCounts[0], static_cast<mstd::size_t>(12));    // 2 * 6
}

ZC_TEST(renderer_skips_invalid_texture) {
    Renderer renderer;
    FakeDevice device;
    TextureHandle invalid; // value == 0
    const auto quad = unitQuad();

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawQuads(Mat4::identity(), invalid, quad, 1.f);
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, invalid, 1.f);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(0));
}

ZC_TEST(renderer_global_opacity_applies_to_quads_and_sprites) {
    Renderer renderer;
    FakeDevice device;
    TextureHandle tex;
    tex.value = 9;

    renderer.beginFrame(Mat4::identity());
    renderer.setGlobalOpacity(0.5f);
    renderer.addDrawQuads(Mat4::identity(), tex, unitQuad(), 0.8f);
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 0.5f);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    // Both paths fold opacity into vertex alpha and merge into one draw call.
    ZC_CHECK_EQ(device.drawOpacities.size(), static_cast<mstd::size_t>(1));
    ZC_CHECK_NEAR(device.drawOpacities[0], 1.f, 1e-5);
    ZC_CHECK_EQ(device.drawVertexCounts[0], static_cast<mstd::size_t>(12));
    ZC_CHECK_EQ(device.vertexAlphasPerDraw[0][0], static_cast<mstd::uint8_t>(102));
    ZC_CHECK_EQ(device.vertexAlphasPerDraw[0][6], static_cast<mstd::uint8_t>(64));
    ZC_CHECK_NEAR(renderer.getGlobalOpacity(), 1.f, 1e-5);
}

ZC_TEST(renderer_scissor_stack_intersects_and_splits_batches) {
    Renderer renderer;
    FakeDevice device;
    TextureHandle tex{11};

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 1.f);
    renderer.pushScissor(ScissorRect{10, 20, 100, 80});
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 1.f);
    renderer.pushScissor(ScissorRect{50, 10, 100, 50});
    // Intersection of [10..110, 20..100] and [50..150, 10..60] is [50..110, 20..60].
    ZC_CHECK(renderer.hasActiveScissor());
    ZC_CHECK_EQ(renderer.getActiveScissor().x, 50);
    ZC_CHECK_EQ(renderer.getActiveScissor().y, 20);
    ZC_CHECK_EQ(renderer.getActiveScissor().width, 60);
    ZC_CHECK_EQ(renderer.getActiveScissor().height, 40);
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 1.f);
    renderer.addDrawSprite(Mat4::identity(), Size{10.f, 10.f}, tex, 1.f);
    renderer.popScissor();
    renderer.popScissor();
    ZC_CHECK(!renderer.hasActiveScissor());
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK(!device.drawHasScissor[0]);
    ZC_CHECK(device.drawHasScissor[1]);
    ZC_CHECK_EQ(device.drawScissors[1].x, 10);
    ZC_CHECK_EQ(device.drawScissors[1].width, 100);
    ZC_CHECK(device.drawHasScissor[2]);
    ZC_CHECK_EQ(device.drawScissors[2].x, 50);
    ZC_CHECK_EQ(device.drawScissors[2].width, 60);
    ZC_CHECK_EQ(device.drawVertexCounts[2], static_cast<mstd::size_t>(12));
}

ZC_TEST(renderer_batches_solid_rects_and_splits_by_blend_mode) {
    Renderer renderer;
    FakeDevice device;

    renderer.beginFrame(Mat4::identity());
    renderer.addDrawSolidRect(Mat4::identity(), Size{20.f, 20.f}, Color4B{255, 0, 0, 128}, 1.f, 0,
                              BlendMode::AlphaBlend);
    renderer.addDrawSolidRect(Mat4::identity(), Size{20.f, 20.f}, Color4B{0, 255, 0, 128}, 1.f, 0,
                              BlendMode::AlphaBlend);
    renderer.addDrawSolidRect(Mat4::identity(), Size{20.f, 20.f}, Color4B{0, 0, 255, 255}, 1.f, 0,
                              BlendMode::Additive);
    renderer.addDrawSolidRect(Mat4::identity(), Size{20.f, 20.f}, Color4B{10, 20, 30, 255}, 1.f, 0,
                              BlendMode::Opaque);
    renderer.flush(device, 800, 600);
    renderer.endFrame();

    ZC_CHECK_EQ(device.drawVertexCounts.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK_EQ(device.drawTextureValues[0], static_cast<mstd::uint32_t>(0));
    ZC_CHECK_EQ(device.drawVertexCounts[0], static_cast<mstd::size_t>(12));
    ZC_CHECK(device.drawBlendModes[0] == BlendMode::AlphaBlend);
    ZC_CHECK(device.drawBlendModes[1] == BlendMode::Additive);
    ZC_CHECK(device.drawBlendModes[2] == BlendMode::Opaque);
}
