#include "base/ZCStd.h"
#include "base/ZCFontAtlasCache.h"

#include "base/ZCFont.h"
#include "base/ZCFontAtlas.h"

namespace zocos {

FontAtlasCache::FontAtlasCache(Director& director) : _director(director) {}

FontAtlasCache::~FontAtlasCache() { removeAllFontAtlas(); }

mstd::string FontAtlasCache::makeKey(const mstd::string& fontPath, float fontSize) {
    char buf[32];
    mstd::snprintf(buf, sizeof(buf), "|%.2f", fontSize);
    return fontPath + buf;
}

FontAtlas* FontAtlasCache::getFontAtlasTTF(const mstd::string& fontPath, float fontSize) {
    const mstd::string resolvedPath = Font::resolveFontPath(fontPath);
    if (resolvedPath.empty()) {
        return nullptr;
    }

    const float clampedSize = mstd::max(1.f, fontSize);
    const mstd::string key = makeKey(resolvedPath, clampedSize);
    auto it = _atlases.find(key);
    if (it != _atlases.end()) {
        return it->second.get();
    }
    auto* atlas = FontAtlas::create(_director, resolvedPath, clampedSize);
    if (!atlas) {
        return nullptr;
    }
    _atlases.emplace(key, RefPtr<FontAtlas>(atlas));
    return atlas;
}

void FontAtlasCache::removeUnusedFontAtlases() {
    for (auto it = _atlases.begin(); it != _atlases.end();) {
        if (it->second && it->second->getReferenceCount() <= 1) {
            it = _atlases.erase(it);
        } else {
            ++it;
        }
    }
}

void FontAtlasCache::removeAllFontAtlas() { _atlases.clear(); }

} // namespace zocos
