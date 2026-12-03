#pragma once

#include "base/ZCRenderCommand.h"
#include "2d/ZCNode.h"

namespace zocos {

class Director;
class Renderer;

class Sprite : public Node {
public:
    [[nodiscard]] static Sprite* create(Director& director);
    [[nodiscard]] static Sprite* createWithFile(Director& director, const char* path);

    ~Sprite() override;

    bool init() override;

    bool initWithFile(const char* path);
    void initWithCheckerboard();
    void setTextureRect(const Rect& rect, bool resetSize = true);
    const Rect& getTextureRect() const noexcept { return _textureRect; }
    const Size& getTextureSize() const noexcept { return _texturePixelSize; }
    void setBlendMode(BlendMode mode) noexcept { _blendMode = mode; }
    BlendMode getBlendMode() const noexcept { return _blendMode; }

    void draw(Renderer& renderer, const Mat4& world) override;

protected:
    explicit Sprite(Director& director);

private:
    void releaseTexture();

    Director& _director;
    TextureHandle _texture{};
    Size _texturePixelSize{};
    Rect _textureRect{};
    BlendMode _blendMode{BlendMode::AlphaBlend};
    bool _hasTextureRect{};
    bool _ready{};
};

} // namespace zocos
