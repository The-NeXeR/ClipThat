#include "uiRenderer.h"
#include "uiIcons.h"
#include "uiPlatform.h"
#include "resources.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int buildUiCodepoints(int* out, int cap) {
    int n = 0;
    for (int cp = 32; cp <= 126 && n < cap; cp++) { out[n++] = cp; }
    static const int extras[] = { 0x00B7, 0x00D7, 0x2014, 0x2026 };
    for (size_t i = 0; i < sizeof(extras) / sizeof(extras[0]) && n < cap; i++) {
        out[n++] = extras[i];
    }
    return n;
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
    int cps[128];
    int cpCount = buildUiCodepoints(cps, 128);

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

    outFonts->fonts[UI_FONT_LEGEND_10]  = bakeEmbeddedFont(rubikReg, rubikRegSz, 10, cps, cpCount);
    outFonts->fonts[UI_FONT_LABEL_11]   = bakeEmbeddedFont(rubikMed, rubikMedSz, 11, cps, cpCount);
    outFonts->fonts[UI_FONT_META_12]    = bakeEmbeddedFont(rubikReg, rubikRegSz, 12, cps, cpCount);
    outFonts->fonts[UI_FONT_TAB_13]     = bakeEmbeddedFont(rubikReg, rubikRegSz, 13, cps, cpCount);
    outFonts->fonts[UI_FONT_TAB_MED_13] = bakeEmbeddedFont(rubikMed, rubikMedSz, 13, cps, cpCount);
    outFonts->fonts[UI_FONT_CODE_14]    = bakeDiskFont(monoCandidates, 2, 14, cps, cpCount, rubikReg, rubikRegSz);
    outFonts->fonts[UI_FONT_SEARCH_15]  = bakeEmbeddedFont(rubikReg, rubikRegSz, 15, cps, cpCount);
    outFonts->fonts[UI_FONT_TITLE_15]   = bakeEmbeddedFont(rubikMed, rubikMedSz, 15, cps, cpCount);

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

static float glyphAdvance(Font f, int cp, float scale) {
    int idx = GetGlyphIndex(f, cp);
    if (idx >= 0 && idx < f.glyphCount) {
        float adv = (f.glyphs[idx].advanceX != 0)
            ? (float)f.glyphs[idx].advanceX
            : (f.recs[idx].width + (float)f.glyphs[idx].offsetX);
        return adv * scale;
    }
    return 0.0f;
}

static float measureSliceWidth(Font f, const char* chars, int length, float fontSize, float letterSpacing) {
    if (chars == NULL || length <= 0 || f.baseSize <= 0) { return 0.0f; }
    float scale = fontSize / (float)f.baseSize;
    float w = 0.0f;
    int offset = 0;
    while (offset < length) {
        int cpSize = 0;
        int cp = decodeUtf8Bounded(chars + offset, length - offset, &cpSize);
        if (cpSize <= 0) { break; }
        w += glyphAdvance(f, cp, scale) + letterSpacing;
        offset += cpSize;
    }
    return w;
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

    Font f = getFontOrDefault(fonts != NULL ? fonts->fonts : NULL, fontId);
    if (f.baseSize <= 0 || maxWidth <= 14.0f) { return; }

    float fullW = measureSliceWidth(f, dst, len, fontSize, 0.0f);
    if (fullW <= maxWidth) { return; }

    float ellW = measureSliceWidth(f, "...", 3, fontSize, 0.0f);
    float budget = maxWidth - ellW;
    if (budget < 0.0f) { budget = 0.0f; }

    float scale = fontSize / (float)f.baseSize;
    float acc = 0.0f;
    int cut = 0;
    while (cut < len) {
        int cpSize = 0;
        int cp = decodeUtf8Bounded(dst + cut, len - cut, &cpSize);
        if (cpSize <= 0) { break; }
        float adv = glyphAdvance(f, cp, scale);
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

    for (int i = 0; i <= text.length; i++) {
        if (i == text.length || text.chars[i] == '\n') {
            float curWidth = measureSliceWidth(f, text.chars + lineStart, i - lineStart, fontSize, letterSpacing);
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

static void drawTruncatedText(Font f, const Clay_TextRenderData* td, Vector2 pos, float availW, Color col) {
    if (td->stringContents.length <= 0 || td->stringContents.chars == NULL) { return; }
    char buf[512];
    int len = td->stringContents.length;
    if (len >= (int)sizeof(buf)) { len = (int)sizeof(buf) - 1; }
    memcpy(buf, td->stringContents.chars, (size_t)len);
    buf[len] = '\0';

    float fontSize = (float)td->fontSize;
    float spacing = (float)td->letterSpacing;
    float fullW = measureSliceWidth(f, buf, len, fontSize, spacing) - spacing;

    if (availW > 14.0f && fullW > availW + 1.0f && f.baseSize > 0) {
        float ellW = measureSliceWidth(f, "...", 3, fontSize, spacing) - spacing;
        float targetW = availW - ellW;
        if (targetW < 0.0f) { targetW = 0.0f; }
        float acc = 0.0f;
        int cut = 0;
        float scale = fontSize / (float)f.baseSize;
        while (cut < len) {
            int cpSize = 0;
            int cp = decodeUtf8Bounded(buf + cut, len - cut, &cpSize);
            if (cpSize <= 0) { break; }
            float step = glyphAdvance(f, cp, scale) + spacing;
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
    DrawTextEx(f, buf, snappedPos, fontSize, spacing, col);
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
    DrawTextEx(f, state->tooltipText, (Vector2){ bx + padX, by + padY }, fontSize, 0.0f, toRlColor(txtCol));
}

static void drawDeleteToast(const UiState* state, const UiFonts* fonts) {
    if (state == NULL || state->deleteToastAnim <= 0.02f || state->deleteToastText[0] == '\0') { return; }
    Font f = getFontOrDefault(fonts ? fonts->fonts : NULL, UI_FONT_LEGEND_10);
    float fontSize = 10.0f;
    float tw = measureSliceWidth(f, state->deleteToastText, (int)strlen(state->deleteToastText), fontSize, 0.0f);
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
    DrawTextEx(f, state->deleteToastText, (Vector2){ bx + padL, by + padY }, fontSize, 0.0f, toRlColor(txtCol));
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
            drawTruncatedText(f, td, (Vector2){ rect.x, rect.y }, availW, c);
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
}
