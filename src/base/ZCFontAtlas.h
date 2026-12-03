#pragma once

#include "base/ZCRef.h"
#include "base/ZCRenderCommand.h"

#include "base/ZCStd.h"

struct stbtt_fontinfo;

namespace zocos {

class Director;
class Font;

// Cocos2d-x style glyph descriptor produced by FontAtlas. U/V/width/height are
// in pixels relative to the atlas page identified by `textureID`. offsetX is
// the glyph bearing along the pen; offsetY is the distance from the line top
// to the glyph top (positive for visible glyphs).
struct LetterDefinition {
    char32_t utf32Char{};
    float U{};
    float V{};
    float width{};
    float height{};
    float offsetX{};
    float offsetY{};
    int textureID{};
    int xAdvance{};
    bool validDefinition{};
};

class FontAtlas : public Ref {
public:
    [[nodiscard]] static FontAtlas* create(Director& director, const mstd::string& fontPath,
                             float fontSize = 24.f);

    ~FontAtlas() override;

    bool init(const mstd::string& fontPath, float fontSize);

    bool isValid() const { return _font != nullptr && !_atlasPages.empty(); }

    const mstd::string& getFontPath() const { return _fontPath; }
    float getFontSize() const { return _fontSize; }
    Font* getFont() const { return _font; }
    mstd::uint32_t getAtlasVersion() const { return _atlasVersion; }

    // Font metrics in pixels (already scaled).
    float getScale() const { return _scale; }
    float getLineHeight() const { return _lineHeight; }
    float getFontAscender() const { return _fontAscender; }
    float getFontDescender() const { return _fontDescender; }

    // Lazily rasterise every codepoint in `utf32Text` into the atlas pages.
    // Newly added glyphs cause affected pages to be re-uploaded before return.
    bool prepareLetterDefinitions(const mstd::u32string& utf32Text);

    bool findLetterDefinitionForChar(char32_t utf32Char, LetterDefinition& outDef);

    // Kerning expressed in pixels (already scaled).
    float getHorizontalKerningForChars(char32_t first, char32_t second) const;

    const mstd::vector<TextureHandle>& getTextures() const { return _atlasTextures; }
    int getAtlasPageCount() const { return static_cast<int>(_atlasPages.size()); }
    int getAtlasWidth() const { return _atlasWidth; }
    int getAtlasHeight() const { return _atlasHeight; }
    static constexpr int kDefaultMaxAtlasPages = 4;
    void setMaxAtlasPages(int maxPages) { _maxAtlasPages = mstd::max(1, maxPages); }
    int getMaxAtlasPages() const { return _maxAtlasPages; }

protected:
    explicit FontAtlas(Director& director);

private:
    struct AtlasPage {
        mstd::vector<unsigned char> pixels; // A8Unorm (1 byte/pixel), top-left origin.
        TextureHandle texture{};
        int packCursorX{};
        int packCursorY{};
        int packRowHeight{};
        bool dirty{};
        // Bounding rectangle (TopLeft pixel coords) of glyph writes that
        // have not yet been pushed to GPU. Valid only while `dirty` is true.
        int dirtyMinX{};
        int dirtyMinY{};
        int dirtyMaxX{};
        int dirtyMaxY{};
    };

    bool prepareLetterDefinition(char32_t utf32Char, LetterDefinition& outDef);
    bool allocGlyphRect(int glyphWidth, int glyphHeight, int& outPageIndex, int& outPixelX,
                        int& outPixelY);
    int addNewPage();
    bool resetAtlasPages();
    bool commitDirtyPages();
    bool uploadPage(AtlasPage& page);
    bool updatePageRegion(AtlasPage& page);
    static void markPageDirtyRect(AtlasPage& page, int x, int y, int width, int height);
    void releasePages();
    void releaseFont();

    Director& _director;
    Font* _font{};
    mstd::unique_ptr<stbtt_fontinfo> _fontInfo;
    mstd::string _fontPath;
    float _fontSize{24.f};
    float _scale{1.f};
    float _fontAscender{};
    float _fontDescender{};
    float _lineHeight{1.f};

    mstd::unordered_map<char32_t, LetterDefinition> _letterDefinitions;

    mstd::vector<AtlasPage> _atlasPages;
    mstd::vector<TextureHandle> _atlasTextures; // mirrors _atlasPages[i].texture
    int _atlasWidth{1024};
    int _atlasHeight{1024};
    int _maxAtlasPages{kDefaultMaxAtlasPages};
    mstd::uint32_t _atlasVersion{};
};

} // namespace zocos
