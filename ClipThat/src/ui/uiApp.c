#include "uiApp.h"
#include "uiTheme.h"
#include "uiTypes.h"
#include "uiPlatform.h"
#include "uiRenderer.h"
#include "uiSections.h"
#include "settings.h"
#include "qrCode.h"
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static UiState gState = { 0 };
static UiFonts gFonts = { 0 };
static bool gInitialized = false;

static void onPlatformCloseRequest(void) {
    uiAppHide();
}

static void onClayError(Clay_ErrorData errorData) {
    if (!gState.clayErrorTriggered) {
        gState.clayErrorTriggered = true;
        int len = errorData.errorText.length;
        if (len >= (int)sizeof(gState.lastClayError)) {
            len = (int)sizeof(gState.lastClayError) - 1;
        }
        if (errorData.errorText.chars != NULL && len > 0) {
            memcpy(gState.lastClayError, errorData.errorText.chars, (size_t)len);
            gState.lastClayError[len] = '\0';
        }
    }
}

static void reloadFullDbCache(UiState* state) {
    if (state->smokeTestMode) { return; }
    uiPlatformClearEntryList(&state->allDbEntries);
    uiPlatformLoadAllEntries(settingsGet()->dbHistoryCount, &state->allDbEntries);
}

static void makeDeleteToastPreview(const char* title, char* out, size_t outSize) {
    if (out == NULL || outSize == 0) { return; }
    if (title == NULL || title[0] == '\0') {
        _snprintf_s(out, outSize, _TRUNCATE, "Removed entry");
        return;
    }
    char shortTitle[40];
    size_t i = 0;
    while (title[i] != '\0' && i < 32) {

        if (i >= 29 && ((unsigned char)title[i] & 0xC0) == 0x80) { break; }
        shortTitle[i] = title[i];
        i++;
    }
    while (i > 0 && ((unsigned char)shortTitle[i] & 0xC0) == 0x80) { i--; }
    shortTitle[i] = '\0';
    if (title[i] != '\0') {
        _snprintf_s(out, outSize, _TRUNCATE, "Removed \xC2\xB7 %s...", shortTitle);
    }
    else {
        _snprintf_s(out, outSize, _TRUNCATE, "Removed \xC2\xB7 %s", shortTitle);
    }
}

void uiAppCommitPendingDelete(UiState* state) {
    if (state == NULL || !state->deleteActive) { return; }
    const struct ClipboardEntry* src = state->deletingSource;
    state->deleteActive = false;
    state->deletingIndex = -1;
    state->deleteAnim = 0.0f;
    state->deletingSource = NULL;
    if (src != NULL) {
        if (state->smokeTestMode) {
            uiPlatformDeleteSampleEntry((struct ClipboardEntry**)&state->ramHead, src);
            uiRebuildItems(state);
        }
        else {
            uiPlatformDeleteEntry(src);
        }
    }
}

static void executePendingAction(UiState* state) {
    if (state->pendingTabClick >= 0) {
        uiAppCommitPendingDelete(state);
        state->activeTab = (UiFilterTab)state->pendingTabClick;
        state->pendingTabClick = -1;
        state->selectedIndex = 0;
        state->scrollY = 0.0f;
        state->targetScrollY = 0.0f;
        uiRebuildItems(state);
        return;
    }

    UiActionRequest act = state->pendingAction;
    int idx = state->pendingActionIndex;
    state->pendingAction = UI_ACT_NONE;
    state->pendingActionIndex = -1;

    if (act == UI_ACT_NONE) { return; }
    if (act == UI_ACT_HIDE) {
        uiAppCommitPendingDelete(state);
        uiAppHide();
        return;
    }

    if (state->deleteActive) {
        bool wasBefore = (state->deletingIndex >= 0 && idx > state->deletingIndex);
        uiAppCommitPendingDelete(state);
        if (wasBefore) { idx--; }
        if (idx >= state->itemCount) { idx = state->itemCount - 1; }
    }

    if (idx < 0 || idx >= state->itemCount) { return; }
    const struct ClipboardEntry* targetEntry = state->items[idx].source;
    if (targetEntry == NULL) { return; }

    switch (act) {
    case UI_ACT_PASTE:
        uiPlatformPasteEntry(state->rlHwnd, state->pasteTargetHwnd, targetEntry, false);
        state->visible = false;
        break;
    case UI_ACT_PLAIN_PASTE:
        uiPlatformPasteEntry(state->rlHwnd, state->pasteTargetHwnd, targetEntry, true);
        state->visible = false;
        break;
    case UI_ACT_TOGGLE_PIN: {
        bool nextPin = !state->items[idx].pinned;
        if (state->smokeTestMode) {
            uiPlatformToggleSamplePin((struct ClipboardEntry**)&state->ramHead, targetEntry, nextPin);
            uiRebuildItems(state);
        }
        else {
            uiPlatformTogglePin(targetEntry, nextPin);
        }
        break;
    }
    case UI_ACT_SHOW_QR: {
        char utf8Buf[QR_MAX_UTF8_BYTES + 1];
        size_t utf8Len = 0;
        if (!uiPlatformEntryToUtf8(targetEntry, utf8Buf, sizeof(utf8Buf), &utf8Len) ||
            !qrCodeGetOrGenerateUtf8(utf8Buf, utf8Len, &state->qrMatrix)) {
            _snprintf_s(state->deleteToastText, sizeof(state->deleteToastText), _TRUNCATE, "Too large for QR (max 2,953 B)");
            state->deleteToastTimer = 1.6f;
            break;
        }
        _snprintf_s(state->qrPreviewText, sizeof(state->qrPreviewText), _TRUNCATE, "%s", state->items[idx].title);
        _snprintf_s(state->qrMetaText, sizeof(state->qrMetaText), _TRUNCATE,
            "QR v%d \xC2\xB7 %d B%s%s",
            state->qrMatrix.version,
            state->qrMatrix.utf8Bytes,
            state->qrMatrix.hasNonAscii ? " \xC2\xB7 UTF-8" : "",
            state->qrMatrix.isDense ? " \xC2\xB7 Dense" : "");
        state->qrModalOpen = true;
        state->qrCloseHovered = false;
        state->hoveredActionBtn = -1;
        state->hoveredActionRow = -1;
        state->tooltipAnim = 0.0f;
        state->tooltipText[0] = '\0';
        break;
    }
    case UI_ACT_DELETE:
        makeDeleteToastPreview(state->items[idx].title, state->deleteToastText, sizeof(state->deleteToastText));
        state->deleteActive = true;
        state->deletingIndex = idx;
        state->deletingSource = targetEntry;
        state->deleteAnim = 0.0f;
        state->deleteToastTimer = 1.45f;
        state->hoveredActionBtn = -1;
        state->hoveredActionRow = -1;
        state->tooltipAnim = 0.0f;
        state->tooltipText[0] = '\0';
        break;
    default:
        break;
    }
}

static void renderLayoutAndDraw(UiState* state) {
    state->windowW = GetScreenWidth();
    state->windowH = GetScreenHeight();
    if (state->windowW < 100) state->windowW = UI_DEFAULT_W;
    if (state->windowH < 100) state->windowH = UI_DEFAULT_H;

    state->customPoolUsed = 0;
    state->stringArenaUsed = 0;
    state->pendingTabClick = -1;

    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)state->windowW, (float)state->windowH });

    state->inFrame = true;
    Clay_BeginLayout();
    CLAY({
        .id = CLAY_ID("PopupRoot"),
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { .width = CLAY_SIZING_FIXED((float)state->windowW), .height = CLAY_SIZING_FIXED((float)state->windowH) },
            .padding = { 1, 1, 1, 1 }
        },
        .backgroundColor = UI_COL_BG_WINDOW,
        .border = { .color = UI_COL_BORDER_OUTER, .width = { 1, 1, 1, 1, 0 } }
    }) {
        uiBuildTitleBar(state);
        uiBuildSearchBar(state);
        uiBuildFilterTabs(state);
        uiBuildEntriesList(state);
        uiBuildFooter(state);
    }
    Clay_RenderCommandArray cmds = Clay_EndLayout();

    BeginDrawing();
    ClearBackground((Color){ 17, 17, 19, 255 });
    uiRendererDrawCommands(cmds, state, &gFonts);
    EndDrawing();
    state->inFrame = false;
    state->renderedFrameCount++;
    state->lastRenderTime = GetTime();
}

static bool handlePostDrawActions(UiState* state) {
    bool didAction = (state->pendingTabClick >= 0) || (state->pendingAction != UI_ACT_NONE);
    executePendingAction(state);

    if (state->deferredRefreshPending && state->visible) {
        state->deferredRefreshPending = false;
        uiAppRefresh(state->ramHead);
        didAction = true;
    }
    return didAction;
}

bool uiAppCreate(void) {
    if (gInitialized) { return true; }
    memset(&gState, 0, sizeof(gState));
    gState.windowW = UI_DEFAULT_W;
    gState.windowH = UI_DEFAULT_H;
    gState.pendingActionIndex = -1;
    gState.pendingTabClick = -1;
    gState.hoveredIndex = -1;
    gState.hoveredActionBtn = -1;
    gState.hoveredActionRow = -1;
    gState.selectedIndex = 0;
    gState.searchFocused = false;

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_TOPMOST);
    InitWindow(UI_DEFAULT_W, UI_DEFAULT_H, "ClipThat");
    if (!IsWindowReady()) { return false; }

    SetExitKey(KEY_NULL);
    SetTargetFPS(0);

    gState.rlHwnd = GetWindowHandle();
    gState.deletingIndex = -1;
    uiPlatformAttachWindow(gState.rlHwnd, onPlatformCloseRequest);

    uiRendererLoadFonts(&gFonts);
    gState.fontsPtr = &gFonts;

    Clay_SetMaxElementCount(8192);
    gState.clayArenaSize = (size_t)Clay_MinMemorySize();
    gState.clayArenaMem = malloc(gState.clayArenaSize);
    if (gState.clayArenaMem == NULL) {
        uiAppShutdown();
        return false;
    }
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(gState.clayArenaSize, gState.clayArenaMem);
    Clay_Initialize(arena, (Clay_Dimensions){ (float)UI_DEFAULT_W, (float)UI_DEFAULT_H },
        (Clay_ErrorHandler){ .errorHandlerFunction = onClayError });
    Clay_SetMeasureTextFunction(uiRendererMeasureText, gFonts.fonts);

    gInitialized = true;
    return true;
}

void uiAppShow(const struct ClipboardEntry* head, void* targetHwnd) {
    if (!gInitialized) { return; }
    gState.ramHead = head;
    gState.pasteTargetHwnd = targetHwnd;
    gState.searchLen = 0;
    gState.searchUtf8[0] = '\0';
    gState.searchFocused = false;
    gState.searchFocusAnim = 0.0f;
    gState.caretPhase = 0.0f;
    gState.hoveredActionBtn = -1;
    gState.hoveredActionRow = -1;
    gState.tooltipAnim = 0.0f;
    gState.tooltipText[0] = '\0';
    gState.deleteActive = false;
    gState.deletingIndex = -1;
    gState.deleteAnim = 0.0f;
    gState.deletingSource = NULL;
    gState.deleteToastTimer = 0.0f;
    gState.deleteToastAnim = 0.0f;
    gState.deleteToastText[0] = '\0';
    gState.qrModalOpen = false;
    gState.qrModalAnim = 0.0f;
    gState.qrCloseHovered = false;
    gState.activeTab = UI_TAB_ALL;
    gState.selectedIndex = 0;
    gState.scrollY = 0.0f;
    gState.targetScrollY = 0.0f;

    reloadFullDbCache(&gState);
    uiRebuildItems(&gState);

    uiPlatformShowAndFocus(gState.rlHwnd, gState.windowW, gState.windowH);
    uiPlatformResetKeyEdgeState();
    gState.visible = true;
    gState.showTimestamp = GetTime();
    gState.lastTickTime = gState.showTimestamp;
    gState.lastRenderTime = 0.0;
    gState.redrawFramesRemaining = 2;
}

void uiAppHide(void) {
    if (!gInitialized) { return; }
    uiAppCommitPendingDelete(&gState);
    gState.visible = false;
    gState.searchFocused = false;
    gState.searchFocusAnim = 0.0f;
    gState.hoveredActionBtn = -1;
    gState.tooltipAnim = 0.0f;
    gState.qrModalOpen = false;
    gState.qrModalAnim = 0.0f;
    gState.qrCloseHovered = false;
    gState.draggingWindow = false;
    gState.resizingWindow = false;
    gState.draggingScrollbar = false;
    uiPlatformClearEntryList(&gState.allDbEntries);
    uiPlatformHide(gState.rlHwnd);
}

void uiAppRefresh(const struct ClipboardEntry* head) {
    if (!gInitialized) { return; }
    gState.ramHead = head;
    if (gState.inFrame) {
        gState.deferredRefreshPending = true;
        return;
    }
    if (gState.visible) {
        reloadFullDbCache(&gState);
        uiRebuildItems(&gState);
        gState.redrawFramesRemaining = 2;
    }
}

bool uiAppIsVisible(void) {
    return gInitialized && gState.visible;
}

void uiAppTick(void) {
    if (!gInitialized || !gState.visible) { return; }

    double now = GetTime();
    if (!gState.draggingWindow && !gState.resizingWindow && !gState.draggingScrollbar &&
        (now - gState.showTimestamp) > 0.35 &&
        !uiPlatformIsForeground(gState.rlHwnd)) {
        uiAppHide();
        return;
    }

    float dt = (gState.lastTickTime > 0.0) ? (float)(now - gState.lastTickTime) : (1.0f / 60.0f);
    gState.lastTickTime = now;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f) dt = 0.05f;

    Vector2 m = GetMousePosition();
    Clay_SetPointerState((Clay_Vector2){ m.x, m.y }, IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    bool inputActive = uiInputUpdate(&gState, dt);

    bool paintDirty = uiPlatformConsumePaintDirty();
    bool sizeChanged = (GetScreenWidth() != gState.windowW || GetScreenHeight() != gState.windowH);
    bool hasFastAnim = uiInputHasFastAnimations(&gState);
    bool hasCaretOnly = (!hasFastAnim && gState.searchFocused);
    bool caretDue = hasCaretOnly && ((now - gState.lastRenderTime) >= 0.050);
    bool shouldDraw = inputActive || paintDirty || sizeChanged || hasFastAnim || caretDue || (gState.redrawFramesRemaining > 0);

    if (shouldDraw) {
        if (gState.redrawFramesRemaining > 0) {
            gState.redrawFramesRemaining--;
        }
        if (inputActive && gState.redrawFramesRemaining < 1) {
            gState.redrawFramesRemaining = 1;
        }

        double frameStart = GetTime();
        renderLayoutAndDraw(&gState);

        if (handlePostDrawActions(&gState) && gState.visible && gState.redrawFramesRemaining < 2) {
            gState.redrawFramesRemaining = 2;
        }

        if (gState.visible && (uiInputHasFastAnimations(&gState) || gState.redrawFramesRemaining > 0)) {
            double elapsedMs = (GetTime() - frameStart) * 1000.0;
            if (elapsedMs < 16.0) {
                unsigned int remMs = (unsigned int)(16.0 - elapsedMs);
                if (remMs >= 1u) {
                    uiPlatformWaitForEvents(remMs);
                }
            }
        }
        return;
    }

    unsigned int waitMs = 200u;
    if (hasCaretOnly) {
        double remMs = 50.0 - (now - gState.lastRenderTime) * 1000.0;
        if (remMs < 1.0) remMs = 1.0;
        if (remMs > 50.0) remMs = 50.0;
        waitMs = (unsigned int)remMs;
    }
    uiPlatformWaitForEvents(waitMs);
    PollInputEvents();
}

void uiAppShutdown(void) {
    if (!gInitialized && gState.clayArenaMem == NULL && gState.items == NULL) {
        return;
    }
    uiAppCommitPendingDelete(&gState);
    uiPlatformClearEntryList(&gState.allDbEntries);
    free(gState.items);
    gState.items = NULL;
    gState.itemCount = 0;
    gState.itemCapacity = 0;

    free(gState.clayArenaMem);
    gState.clayArenaMem = NULL;

    uiRendererUnloadFonts(&gFonts);
    qrCodeCacheClear();
    if (IsWindowReady()) {
        CloseWindow();
    }
    gInitialized = false;
    gState.visible = false;
}

UiState* uiAppGetState(void) {
    return &gState;
}

const UiFonts* uiAppGetFonts(void) {
    return &gFonts;
}

void uiAppRenderTestFrame(float simMouseX, float simMouseY, float fixedDt) {
    Clay_SetPointerState((Clay_Vector2){ simMouseX, simMouseY }, false);
    uiInputAnimate(&gState, fixedDt);
    renderLayoutAndDraw(&gState);
    handlePostDrawActions(&gState);
}
