#include "uiApp.h"
#include "uiTheme.h"
#include "uiTypes.h"
#include "uiPlatform.h"
#include "uiRenderer.h"
#include "uiSections.h"
#include "settings.h"
#include "raylib.h"
#include <stdio.h>
#include <string.h>

int uiAppRunSmokeTest(void) {
    if (!uiAppCreate()) {
        FILE* f = NULL;
        fopen_s(&f, "smoke_test_result.txt", "w");
        if (f) { fprintf(f, "FAIL: uiAppCreate failed\n"); fclose(f); }
        return 1;
    }

    UiState* state = uiAppGetState();
    const UiFonts* fonts = uiAppGetFonts();
    state->smokeTestMode = true;

    char backendReport[2048] = { 0 };
    bool backendOk = uiPlatformRunBackendSelfTest(backendReport, sizeof(backendReport));

    char glRenderer[256] = { 0 };
    char glVendor[256] = { 0 };
    uiPlatformGetOpenGlRenderer(glRenderer, sizeof(glRenderer), glVendor, sizeof(glVendor));
    bool gpuOk = (glRenderer[0] != '\0' &&
                  strcmp(glRenderer, "(null)") != 0 &&
                  strstr(glRenderer, "GDI Generic") == NULL &&
                  strstr(glRenderer, "NVIDIA") == NULL &&
                  strstr(glVendor, "NVIDIA") == NULL);

    Font defFont = GetFontDefault();
    static const int expectedBaseSizes[UI_FONT_COUNT] = { 10, 11, 12, 13, 13, 14, 15, 15 };
    bool fontsOk = (fonts != NULL && fonts->loaded);
    for (int i = 0; i < UI_FONT_COUNT && fontsOk; i++) {
        if (fonts->fonts[i].texture.id == 0 ||
            fonts->fonts[i].texture.id == defFont.texture.id ||
            fonts->fonts[i].baseSize != expectedBaseSizes[i]) {
            fontsOk = false;
        }
    }

    char fitBuf[64];
    uiRendererFitText(fonts, UI_FONT_TITLE_15, 15.0f, 120.0f, "", fitBuf, sizeof(fitBuf));
    bool fitEmptyOk = (fitBuf[0] == '\0');
    uiRendererFitText(fonts, UI_FONT_TITLE_15, 15.0f, 90.0f,
        "A very long URL https://github.com/The-NeXeR/ClipThat/issues/12345", fitBuf, sizeof(fitBuf));
    size_t flen = strlen(fitBuf);
    bool fitTruncOk = (flen >= 3 && strcmp(fitBuf + flen - 3, "...") == 0);
    uiRendererFitText(fonts, UI_FONT_META_12, 12.0f, 70.0f,
        "RGB(229, 169, 59) \xC2\xB7 14m \xC2\xB7 figma.exe", fitBuf, sizeof(fitBuf));
    bool fitUtf8Ok = (fitBuf[0] != '\0');
    bool fitOk = fitEmptyOk && fitTruncOk && fitUtf8Ok;

    struct ClipboardEntry* sample = uiPlatformCreateSampleHistory();
    state->ramHead = sample;
    state->activeTab = UI_TAB_ALL;
    state->searchFocused = false;
    state->searchFocusAnim = 0.0f;
    uiRebuildItems(state);

    bool noCaretInitiallyOk = (!state->searchFocused && state->searchFocusAnim == 0.0f);
    bool countDefaultOk = (state->itemCount == 7 && state->pinnedCount == 2 && state->recentCount == 5);

    SetWindowSize(UI_DEFAULT_W, UI_DEFAULT_H);
    for (int i = 0; i < 4; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    TakeScreenshot("smoke_layer1_520x640.png");

    bool unicodeRubikOk = false;
    {
        Font tf = fonts->fonts[UI_FONT_TITLE_15];
        static const int reqCps[] = { 0x00E9, 0x0414, 0x067E, 0x05D0, 0x20AC };
        unicodeRubikOk = (tf.glyphs != NULL && tf.glyphCount > 0);
        for (size_t k = 0; k < sizeof(reqCps) / sizeof(reqCps[0]) && unicodeRubikOk; k++) {
            int gi = GetGlyphIndex(tf, reqCps[k]);
            if (gi < 0 || gi >= tf.glyphCount || tf.glyphs[gi].value != reqCps[k]) {
                unicodeRubikOk = false;
            }
        }
    }
    const char* uniLine = "Caf\xC3\xA9 \xC2\xB7 \xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xC2\xB7 \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 \xC2\xB7 \xE4\xB8\xAD\xE6\x96\x87 \xC2\xB7 \xE2\x9C\x93 \xF0\x9F\x98\x80";
    Clay_TextElementConfig uniCfg = { .fontId = UI_FONT_TITLE_15, .fontSize = 15 };
    Clay_Dimensions uniDim = uiRendererMeasureText(
        (Clay_StringSlice){ .length = (int32_t)strlen(uniLine), .chars = uniLine },
        &uniCfg,
        (void*)fonts->fonts
    );
    bool unicodeOk = unicodeRubikOk && (uniDim.width > 80.0f);
    if (state->itemCount >= 4) {
        _snprintf_s(state->items[0].title, sizeof(state->items[0].title), _TRUNCATE, "%s", uniLine);
        _snprintf_s(state->items[1].title, sizeof(state->items[1].title), _TRUNCATE,
            "Cr\xC3\xA8me br\xC3\xBBl\xC3\xA9" "e \xC2\xB7 \xE2\x82\xAC" "42 \xC2\xB7 \xD0\x94\xD0\xB0 \xC2\xB7 \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D");
        _snprintf_s(state->items[2].title, sizeof(state->items[2].title), _TRUNCATE,
            "\xD9\xBE \xDA\x86 \xDA\xAF \xDB\x8C \xC2\xB7 \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85");
        _snprintf_s(state->items[3].title, sizeof(state->items[3].title), _TRUNCATE,
            "\xE4\xB8\xAD\xE6\x96\x87 \xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88 \xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4 \xC2\xB7 \xE2\x9C\x93 \xE2\x98\x85 \xF0\x9F\x98\x80");
        for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
        TakeScreenshot("smoke_unicode.png");
        uiRebuildItems(state);
    }

    state->searchFocused = true;
    state->caretPhase = 0.0f;
    for (int i = 0; i < 24; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    float savedSearchAnim = state->searchFocusAnim;
    bool searchAnimOk = (savedSearchAnim > 0.95f);
    TakeScreenshot("smoke_search_focused.png");

    state->searchFocused = false;
    for (int i = 0; i < 24; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }

    Clay_ElementData pinBtnData = Clay_GetElementData(CLAY_IDI("RowAction", 0));
    Clay_ElementData qrBtnData = Clay_GetElementData(CLAY_IDI("RowAction", 1));
    Clay_ElementData delBtnData = Clay_GetElementData(CLAY_IDI("RowAction", 2));
    Clay_ElementData extraBtnData = Clay_GetElementData(CLAY_IDI("RowAction", 3));
    float aimX = pinBtnData.found ? (pinBtnData.boundingBox.x + pinBtnData.boundingBox.width * 0.5f) : 340.0f;
    float aimY = pinBtnData.found ? (pinBtnData.boundingBox.y + pinBtnData.boundingBox.height * 0.5f) : 152.0f;
    for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(aimX, aimY, 1.0f / 60.0f); }
    int savedHoverBtn = state->hoveredActionBtn;
    float savedHoverAnim = state->actionHoverAnim[0];
    float savedTipAnim = state->tooltipAnim;
    char savedTipText[32] = { 0 };
    _snprintf_s(savedTipText, sizeof(savedTipText), _TRUNCATE, "%s", state->tooltipText);

    bool qrHoverOk = false;
    if (qrBtnData.found) {
        float qx = qrBtnData.boundingBox.x + qrBtnData.boundingBox.width * 0.5f;
        float qy = qrBtnData.boundingBox.y + qrBtnData.boundingBox.height * 0.5f;
        for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(qx, qy, 1.0f / 60.0f); }
        qrHoverOk = (state->hoveredActionBtn == 1 &&
                     state->actionHoverAnim[1] > 0.90f &&
                     strcmp(state->tooltipText, "QR code") == 0);
        TakeScreenshot("smoke_qr_hover.png");
    }

    bool delHoverOk = false;
    if (delBtnData.found) {
        float delX = delBtnData.boundingBox.x + delBtnData.boundingBox.width * 0.5f;
        float delY = delBtnData.boundingBox.y + delBtnData.boundingBox.height * 0.5f;
        for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(delX, delY, 1.0f / 60.0f); }
        delHoverOk = (state->hoveredActionBtn == 2 &&
                      state->actionHoverAnim[2] > 0.90f &&
                      strcmp(state->tooltipText, "Delete") == 0);
    }

    bool actionHoverOk = (savedHoverBtn == 0 &&
                          savedHoverAnim > 0.90f &&
                          savedTipAnim > 0.90f &&
                          strcmp(savedTipText, "Unpin") == 0 &&
                          qrHoverOk &&
                          delHoverOk &&
                          !extraBtnData.found);
    TakeScreenshot("smoke_action_tooltip.png");

    for (int i = 0; i < 16; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }

    bool qrModalAsciiOk = false;
    bool qrModalPersianOk = false;
    bool qrModalDenseOk = false;
    int asciiCardPx = 0;
    int denseCardPx = 0;
    state->pendingAction = UI_ACT_SHOW_QR;
    state->pendingActionIndex = 0;
    for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    {
        Rectangle mr = { 0 }, cr = { 0 };
        int mp = 0;
        uiQrModalComputeRect(state, &mr, &cr, &mp, &asciiCardPx);
        qrModalAsciiOk = state->qrModalOpen && state->qrModalAnim > 0.95f &&
                         !state->qrMatrix.hasNonAscii && mp >= 4 && asciiCardPx > 100;
        TakeScreenshot("smoke_qr_ascii.png");
    }

    const char* faQr = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 \xD8\xAF\xD9\x86\xDB\x8C\xD8\xA7 \xC2\xB7 \xD9\xBE \xDA\x86 \xDA\x98 \xDA\xAF \xDB\x8C \xC2\xB7 \xDB\xB0\xDB\xB1\xDB\xB2\xDB\xB3\xDB\xB4\xDB\xB5\xDB\xB6\xDB\xB7\xDB\xB8\xDB\xB9";
    if (qrCodeGetOrGenerateUtf8(faQr, strlen(faQr), &state->qrMatrix)) {
        _snprintf_s(state->qrPreviewText, sizeof(state->qrPreviewText), _TRUNCATE, "%s", faQr);
        _snprintf_s(state->qrMetaText, sizeof(state->qrMetaText), _TRUNCATE,
            "QR v%d \xC2\xB7 %d B \xC2\xB7 UTF-8", state->qrMatrix.version, state->qrMatrix.utf8Bytes);
        state->qrModalOpen = true;
        for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
        qrModalPersianOk = state->qrModalOpen && state->qrMatrix.hasNonAscii && state->qrModalAnim > 0.95f;
        TakeScreenshot("smoke_qr_persian.png");
    }

    char denseQr[1150];
    memset(denseQr, 'X', 1100);
    denseQr[1100] = '\0';
    if (qrCodeGetOrGenerateUtf8(denseQr, 1100, &state->qrMatrix)) {
        _snprintf_s(state->qrPreviewText, sizeof(state->qrPreviewText), _TRUNCATE, "Dense payload (1,100 bytes)");
        _snprintf_s(state->qrMetaText, sizeof(state->qrMetaText), _TRUNCATE,
            "QR v%d \xC2\xB7 %d B \xC2\xB7 Dense", state->qrMatrix.version, state->qrMatrix.utf8Bytes);
        state->qrModalOpen = true;
        for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
        Rectangle mr = { 0 }, cr = { 0 };
        int mp = 0;
        uiQrModalComputeRect(state, &mr, &cr, &mp, &denseCardPx);
        qrModalDenseOk = state->qrModalOpen && state->qrMatrix.isDense && denseCardPx > asciiCardPx && mp >= 2;
        TakeScreenshot("smoke_qr_dense.png");
    }

    SetWindowSize(UI_DEFAULT_W, UI_DEFAULT_H);
    state->qrModalOpen = false;
    state->qrCloseHovered = false;
    state->suppressClicksThisFrame = false;
    for (int i = 0; i < 20; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    bool qrModalOk = qrModalAsciiOk && qrModalPersianOk && qrModalDenseOk &&
                     (state->qrModalAnim < 0.05f) && (state->pendingAction == UI_ACT_NONE);

    _snprintf_s(state->searchUtf8, sizeof(state->searchUtf8), _TRUNCATE, "zzzz_no_match_999");
    state->searchLen = strlen(state->searchUtf8);
    state->searchFocused = true;
    uiRebuildItems(state);
    bool emptySearchCountOk = (state->itemCount == 0);
    for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }

    state->searchLen = 0;
    state->searchUtf8[0] = '\0';
    state->searchFocused = false;
    uiRebuildItems(state);

    const Settings* s = settingsGet();
    ShortcutBinding origPaste = s->shortcutPaste;
    ShortcutBinding origPlain = s->shortcutPlainPaste;
    ShortcutBinding origPin   = s->shortcutPin;
    ShortcutBinding origDel   = s->shortcutDelete;

    settingsSetShortcut(SHORTCUT_PASTE,       (ShortcutBinding){ CLIP_MOD_CONTROL, 0x0D });
    settingsSetShortcut(SHORTCUT_PLAIN_PASTE, (ShortcutBinding){ CLIP_MOD_ALT | CLIP_MOD_SHIFT, 'V' });
    settingsSetShortcut(SHORTCUT_PIN,         (ShortcutBinding){ CLIP_MOD_ALT, 'K' });
    settingsSetShortcut(SHORTCUT_DELETE,      (ShortcutBinding){ CLIP_MOD_CONTROL, 'D' });
    for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    TakeScreenshot("smoke_custom_shortcuts.png");

    settingsSetShortcut(SHORTCUT_PASTE,       origPaste);
    settingsSetShortcut(SHORTCUT_PLAIN_PASTE, origPlain);
    settingsSetShortcut(SHORTCUT_PIN,         origPin);
    settingsSetShortcut(SHORTCUT_DELETE,      origDel);

    state->activeTab = UI_TAB_PINNED; uiRebuildItems(state);
    bool tabPinnedOk = (state->itemCount == 2);
    state->activeTab = UI_TAB_IMAGES; uiRebuildItems(state);
    bool tabImageOk = (state->itemCount == 1);
    state->activeTab = UI_TAB_FILES; uiRebuildItems(state);
    bool tabFileOk = (state->itemCount == 1);
    state->activeTab = UI_TAB_ALL;
    _snprintf_s(state->searchUtf8, sizeof(state->searchUtf8), _TRUNCATE, "ClipThat");
    state->searchLen = strlen(state->searchUtf8);
    uiRebuildItems(state);
    bool searchOk = (state->itemCount == 2);
    state->searchLen = 0; state->searchUtf8[0] = '\0';
    uiRebuildItems(state);

    uiPlatformToggleSamplePin(&sample, state->items[2].source, true);
    state->ramHead = sample;
    uiRebuildItems(state);
    bool pinIncOk = (state->pinnedCount == 3);

    state->pendingAction = UI_ACT_DELETE;
    state->pendingActionIndex = 3;
    uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f);
    for (int i = 0; i < 5; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    bool delMidOk = state->deleteActive && state->deleteAnim > 0.30f && state->deleteAnim < 0.90f;
    TakeScreenshot("smoke_delete_mid.png");

    for (int i = 0; i < 12; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    sample = (struct ClipboardEntry*)state->ramHead;
    bool delCommitOk = !state->deleteActive && (state->itemCount == 6) &&
                       (state->deleteToastAnim > 0.80f) && (strstr(state->deleteToastText, "Removed") != NULL);
    TakeScreenshot("smoke_delete_toast.png");

    state->pendingAction = UI_ACT_DELETE;
    state->pendingActionIndex = 3;
    uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f);
    for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    state->pendingAction = UI_ACT_DELETE;
    state->pendingActionIndex = 3;
    uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f);
    for (int i = 0; i < 16; i++) { uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f); }
    sample = (struct ClipboardEntry*)state->ramHead;
    bool delRapidOk = !state->deleteActive && (state->itemCount == 4);
    bool delOk = delMidOk && delCommitOk && delRapidOk;

    uiPlatformClearEntryList(&sample);
    sample = uiPlatformCreateLargeSampleHistory(5000);
    state->ramHead = sample;
    state->activeTab = UI_TAB_ALL;
    state->scrollY = 0.0f;
    state->targetScrollY = 0.0f;

    double t0 = GetTime();
    uiRebuildItems(state);
    bool load5kOk = (state->itemCount == 5000);

    static const char* queries[] = { "499", "ClipThat", "payload", "99999_none", "" };
    bool search5kOk = true;
    for (int q = 0; q < 5; q++) {
        _snprintf_s(state->searchUtf8, sizeof(state->searchUtf8), _TRUNCATE, "%s", queries[q]);
        state->searchLen = strlen(state->searchUtf8);
        uiRebuildItems(state);
        uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f);
        if (q == 3 && state->itemCount != 0) { search5kOk = false; }
        if (q == 4 && state->itemCount != 5000) { search5kOk = false; }
    }

    state->targetScrollY = 12000.0f;
    for (int i = 0; i < 25; i++) {
        uiAppRenderTestFrame(200.0f, 150.0f, 1.0f / 60.0f);
    }
    bool scroll5kOk = (state->maxScrollY > 200000.0f && state->scrollY > 9000.0f);

    SetWindowSize(420, 460);
    for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(180.0f, 150.0f, 1.0f / 60.0f); }
    bool resizeMinOk = (GetScreenWidth() == 420 && GetScreenHeight() == 460);

    SetWindowSize(680, 760);
    for (int i = 0; i < 3; i++) { uiAppRenderTestFrame(180.0f, 150.0f, 1.0f / 60.0f); }
    bool resizeMaxOk = (GetScreenWidth() == 680 && GetScreenHeight() == 760);
    double loadMs = (GetTime() - t0) * 1000.0;

    for (int i = 0; i < 45; i++) { uiAppRenderTestFrame(180.0f, 150.0f, 1.0f / 30.0f); }
    bool idleOk = !uiInputHasFastAnimations(state) && (state->renderedFrameCount > 0);

    bool clayOk = !state->clayErrorTriggered;
    bool allPassed = backendOk && gpuOk && fontsOk && fitOk && unicodeOk &&
                     noCaretInitiallyOk && countDefaultOk && searchAnimOk &&
                     actionHoverOk && qrModalOk && emptySearchCountOk && tabPinnedOk &&
                     tabImageOk && tabFileOk && searchOk && pinIncOk && delOk &&
                     load5kOk && search5kOk && scroll5kOk && resizeMinOk && resizeMaxOk &&
                     idleOk && clayOk;

    FILE* rep = NULL;
    fopen_s(&rep, "smoke_test_result.txt", "w");
    if (rep) {
        fprintf(rep, "%s", backendReport);
        fprintf(rep, "GL_VENDOR: %s\n", glVendor);
        fprintf(rep, "GL_RENDERER: %s\n", glRenderer);
        fprintf(rep, "gpu_integrated_default: %s\n", gpuOk ? "PASS" : "FAIL");
        fprintf(rep, "embedded_1to1_rubik_fonts_8slots: %s\n", fontsOk ? "PASS" : "FAIL");
        fprintf(rep, "text_fit_utf8_ellipsis: %s\n", fitOk ? "PASS" : "FAIL");
        fprintf(rep, "unicode_non_ascii_glyphs: %s (rubik=%d width=%.1f)\n",
                unicodeOk ? "PASS" : "FAIL", unicodeRubikOk ? 1 : 0, uniDim.width);
        fprintf(rep, "search_unfocused_initially: %s\n", noCaretInitiallyOk ? "PASS" : "FAIL");
        fprintf(rep, "default_counts_7_2_5: %s\n", countDefaultOk ? "PASS" : "FAIL");
        fprintf(rep, "search_focus_anim: %s (anim=%.3f)\n", searchAnimOk ? "PASS" : "FAIL", savedSearchAnim);
        fprintf(rep, "action_hover_tooltip_anim: %s (btn=%d anim=%.3f tipAnim=%.3f tip=\"%s\")\n",
                actionHoverOk ? "PASS" : "FAIL", savedHoverBtn, savedHoverAnim,
                savedTipAnim, savedTipText);
        fprintf(rep, "qr_modal_ascii_persian_dense: %s (asc=%d/%dpx fa=%d dense=%d/%dpx)\n",
                qrModalOk ? "PASS" : "FAIL",
                qrModalAsciiOk ? 1 : 0, asciiCardPx,
                qrModalPersianOk ? 1 : 0,
                qrModalDenseOk ? 1 : 0, denseCardPx);
        fprintf(rep, "empty_search_zero_crash: %s\n", emptySearchCountOk ? "PASS" : "FAIL");
        fprintf(rep, "tabs_search_pin_delete: %s (delMid=%d delCommit=%d delRapid=%d toast=\"%s\")\n",
                (tabPinnedOk && tabImageOk && tabFileOk && searchOk && pinIncOk && delOk) ? "PASS" : "FAIL",
                delMidOk ? 1 : 0, delCommitOk ? 1 : 0, delRapidOk ? 1 : 0, state->deleteToastText);
        fprintf(rep, "stress_5000_virtual_search_scroll_resize: %s (5000 items, scrollY=%.1f, %.1f ms)\n",
                (load5kOk && search5kOk && scroll5kOk && resizeMinOk && resizeMaxOk) ? "PASS" : "FAIL",
                state->scrollY, loadMs);
        fprintf(rep, "idle_zero_fps_ready: %s (frames=%llu)\n",
                idleOk ? "PASS" : "FAIL", (unsigned long long)state->renderedFrameCount);
        fprintf(rep, "clay_zero_errors: %s (%s)\n", clayOk ? "PASS" : "FAIL", state->lastClayError);
        fprintf(rep, "OVERALL: %s\n", allPassed ? "PASS" : "FAIL");
        fclose(rep);
    }

    uiPlatformClearEntryList(&sample);
    state->ramHead = NULL;
    uiAppShutdown();
    return allPassed ? 0 : 1;
}
