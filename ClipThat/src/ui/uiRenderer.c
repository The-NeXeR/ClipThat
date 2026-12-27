#include "uiRenderer.h"
#include "uiIcons.h"
#include "uiPlatform.h"
#include "resources.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int buildBasicCodepoints(int* out, int cap) {
    int n = 0;
    for (int cp = 32; cp <= 126 && n < cap; cp++) { out[n++] = cp; }
    static const int extras[] = { 0x00B7, 0x00D7, 0x2014, 0x2026 };
    for (size_t i = 0; i < sizeof(extras) / sizeof(extras[0]) && n < cap; i++) {
        out[n++] = extras[i];
    }
    return n;
}

static int appendCpRange(int* out, int n, int cap, int start, int end) {
    for (int cp = start; cp <= end && n < cap; cp++) {
        out[n++] = cp;
    }
    return n;
}

static int buildExtendedCodepoints(int* out, int cap) {
    int n = 0;
    n = appendCpRange(out, n, cap, 0x0020, 0x007E);
    n = appendCpRange(out, n, cap, 0x00A0, 0x00FF);
    n = appendCpRange(out, n, cap, 0x0100, 0x017F);
    n = appendCpRange(out, n, cap, 0x0400, 0x045F);
    n = appendCpRange(out, n, cap, 0x05D0, 0x05EA);
    static const int persianExtras[] = {
        0x060C, 0x061B, 0x061F,
        0x067E, 0x0686, 0x0698, 0x06A9, 0x06AF, 0x06CC
    };
    for (size_t i = 0; i < sizeof(persianExtras) / sizeof(persianExtras[0]) && n < cap; i++) {
        out[n++] = persianExtras[i];
    }
    n = appendCpRange(out, n, cap, 0x0621, 0x064A);
    n = appendCpRange(out, n, cap, 0x0660, 0x0669);
    n = appendCpRange(out, n, cap, 0x06F0, 0x06F9);
    n = appendCpRange(out, n, cap, 0x2013, 0x2026);
    if (n < cap) { out[n++] = 0x20AC; }
    if (n < cap) { out[n++] = 0x2122; }
    n = appendCpRange(out, n, cap, 0x2190, 0x2193);
    return n;
}

#define FALLBACK_ATLAS_SIZE 512
#define FALLBACK_MAX_GLYPHS 512

typedef struct FallbackGlyphEntry {
    int codepoint;
    int pxSize;
    Rectangle src;
    int advance;
    int offsetX;
    int offsetY;
} FallbackGlyphEntry;

typedef struct FallbackAtlas {
    Texture2D tex;
    bool initialized;
    int cursorX;
    int cursorY;
    int shelfH;
    int count;
    FallbackGlyphEntry entries[FALLBACK_MAX_GLYPHS];
} FallbackAtlas;

static FallbackAtlas gFallback = { 0 };

static bool ensureFallbackAtlas(void) {
    if (gFallback.initialized) { return gFallback.tex.id != 0; }
    gFallback.initialized = true;
    Image blank = GenImageColor(FALLBACK_ATLAS_SIZE, FALLBACK_ATLAS_SIZE, (Color){ 0, 0, 0, 0 });
    gFallback.tex = LoadTextureFromImage(blank);
    UnloadImage(blank);
    if (gFallback.tex.id == 0) { return false; }
    SetTextureFilter(gFallback.tex, TEXTURE_FILTER_POINT);
    SetTextureWrap(gFallback.tex, TEXTURE_WRAP_CLAMP);
    gFallback.cursorX = 1;
    gFallback.cursorY = 1;
    gFallback.shelfH = 0;
    gFallback.count = 0;
    return true;
}

static void resetFallbackAtlas(void) {
    if (gFallback.tex.id != 0) {
        UnloadTexture(gFallback.tex);
        gFallback.tex.id = 0;
    }
    gFallback.initialized = false;
    gFallback.cursorX = 1;
    gFallback.cursorY = 1;
    gFallback.shelfH = 0;
    gFallback.count = 0;
}

static const FallbackGlyphEntry* getOrCreateFallbackGlyph(int cp, int pxSize) {
    if (cp <= 0 || cp > 0x10FFFF) { return NULL; }
    if (pxSize < 8) pxSize = 8;
    if (pxSize > 32) pxSize = 32;
    if (!ensureFallbackAtlas()) { return NULL; }

    for (int i = 0; i < gFallback.count; i++) {
        if (gFallback.entries[i].codepoint == cp && gFallback.entries[i].pxSize == pxSize) {
            return &gFallback.entries[i];
        }
    }

    unsigned char rgba[64 * 64 * 4];
    int gw = 0, gh = 0, adv = 0, offX = 0, offY = 0;
    if (!uiPlatformRasterizeFallbackGlyph(cp, pxSize, rgba, 64, 64, &gw, &gh, &adv, &offX, &offY)) {
        return NULL;
    }
    if (gw < 1 || gh < 1 || gw > 64 || gh > 64) { return NULL; }

    if (gFallback.count >= FALLBACK_MAX_GLYPHS ||
        (gFallback.cursorX + gw + 1 > FALLBACK_ATLAS_SIZE &&
         gFallback.cursorY + gFallback.shelfH + 1 + gh + 1 > FALLBACK_ATLAS_SIZE) ||
        (gFallback.cursorY + gh + 1 > FALLBACK_ATLAS_SIZE)) {
        resetFallbackAtlas();
        if (!ensureFallbackAtlas()) { return NULL; }
    }

    if (gFallback.cursorX + gw + 1 > FALLBACK_ATLAS_SIZE) {
        gFallback.cursorX = 1;
        gFallback.cursorY += gFallback.shelfH + 1;
        gFallback.shelfH = 0;
    }

    Rectangle dst = { (float)gFallback.cursorX, (float)gFallback.cursorY, (float)gw, (float)gh };
    UpdateTextureRec(gFallback.tex, dst, rgba);

    FallbackGlyphEntry* entry = &gFallback.entries[gFallback.count++];
    entry->codepoint = cp;
    entry->pxSize = pxSize;
    entry->src = dst;
    entry->advance = adv;
    entry->offsetX = offX;
    entry->offsetY = offY;

    gFallback.cursorX += gw + 1;
    if (gh > gFallback.shelfH) { gFallback.shelfH = gh; }
    return entry;
}

static bool isZeroWidthCodepoint(int cp) {
    return cp == 0x200B || cp == 0x200C || cp == 0x200D ||
           cp == 0xFE0E || cp == 0xFE0F || cp == 0xFEFF;
}

static int buildMonoCodepoints(int* out, int cap) {
    int n = 0;
    n = appendCpRange(out, n, cap, 0x0020, 0x007E);
    n = appendCpRange(out, n, cap, 0x00A0, 0x00FF);
    n = appendCpRange(out, n, cap, 0x0100, 0x017F);
    n = appendCpRange(out, n, cap, 0x0400, 0x045F);
    n = appendCpRange(out, n, cap, 0x2013, 0x2026);
    if (n < cap) { out[n++] = 0x20AC; }
    if (n < cap) { out[n++] = 0x2122; }
    n = appendCpRange(out, n, cap, 0x2190, 0x2193);
    return n;
}

static bool hasComplexScript(const char* text, int len) {
    if (text == NULL || len <= 0) { return false; }
    int offset = 0;
    while (offset < len) {
        unsigned char b0 = (unsigned char)text[offset];
        if (b0 < 0x80) { offset++; continue; }
        int cp = 0;
        int cpSize = 1;
        if ((b0 & 0xE0) == 0xC0 && offset + 1 < len) {
            unsigned char b1 = (unsigned char)text[offset + 1];
            if ((b1 & 0xC0) == 0x80) { cp = ((b0 & 0x1F) << 6) | (b1 & 0x3F); cpSize = 2; }
        }
        else if ((b0 & 0xF0) == 0xE0 && offset + 2 < len) {
            unsigned char b1 = (unsigned char)text[offset + 1];
            unsigned char b2 = (unsigned char)text[offset + 2];
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
                cp = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
                cpSize = 3;
            }
        }
        else if ((b0 & 0xF8) == 0xF0 && offset + 3 < len) {
            cpSize = 4;
        }
        if ((cp >= 0x0590 && cp <= 0x08FF) ||
            (cp >= 0x0900 && cp <= 0x0E7F) ||
            (cp >= 0xFB50 && cp <= 0xFEFF)) {
            return true;
        }
        offset += cpSize;
    }
    return false;
}

static bool isMediumFontId(uint16_t fontId) {
    return fontId == UI_FONT_TITLE_15 || fontId == UI_FONT_LABEL_11 || fontId == UI_FONT_TAB_MED_13;
}

static bool isMonoFontId(uint16_t fontId) {
    return fontId == UI_FONT_CODE_14;
}

#define SHAPED_LINE_CACHE_CAP 32
#define SHAPED_LINE_MAX_W     640
#define SHAPED_LINE_MAX_H     48

typedef struct ShapedLineEntry {
    bool used;
    uint64_t hash;
    int len;
    int pxSize;
    int flags;
    int maxWidthPx;
    char text[256];
    Texture2D tex;
    int w;
    int h;
} ShapedLineEntry;

static ShapedLineEntry gShapedCache[SHAPED_LINE_CACHE_CAP] = { 0 };
static int gShapedEvict = 0;
static unsigned char gShapedRgba[SHAPED_LINE_MAX_W * SHAPED_LINE_MAX_H * 4];

static uint64_t fnv1a64(const char* s, int len) {
    uint64_t h = 14695981039346656037ULL;
    for (int i = 0; i < len; i++) {
        h ^= (uint64_t)(unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void clearShapedLineCache(void) {
    for (int i = 0; i < SHAPED_LINE_CACHE_CAP; i++) {
        if (gShapedCache[i].used && gShapedCache[i].tex.id != 0) {
            UnloadTexture(gShapedCache[i].tex);
        }
        gShapedCache[i].used = false;
        gShapedCache[i].tex.id = 0;
    }
    gShapedEvict = 0;
}

static const ShapedLineEntry* getOrCreateShapedLine(const char* text, int len, int pxSize, bool isMedium, bool isMono, int maxWidthPx) {
    if (text == NULL || len <= 0) { return NULL; }
    if (len > 255) { len = 255; }
    int flags = (isMedium ? 1 : 0) | (isMono ? 2 : 0);
    int qMaxW = (maxWidthPx > 0) ? maxWidthPx : 0;
    if (qMaxW > SHAPED_LINE_MAX_W) { qMaxW = SHAPED_LINE_MAX_W; }
    uint64_t h = fnv1a64(text, len);

    for (int i = 0; i < SHAPED_LINE_CACHE_CAP; i++) {
        const ShapedLineEntry* e = &gShapedCache[i];
        if (e->used && e->hash == h && e->len == len &&
            e->pxSize == pxSize && e->flags == flags && e->maxWidthPx == qMaxW &&
            memcmp(e->text, text, (size_t)len) == 0) {
            return e;
        }
    }

    char zbuf[256];
    memcpy(zbuf, text, (size_t)len);
    zbuf[len] = '\0';

    int gw = 0, gh = 0;
    if (!uiPlatformRasterizeComplexLine(zbuf, pxSize, isMedium, isMono, qMaxW,
            gShapedRgba, SHAPED_LINE_MAX_W, SHAPED_LINE_MAX_H, &gw, &gh)) {
        return NULL;
    }
    if (gw < 1 || gh < 1 || gw > SHAPED_LINE_MAX_W || gh > SHAPED_LINE_MAX_H) {
        return NULL;
    }

    Image img = {
        .data = gShapedRgba,
        .width = gw,
        .height = gh,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8
    };
    Texture2D tex = LoadTextureFromImage(img);
    if (tex.id == 0) { return NULL; }
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);

    int slot = -1;
    for (int i = 0; i < SHAPED_LINE_CACHE_CAP; i++) {
        if (!gShapedCache[i].used) { slot = i; break; }
    }
    if (slot < 0) {
        slot = gShapedEvict;
        gShapedEvict = (gShapedEvict + 1) % SHAPED_LINE_CACHE_CAP;
        if (gShapedCache[slot].tex.id != 0) {
            UnloadTexture(gShapedCache[slot].tex);
        }
    }

    ShapedLineEntry* dst = &gShapedCache[slot];
    dst->used = true;
    dst->hash = h;
    dst->len = len;
    dst->pxSize = pxSize;
    dst->flags = flags;
    dst->maxWidthPx = qMaxW;
    memcpy(dst->text, zbuf, (size_t)len + 1u);
    dst->tex = tex;
    dst->w = gw;
    dst->h = gh;
    return dst;
}

static int findExactGlyph(Font f, int cp) {
    if (f.glyphs == NULL || f.glyphCount <= 0) { return -1; }
    int idx = GetGlyphIndex(f, cp);
    if (idx >= 0 && idx < f.glyphCount && f.glyphs[idx].value == cp) {
        if (cp > 32 && (f.recs[idx].width <= 0.0f || f.recs[idx].height <= 0.0f)) {
            return -1;
        }
        return idx;
    }
    return -1;
}

static Font bakeEmbeddedFont(const unsigned char* bytes, int dataSize, int pxSize, const int* cps, int cpCount) {
    if (bytes != NULL && dataSize > 0) {
        Font f = LoadFontFromMemory(".ttf", bytes, dataSize, pxSize, (int*)cps, cpCount);
        if (f.texture.id != 0 && f.glyphs != NULL) {
            SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
            SetTextureWrap(f.texture, TEXTURE_WRAP_CLAMP);
            return f;
        }
    }
    return GetFontDefault();
}

static Font bakeDiskFont(const char* const* candidates, size_t count, int pxSize, const int* cps, int cpCount,
                         const unsigned char* fallbackBytes, int fallbackSize) {
    for (size_t i = 0; i < count; i++) {
        if (FileExists(candidates[i])) {
            Font f = LoadFontEx(candidates[i], pxSize, (int*)cps, cpCount);
            if (f.texture.id != 0 && f.glyphs != NULL) {
                SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
                SetTextureWrap(f.texture, TEXTURE_WRAP_CLAMP);
                return f;
            }
        }
    }
    return bakeEmbeddedFont(fallbackBytes, fallbackSize, pxSize, cps, cpCount);
}

bool uiRendererLoadFonts(UiFonts* outFonts) {
    if (outFonts == NULL) { return false; }
    int basicCps[128];
    int basicCount = buildBasicCodepoints(basicCps, 128);
    int monoCps[512];
    int monoCount = buildMonoCodepoints(monoCps, 512);
    int extCps[640];
    int extCount = buildExtendedCodepoints(extCps, 640);

    const unsigned char* rubikReg = NULL;
    const unsigned char* rubikMed = NULL;
    int rubikRegSz = 0;
    int rubikMedSz = 0;
    uiPlatformGetEmbeddedFont(IDR_FONT_RUBIK_REG, &rubikReg, &rubikRegSz);
    uiPlatformGetEmbeddedFont(IDR_FONT_RUBIK_MED, &rubikMed, &rubikMedSz);

    const char* monoCandidates[] = {
        "C:\\Windows\\Fonts\\CascadiaMono.ttf",
        "C:\\Windows\\Fonts\\consola.ttf"
    };

    outFonts->fonts[UI_FONT_LEGEND_10]  = bakeEmbeddedFont(rubikReg, rubikRegSz, 10, extCps, extCount);
    outFonts->fonts[UI_FONT_LABEL_11]   = bakeEmbeddedFont(rubikMed, rubikMedSz, 11, basicCps, basicCount);
    outFonts->fonts[UI_FONT_META_12]    = bakeEmbeddedFont(rubikReg, rubikRegSz, 12, extCps, extCount);
    outFonts->fonts[UI_FONT_TAB_13]     = bakeEmbeddedFont(rubikReg, rubikRegSz, 13, basicCps, basicCount);
    outFonts->fonts[UI_FONT_TAB_MED_13] = bakeEmbeddedFont(rubikMed, rubikMedSz, 13, basicCps, basicCount);
    outFonts->fonts[UI_FONT_CODE_14]    = bakeDiskFont(monoCandidates, 2, 14, monoCps, monoCount, rubikReg, rubikRegSz);
    outFonts->fonts[UI_FONT_SEARCH_15]  = bakeEmbeddedFont(rubikReg, rubikRegSz, 15, extCps, extCount);
    outFonts->fonts[UI_FONT_TITLE_15]   = bakeEmbeddedFont(rubikMed, rubikMedSz, 15, extCps, extCount);

    outFonts->loaded = true;
    return true;
}

void uiRendererUnloadFonts(UiFonts* fonts) {
    if (fonts == NULL || !fonts->loaded) { return; }
    Font def = GetFontDefault();
    for (int i = 0; i < UI_FONT_COUNT; i++) {
        if (fonts->fonts[i].texture.id != 0 && fonts->fonts[i].texture.id != def.texture.id) {
            UnloadFont(fonts->fonts[i]);
        }
    }
    clearShapedLineCache();
    resetFallbackAtlas();
    uiPlatformShutdownGlyphCache();
    fonts->loaded = false;
}

static Font getFontOrDefault(const Font* fonts, uint16_t fontId) {
    if (fonts != NULL && fontId < UI_FONT_COUNT && fonts[fontId].glyphs != NULL) {
        return fonts[fontId];
    }
    return GetFontDefault();
}

static int decodeUtf8Bounded(const char* s, int remaining, int* outBytes) {
    if (s == NULL || remaining <= 0) {
        if (outBytes) *outBytes = 0;
        return 0;
    }
    unsigned char b0 = (unsigned char)s[0];
    if (b0 < 0x80) {
        if (outBytes) *outBytes = 1;
        return (int)b0;
    }
    if ((b0 & 0xE0) == 0xC0 && remaining >= 2) {
        unsigned char b1 = (unsigned char)s[1];
        if ((b1 & 0xC0) == 0x80) {
            if (outBytes) *outBytes = 2;
            return ((b0 & 0x1F) << 6) | (b1 & 0x3F);
        }
    }
    else if ((b0 & 0xF0) == 0xE0 && remaining >= 3) {
        unsigned char b1 = (unsigned char)s[1];
        unsigned char b2 = (unsigned char)s[2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            if (outBytes) *outBytes = 3;
            return ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
        }
    }
    else if ((b0 & 0xF8) == 0xF0 && remaining >= 4) {
        unsigned char b1 = (unsigned char)s[1];
        unsigned char b2 = (unsigned char)s[2];
        unsigned char b3 = (unsigned char)s[3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            if (outBytes) *outBytes = 4;
            return ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
        }
    }
    if (outBytes) *outBytes = 1;
    return '?';
}

static float glyphAdvance(Font f, int cp, float fontSize) {
    if (isZeroWidthCodepoint(cp)) { return 0.0f; }
    float scale = (f.baseSize > 0) ? (fontSize / (float)f.baseSize) : 1.0f;
    int idx = findExactGlyph(f, cp);
    if (idx >= 0) {
        float adv = (f.glyphs[idx].advanceX != 0)
            ? (float)f.glyphs[idx].advanceX
            : (f.recs[idx].width + (float)f.glyphs[idx].offsetX);
        return adv * scale;
    }
    const FallbackGlyphEntry* fg = getOrCreateFallbackGlyph(cp, (int)roundf(fontSize));
    if (fg != NULL) {
        return (float)fg->advance;
    }
    int fallbackIdx = GetGlyphIndex(f, '?');
    if (fallbackIdx >= 0 && fallbackIdx < f.glyphCount) {
        float adv = (f.glyphs[fallbackIdx].advanceX != 0)
            ? (float)f.glyphs[fallbackIdx].advanceX
            : (f.recs[fallbackIdx].width + (float)f.glyphs[fallbackIdx].offsetX);
        return adv * scale;
    }
    return fontSize * 0.5f;
}

static float measureSliceWidth(Font f, const char* chars, int length, float fontSize, float letterSpacing) {
    if (chars == NULL || length <= 0 || f.baseSize <= 0) { return 0.0f; }
    float w = 0.0f;
    int offset = 0;
    while (offset < length) {
        int cpSize = 0;
        int cp = decodeUtf8Bounded(chars + offset, length - offset, &cpSize);
        if (cpSize <= 0) { break; }
        if (!isZeroWidthCodepoint(cp)) {
            w += glyphAdvance(f, cp, fontSize) + letterSpacing;
        }
        offset += cpSize;
    }
    return w;
}

static void drawTextWithFallback(Font f, const char* text, Vector2 pos, float fontSize, float spacing, Color col) {
    if (text == NULL || text[0] == '\0' || f.baseSize <= 0) { return; }
    int len = (int)strlen(text);
    int offset = 0;
    float cursorX = roundf(pos.x);
    float cursorY = roundf(pos.y);
    float scale = fontSize / (float)f.baseSize;
    int pxSize = (int)roundf(fontSize);

    while (offset < len) {
        int cpSize = 0;
        int cp = decodeUtf8Bounded(text + offset, len - offset, &cpSize);
        if (cpSize <= 0) { break; }
        offset += cpSize;
        if (isZeroWidthCodepoint(cp)) { continue; }
        if (cp == '\n') {
            cursorY += fontSize + spacing;
            cursorX = roundf(pos.x);
            continue;
        }
        if (cp == ' ' || cp == '\t') {
            cursorX += glyphAdvance(f, cp, fontSize) + spacing;
            continue;
        }

        int idx = findExactGlyph(f, cp);
        if (idx >= 0) {
            DrawTextCodepoint(f, cp, (Vector2){ cursorX, cursorY }, fontSize, col);
            float adv = (f.glyphs[idx].advanceX != 0)
                ? (float)f.glyphs[idx].advanceX
                : (f.recs[idx].width + (float)f.glyphs[idx].offsetX);
            cursorX += adv * scale + spacing;
        }
        else {
            const FallbackGlyphEntry* fg = getOrCreateFallbackGlyph(cp, pxSize);
            if (fg != NULL && gFallback.tex.id != 0) {
                Vector2 dstPos = { roundf(cursorX + (float)fg->offsetX), roundf(cursorY + (float)fg->offsetY) };
                DrawTextureRec(gFallback.tex, fg->src, dstPos, col);
                cursorX += (float)fg->advance + spacing;
            }
            else {
                DrawTextCodepoint(f, '?', (Vector2){ cursorX, cursorY }, fontSize, col);
                cursorX += glyphAdvance(f, '?', fontSize) + spacing;
            }
        }
    }
}

void uiRendererFitText(const UiFonts* fonts, uint16_t fontId, float fontSize, float maxWidth, const char* src, char* dst, size_t dstSize) {
    if (dst == NULL || dstSize == 0) { return; }
    if (src == NULL || src[0] == '\0') {
        dst[0] = '\0';
        return;
    }
    int len = (int)strlen(src);
    if (len >= (int)dstSize) { len = (int)dstSize - 1; }
    memcpy(dst, src, (size_t)len);
    dst[len] = '\0';

    if (hasComplexScript(dst, len)) { return; }

    Font f = getFontOrDefault(fonts != NULL ? fonts->fonts : NULL, fontId);
    if (f.baseSize <= 0 || maxWidth <= 14.0f) { return; }

    float fullW = measureSliceWidth(f, dst, len, fontSize, 0.0f);
    if (fullW <= maxWidth) { return; }

    float ellW = measureSliceWidth(f, "...", 3, fontSize, 0.0f);
    float budget = maxWidth - ellW;
    if (budget < 0.0f) { budget = 0.0f; }

    float acc = 0.0f;
    int cut = 0;
    while (cut < len) {
        int cpSize = 0;
        int cp = decodeUtf8Bounded(dst + cut, len - cut, &cpSize);
        if (cpSize <= 0) { break; }
        float adv = glyphAdvance(f, cp, fontSize);
        if (acc + adv > budget) { break; }
        acc += adv;
        cut += cpSize;
    }
    if (cut > (int)dstSize - 4) { cut = (int)dstSize - 4; }
    dst[cut] = '.';
    dst[cut + 1] = '.';
    dst[cut + 2] = '.';
    dst[cut + 3] = '\0';
}

Clay_Dimensions uiRendererMeasureText(Clay_StringSlice text, Clay_TextElementConfig* config, void* userData) {
    Font* fonts = (Font*)userData;
    Font f = getFontOrDefault(fonts, config->fontId);
    float fontSize = (float)config->fontSize;
    float letterSpacing = (float)config->letterSpacing;

    float maxWidth = 0.0f;
    int lines = 1;
    int lineStart = 0;

    bool complexMed = isMediumFontId(config->fontId);
    bool complexMono = isMonoFontId(config->fontId);

    for (int i = 0; i <= text.length; i++) {
        if (i == text.length || text.chars[i] == '\n') {
            int sliceLen = i - lineStart;
            float curWidth = 0.0f;
            if (sliceLen > 0 && hasComplexScript(text.chars + lineStart, sliceLen)) {
                char zbuf[256];
                int cpLen = sliceLen < 255 ? sliceLen : 255;
                memcpy(zbuf, text.chars + lineStart, (size_t)cpLen);
                zbuf[cpLen] = '\0';
                curWidth = (float)uiPlatformMeasureComplexLine(zbuf, (int)roundf(fontSize), complexMed, complexMono);
            }
            else {
                curWidth = measureSliceWidth(f, text.chars + lineStart, sliceLen, fontSize, letterSpacing);
            }
            if (curWidth > maxWidth) { maxWidth = curWidth; }
            if (i < text.length) {
                lines++;
                lineStart = i + 1;
            }
        }
    }

    float lineH = config->lineHeight > 0 ? (float)config->lineHeight : fontSize * 1.25f;
    return (Clay_Dimensions){
        .width = ceilf(maxWidth),
        .height = (float)lines * lineH
    };
}

static Color toRlColor(Clay_Color c) {
    return (Color){
        (unsigned char)roundf(c.r),
        (unsigned char)roundf(c.g),
        (unsigned char)roundf(c.b),
        (unsigned char)roundf(c.a)
    };
}

static void drawTruncatedText(const UiState* state, Font f, const Clay_TextRenderData* td, Vector2 pos, float availW, Color col) {
    if (td->stringContents.length <= 0 || td->stringContents.chars == NULL) { return; }
    char buf[512];
    int len = td->stringContents.length;
    if (len >= (int)sizeof(buf)) { len = (int)sizeof(buf) - 1; }
    memcpy(buf, td->stringContents.chars, (size_t)len);
    buf[len] = '\0';

    float fontSize = (float)td->fontSize;
    float spacing = (float)td->letterSpacing;

    if (hasComplexScript(buf, len)) {
        bool isMed = isMediumFontId(td->fontId);
        bool isMono = isMonoFontId(td->fontId);
        int maxW = (availW > 8.0f) ? (int)ceilf(availW) : 0;
        if (state != NULL && state->windowW > 160) {
            float rightReserve = 46.0f;
            if (state->hoveredIndex >= 0 || state->selectedIndex >= 0) {
                rightReserve = 110.0f;
            }
            float rowRightLimit = (float)state->windowW - rightReserve - pos.x;
            if (rowRightLimit > (float)maxW) {
                maxW = (int)floorf(rowRightLimit);
            }
        }
        const ShapedLineEntry* se = getOrCreateShapedLine(
            buf, len, (int)roundf(fontSize), isMed, isMono, maxW
        );
        if (se != NULL && se->tex.id != 0) {
            Vector2 dstPos = { roundf(pos.x), roundf(pos.y) };
            DrawTextureRec(se->tex, (Rectangle){ 0.0f, 0.0f, (float)se->w, (float)se->h }, dstPos, col);
            return;
        }
    }

    float fullW = measureSliceWidth(f, buf, len, fontSize, spacing) - spacing;

    if (availW > 14.0f && fullW > availW + 1.0f && f.baseSize > 0) {
        float ellW = measureSliceWidth(f, "...", 3, fontSize, spacing) - spacing;
        float targetW = availW - ellW;
        if (targetW < 0.0f) { targetW = 0.0f; }
        float acc = 0.0f;
        int cut = 0;
        while (cut < len) {
            int cpSize = 0;
            int cp = decodeUtf8Bounded(buf + cut, len - cut, &cpSize);
            if (cpSize <= 0) { break; }
            float step = glyphAdvance(f, cp, fontSize) + spacing;
            if (acc + step > targetW) { break; }
            acc += step;
            cut += cpSize;
        }
        if (cut > (int)sizeof(buf) - 4) { cut = (int)sizeof(buf) - 4; }
        buf[cut] = '.';
        buf[cut + 1] = '.';
        buf[cut + 2] = '.';
        buf[cut + 3] = '\0';
    }

    Vector2 snappedPos = { roundf(pos.x), roundf(pos.y) };
    drawTextWithFallback(f, buf, snappedPos, fontSize, spacing, col);
}

static void drawActionTooltip(const UiState* state, const UiFonts* fonts) {
    if (state == NULL || state->tooltipAnim <= 0.02f || state->tooltipText[0] == '\0') { return; }
    Font f = getFontOrDefault(fonts ? fonts->fonts : NULL, UI_FONT_LEGEND_10);
    float fontSize = 10.0f;
    float tw = measureSliceWidth(f, state->tooltipText, (int)strlen(state->tooltipText), fontSize, 0.0f);
    float padX = 7.0f;
    float padY = 4.0f;
    float boxW = ceilf(tw + padX * 2.0f);
    float boxH = ceilf(fontSize + padY * 2.0f);

    float bx = floorf(state->tooltipAnchorX + (state->tooltipAnchorW - boxW) * 0.5f);
    if (bx < 8.0f) bx = 8.0f;
    if (bx + boxW > (float)(state->windowW - 8)) bx = (float)(state->windowW - 8) - boxW;

    float slide = (1.0f - state->tooltipAnim) * 4.0f;
    float by = floorf(state->tooltipAnchorY - boxH - 6.0f + slide);
    float minTop = (float)(1 + UI_TITLE_H + UI_SEARCH_H + UI_TABS_H + 2);
    if (by < minTop) {
        by = floorf(state->tooltipAnchorY + state->tooltipAnchorH + 6.0f - slide);
    }

    unsigned char aBg = (unsigned char)roundf(255.0f * state->tooltipAnim);
    Clay_Color bg = UI_COL_TOOLTIP_BG; bg.a = (float)aBg;
    Clay_Color brd = UI_COL_TOOLTIP_BORDER; brd.a = (float)aBg;
    Clay_Color txtCol = UI_COL_TOOLTIP_TEXT; txtCol.a = (float)aBg;

    DrawRectangle((int)bx, (int)by, (int)boxW, (int)boxH, toRlColor(bg));
    DrawRectangleLinesEx((Rectangle){ bx, by, boxW, boxH }, 1.0f, toRlColor(brd));
    drawTextWithFallback(f, state->tooltipText, (Vector2){ bx + padX, by + padY }, fontSize, 0.0f, toRlColor(txtCol));
}

static void drawDeleteToast(const UiState* state, const UiFonts* fonts) {
    if (state == NULL || state->deleteToastAnim <= 0.02f || state->deleteToastText[0] == '\0') { return; }
    Font f = getFontOrDefault(fonts ? fonts->fonts : NULL, UI_FONT_LEGEND_10);
    float fontSize = 10.0f;
    int toastLen = (int)strlen(state->deleteToastText);
    bool toastComplex = hasComplexScript(state->deleteToastText, toastLen);
    float tw = toastComplex
        ? (float)uiPlatformMeasureComplexLine(state->deleteToastText, (int)roundf(fontSize), false, false)
        : measureSliceWidth(f, state->deleteToastText, toastLen, fontSize, 0.0f);
    float padL = 10.0f;
    float padR = 10.0f;
    float padY = 5.0f;
    float boxW = ceilf(tw + padL + padR);
    float boxH = ceilf(fontSize + padY * 2.0f);

    float slideY = (1.0f - state->deleteToastAnim) * 8.0f;
    float bx = floorf(((float)state->windowW - boxW) * 0.5f);
    float by = floorf((float)(state->windowH - UI_FOOTER_H) - boxH - 10.0f + slideY);

    unsigned char alpha = (unsigned char)roundf(255.0f * state->deleteToastAnim);
    Clay_Color bg = { 13.0f, 13.0f, 16.0f, (float)alpha };
    Clay_Color brd = UI_COL_TOOLTIP_BORDER; brd.a = (float)alpha;
    Clay_Color accent = { 200.0f, 90.0f, 96.0f, (float)alpha };
    Clay_Color txtCol = { 212.0f, 212.0f, 216.0f, (float)alpha };

    DrawRectangle((int)bx, (int)by, (int)boxW, (int)boxH, toRlColor(bg));
    DrawRectangleLinesEx((Rectangle){ bx, by, boxW, boxH }, 1.0f, toRlColor(brd));
    DrawRectangle((int)bx, (int)by + 1, 2, (int)boxH - 2, toRlColor(accent));
    if (toastComplex) {
        const ShapedLineEntry* se = getOrCreateShapedLine(
            state->deleteToastText, toastLen, (int)roundf(fontSize), false, false, state->windowW - 32
        );
        if (se != NULL && se->tex.id != 0) {
            DrawTextureRec(se->tex, (Rectangle){ 0.0f, 0.0f, (float)se->w, (float)se->h },
                (Vector2){ roundf(bx + padL), roundf(by + padY) }, toRlColor(txtCol));
            return;
        }
    }
    drawTextWithFallback(f, state->deleteToastText, (Vector2){ bx + padL, by + padY }, fontSize, 0.0f, toRlColor(txtCol));
}

void uiRendererDrawTextLine(const UiState* state, const UiFonts* fonts, uint16_t fontId, float fontSize, float x, float y, float maxW, const char* text, Color col) {
    (void)state;
    if (text == NULL || text[0] == '\0') { return; }
    int len = (int)strlen(text);
    char buf[512];
    if (len >= (int)sizeof(buf)) { len = (int)sizeof(buf) - 1; }
    memcpy(buf, text, (size_t)len);
    buf[len] = '\0';

    if (hasComplexScript(buf, len)) {
        int lim = (maxW > 8.0f) ? (int)floorf(maxW) : 0;
        const ShapedLineEntry* se = getOrCreateShapedLine(
            buf, len, (int)roundf(fontSize),
            isMediumFontId(fontId), isMonoFontId(fontId), lim
        );
        if (se != NULL && se->tex.id != 0) {
            DrawTextureRec(se->tex, (Rectangle){ 0.0f, 0.0f, (float)se->w, (float)se->h },
                (Vector2){ roundf(x), roundf(y) }, col);
            return;
        }
    }

    Font f = getFontOrDefault(fonts != NULL ? fonts->fonts : NULL, fontId);
    if (maxW > 14.0f) {
        char fitted[512];
        uiRendererFitText(fonts, fontId, fontSize, maxW, buf, fitted, sizeof(fitted));
        drawTextWithFallback(f, fitted, (Vector2){ roundf(x), roundf(y) }, fontSize, 0.0f, col);
    }
    else {
        drawTextWithFallback(f, buf, (Vector2){ roundf(x), roundf(y) }, fontSize, 0.0f, col);
    }
}

void uiRendererDrawCommands(Clay_RenderCommandArray commands, UiState* state, const UiFonts* fonts) {
    Rectangle scissorStack[16];
    int scissorDepth = 0;

    for (int32_t i = 0; i < commands.length; i++) {
        Clay_RenderCommand* cmd = Clay_RenderCommandArray_Get(&commands, i);
        Clay_BoundingBox bb = cmd->boundingBox;
        Rectangle rect = { roundf(bb.x), roundf(bb.y), roundf(bb.width), roundf(bb.height) };

        switch (cmd->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
            Color c = toRlColor(cmd->renderData.rectangle.backgroundColor);
            if (c.a > 0) {
                DrawRectangleRec(rect, c);
            }
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            Clay_BorderRenderData* bd = &cmd->renderData.border;
            Color c = toRlColor(bd->color);
            if (bd->width.top > 0) {
                DrawRectangle((int)rect.x, (int)rect.y, (int)rect.width, (int)bd->width.top, c);
            }
            if (bd->width.bottom > 0) {
                DrawRectangle((int)rect.x, (int)(rect.y + rect.height - bd->width.bottom), (int)rect.width, (int)bd->width.bottom, c);
            }
            if (bd->width.left > 0) {
                DrawRectangle((int)rect.x, (int)rect.y, (int)bd->width.left, (int)rect.height, c);
            }
            if (bd->width.right > 0) {
                DrawRectangle((int)(rect.x + rect.width - bd->width.right), (int)rect.y, (int)bd->width.right, (int)rect.height, c);
            }
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            Clay_TextRenderData* td = &cmd->renderData.text;
            Font f = getFontOrDefault(fonts ? fonts->fonts : NULL, td->fontId);
            Color c = toRlColor(td->textColor);
            float availW = rect.width + (float)td->letterSpacing;
            if (scissorDepth > 0) {
                Rectangle sc = scissorStack[scissorDepth - 1];
                float clipRight = sc.x + sc.width;
                if (clipRight - rect.x < availW) {
                    availW = clipRight - rect.x;
                }
            }
            drawTruncatedText(state, f, td, (Vector2){ rect.x, rect.y }, availW, c);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
            Rectangle sc = rect;
            if (scissorDepth > 0) {
                Rectangle prev = scissorStack[scissorDepth - 1];
                float x1 = fmaxf(sc.x, prev.x);
                float y1 = fmaxf(sc.y, prev.y);
                float x2 = fminf(sc.x + sc.width, prev.x + prev.width);
                float y2 = fminf(sc.y + sc.height, prev.y + prev.height);
                sc = (Rectangle){ x1, y1, fmaxf(0.0f, x2 - x1), fmaxf(0.0f, y2 - y1) };
            }
            if (scissorDepth < 16) {
                scissorStack[scissorDepth++] = sc;
            }
            BeginScissorMode((int)sc.x, (int)sc.y, (int)sc.width, (int)sc.height);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
            if (scissorDepth > 0) { scissorDepth--; }
            EndScissorMode();
            if (scissorDepth > 0) {
                Rectangle prev = scissorStack[scissorDepth - 1];
                BeginScissorMode((int)prev.x, (int)prev.y, (int)prev.width, (int)prev.height);
            }
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
            UiCustomElement* ce = (UiCustomElement*)cmd->renderData.custom.customData;
            if (ce == NULL) { break; }
            Color c = toRlColor(ce->color);
            if (ce->type == UI_CUSTOM_ICON) {
                float sz = ce->iconSize > 0.0f ? ce->iconSize : fminf(rect.width, rect.height);
                Rectangle iconRect = {
                    rect.x + (rect.width - sz) * 0.5f,
                    rect.y + (rect.height - sz) * 0.5f,
                    sz, sz
                };
                if (ce->animT == 0.0f) {
                    iconRect.x = roundf(iconRect.x);
                    iconRect.y = roundf(iconRect.y);
                }
                if (ce->icon == UI_ICON_SEARCH) {
                    uiDrawSearchIconAnimated(iconRect, c, ce->animT);
                }
                else {
                    uiDrawIcon(ce->icon, iconRect, c);
                }
            }
            else if (ce->type == UI_CUSTOM_SEARCH_ACCENT && ce->animT > 0.01f) {
                float barW = roundf(rect.width * ce->animT);
                float barX = roundf(rect.x + (rect.width - barW) * 0.5f);
                DrawRectangle((int)barX, (int)(rect.y + rect.height - 1.0f), (int)barW, 1, c);
            }
            else if (ce->type == UI_CUSTOM_ROTATED_RAIL && ce->text != NULL) {
                Font f = getFontOrDefault(fonts ? fonts->fonts : NULL, ce->fontId);
                float fs = (float)(ce->fontSize > 0 ? ce->fontSize : 11);
                float sp = 2.0f;
                Vector2 sz = MeasureTextEx(f, ce->text, fs, sp);

                float visTop = rect.y;
                float visBot = rect.y + rect.height;
                if (scissorDepth > 0) {
                    Rectangle sc = scissorStack[scissorDepth - 1];
                    visTop = fmaxf(visTop, sc.y);
                    visBot = fminf(visBot, sc.y + sc.height);
                }
                float spanH = fmaxf(0.0f, visBot - visTop);
                float centerY = (spanH >= sz.x + 8.0f)
                    ? (visTop + (spanH + sz.x) * 0.5f)
                    : (rect.y + (rect.height + sz.x) * 0.5f);

                Vector2 pos = {
                    floorf(rect.x + (rect.width - sz.y) * 0.5f),
                    floorf(centerY)
                };
                DrawTextPro(f, ce->text, pos, (Vector2){ 0.0f, 0.0f }, -90.0f, fs, sp, c);
            }
            else if (ce->type == UI_CUSTOM_CAPTURE_DOT) {
                DrawCircleV((Vector2){ roundf(rect.x + rect.width * 0.5f), roundf(rect.y + rect.height * 0.5f) }, 4.0f, c);
            }
            else if (ce->type == UI_CUSTOM_COLOR_CHIP) {
                DrawRectangleRec(rect, c);
            }
            else if (ce->type == UI_CUSTOM_TACK_PIN) {
                float sz = ce->iconSize > 0.0f ? ce->iconSize : 11.0f;
                Rectangle pinRect = { rect.x + 2.0f, rect.y + 2.0f, sz, sz };
                uiDrawIcon(UI_ICON_TACK_CORNER, pinRect, c);
            }
            else if (ce->type == UI_CUSTOM_SCROLLBAR && ce->maxScrollY > 1.0f && ce->totalH > ce->viewportH) {
                float trackX = rect.x + rect.width - 5.0f;
                float trackY = rect.y + 4.0f;
                float trackH = fmaxf(12.0f, rect.height - 8.0f);
                float thumbH = fmaxf(28.0f, trackH * (ce->viewportH / ce->totalH));
                if (thumbH > trackH) { thumbH = trackH; }
                float ratio = ce->scrollY / ce->maxScrollY;
                if (ratio < 0.0f) ratio = 0.0f;
                if (ratio > 1.0f) ratio = 1.0f;
                float thumbY = trackY + ratio * (trackH - thumbH);
                DrawRectangle((int)roundf(trackX), (int)roundf(thumbY), 3, (int)roundf(thumbH), c);
            }
            break;
        }
        default:
            break;
        }
    }

    while (scissorDepth > 0) {
        scissorDepth--;
        EndScissorMode();
    }
    drawDeleteToast(state, fonts);
    drawActionTooltip(state, fonts);
    uiQrModalDraw(state, fonts);
}
