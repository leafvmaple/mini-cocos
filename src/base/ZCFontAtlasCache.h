#pragma once

#include "base/ZCRefPtr.h"
#include "base/ZCStd.h"

namespace zocos {

class Director;
class FontAtlas;

// Cocos2d-x style FontAtlasCache: a process-wide store of FontAtlas instances
// keyed by (fontPath, fontSize). The cache owns one retain on every entry so
// that closing a Label does not destroy the atlas — the next Label that
// requests the same TTF + size immediately re-uses the warmed glyph cache.
//
// Lifetime contract:
//   * `getFontAtlasTTF` returns the cached pointer without bumping the
//     refcount for the caller. The Label takes its own retain inside
//     `setFontAtlas`, so the standard call chain
//         label->setFontAtlas(cache.getFontAtlasTTF(...))
//     ends with refcount = cache(1) + label(1).
//   * `removeAllFontAtlas` releases the cache's retain on every entry. It
//     is invoked from Director::shutdown so any FontAtlas still referenced
//     by Labels survives until those Labels release it.
class FontAtlasCache {
public:
    explicit FontAtlasCache(Director& director);
    ~FontAtlasCache();

    FontAtlasCache(const FontAtlasCache&) = delete;
    FontAtlasCache& operator=(const FontAtlasCache&) = delete;
    FontAtlasCache(FontAtlasCache&&) = delete;
    FontAtlasCache& operator=(FontAtlasCache&&) = delete;

    FontAtlas* getFontAtlasTTF(const mstd::string& fontPath, float fontSize);

    void removeUnusedFontAtlases();
    void removeAllFontAtlas();
    mstd::size_t getCachedAtlasCount() const { return _atlases.size(); }

private:
    static mstd::string makeKey(const mstd::string& fontPath, float fontSize);

    Director& _director;
    mstd::unordered_map<mstd::string, RefPtr<FontAtlas>> _atlases;
};

} // namespace zocos
