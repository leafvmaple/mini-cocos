#pragma once

#include "base/ZCRefPtr.h"
#include "base/ZCRenderCommand.h"
#include "2d/ZCNode.h"

#include "base/ZCStd.h"

namespace zocos {

class Director;
class Renderer;
class FontAtlas;

// Per-character layout record produced by Label::updateContent(), in the same
// spirit as cocos2d-x's LetterInfo. Coordinates are in label-local space
// (Y-up, origin at bottom-left) and point at the top-left corner of the glyph
// quad. `atlasIndex` selects which FontAtlas page the glyph lives on, which
// lets `updateQuads()` batch quads per page.
struct LetterInfo {
    char32_t utf32Char{};
    bool valid{};
    float positionX{};
    float positionY{};
    int atlasIndex{};
    int lineIndex{};
};

class Label : public Node {
public:
    [[nodiscard]] static Label* createWithTTF(Director& director, const mstd::string& text = "",
                                              const mstd::string& fontPath = "",
                                              float fontSize = 24.f);

    ~Label() override;

    bool init() override;

    void setString(const mstd::string& text);
    const mstd::string& getString() const noexcept { return _text; }

    bool setFontAtlas(FontAtlas* fontAtlas);
    FontAtlas* getFontAtlas() const noexcept { return _fontAtlas.get(); }

    bool setTTF(const mstd::string& fontPath);
    const mstd::string& getFontPath() const noexcept { return _fontPath; }

    void setFontSize(float fontSize);
    float getFontSize() const noexcept { return _fontSize; }

    // Maximum width (in label-local pixels) before a soft line break is
    // inserted. 0 (the default) disables wrapping and the label only breaks
    // on explicit '\n' characters. Mirrors cocos2d-x Label::setMaxLineWidth.
    void setMaxLineWidth(float maxLineWidth);
    float getMaxLineWidth() const noexcept { return _maxLineWidth; }

    void draw(Renderer& renderer, const Mat4& world) override;

protected:
    explicit Label(Director& director);

private:
    // Cocos2d-x style update pipeline.
    bool updateContent();
    void computeHorizontalKernings();
    void multilineTextWrap();
    void alignText();
    void recordLetterInfo(mstd::size_t letterIndex, char32_t utf32Char, float positionX,
                          float positionY, int atlasIndex, int lineIndex, bool valid = false);
    void updateQuads();
    void resetLayoutState();

    Director& _director;
    mstd::string _text;
    mstd::u32string _utf32Text;
    mstd::string _fontPath;
    float _fontSize{24.f};
    float _maxLineWidth{};
    RefPtr<FontAtlas> _fontAtlas;

    mstd::vector<LetterInfo> _lettersInfo;
    mstd::vector<float> _horizontalKernings;
    mstd::vector<mstd::vector<QuadVertex>> _quadsPerPage;

    float _contentWidth{};
    float _contentHeight{};
    mstd::uint32_t _atlasVersion{};
    Color4B _bakedColor{};
    bool _colorBaked{};
    bool _ready{};
    bool _contentDirty{true};
};

} // namespace zocos
