#include "uiSections.h"
#include "uiTheme.h"
#include "uiPlatform.h"
#include "settings.h"
#include "raylib.h"
#include <math.h>
#include <string.h>

static bool matchShortcutBinding(ShortcutBinding b, unsigned int activeMods, bool searchHasText, bool searchFocused) {
    if (b.vk == 0) { return false; }
    if (activeMods != b.modifiers) { return false; }
    if (!uiPlatformIsVkJustPressed(b.vk)) { return false; }

    if (b.modifiers == 0 && searchFocused && searchHasText) {
        if (b.vk == 0x08 || b.vk == 0x2E) {
            return false;
        }
    }
    return true;
}

static void scrollSelectedIntoView(UiState* state) {
    if (state->selectedIndex < 0 || state->itemCount <= 0) { return; }

    int firstRecent = 0;
    while (firstRecent < state->itemCount && state->items[firstRecent].pinned) {
        firstRecent++;
    }
    int pinnedRows = firstRecent;
    float stride = (float)(UI_ROW_H + UI_ROW_GAP);
    float rowTop = 0.0f;

    if (state->selectedIndex < pinnedRows) {
        rowTop = (float)UI_RAIL_PAD + (float)state->selectedIndex * stride;
    }
    else {
        float pinnedH = (pinnedRows > 0) ? (2.0f * (float)UI_RAIL_PAD + (float)pinnedRows * stride - (float)UI_ROW_GAP) : 0.0f;
        float divH = (pinnedRows > 0) ? 1.0f : 0.0f;
        int recentIdx = state->selectedIndex - pinnedRows;
        rowTop = pinnedH + divH + (float)UI_RAIL_PAD + (float)recentIdx * stride;
    }
    float rowBot = rowTop + (float)UI_ROW_H;

    if (rowTop < state->targetScrollY + 6.0f) {
        state->targetScrollY = fmaxf(0.0f, rowTop - (float)UI_RAIL_PAD);
    }
    else if (rowBot > state->targetScrollY + state->listViewportH - 6.0f) {
        state->targetScrollY = rowBot + (float)UI_RAIL_PAD - state->listViewportH;
    }
    if (state->targetScrollY > state->maxScrollY) { state->targetScrollY = state->maxScrollY; }
    if (state->targetScrollY < 0.0f) { state->targetScrollY = 0.0f; }
}

static void handleWindowDragAndResize(UiState* state, Vector2 m) {
    bool nearRight = (m.x >= (float)(state->windowW - 5)) && (m.x <= (float)state->windowW);
    bool nearBottom = (m.y >= (float)(state->windowH - 5)) && (m.y <= (float)state->windowH);

    if (!state->resizingWindow && !state->draggingWindow && !state->draggingScrollbar) {
        if (nearRight && nearBottom) { SetMouseCursor(MOUSE_CURSOR_RESIZE_NWSE); }
        else if (nearRight)          { SetMouseCursor(MOUSE_CURSOR_RESIZE_EW); }
        else if (nearBottom)         { SetMouseCursor(MOUSE_CURSOR_RESIZE_NS); }
        else                         { SetMouseCursor(MOUSE_CURSOR_DEFAULT); }

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (nearRight || nearBottom) {
                state->resizingWindow = true;
                state->resizeEdges = (nearRight ? 1 : 0) | (nearBottom ? 2 : 0);
                uiPlatformGetCursorScreenPos(&state->dragStartCursorX, &state->dragStartCursorY);
                uiPlatformGetWindowRect(state->rlHwnd, &state->dragStartWinX, &state->dragStartWinY,
                                        &state->dragStartWinW, &state->dragStartWinH);
            }
            else if (!state->qrModalOpen && m.y >= 0.0f && m.y <= (float)UI_TITLE_H) {
                state->draggingWindow = true;
                uiPlatformGetCursorScreenPos(&state->dragStartCursorX, &state->dragStartCursorY);
                uiPlatformGetWindowRect(state->rlHwnd, &state->dragStartWinX, &state->dragStartWinY,
                                        &state->dragStartWinW, &state->dragStartWinH);
            }
        }
    }
    else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (state->draggingScrollbar) { return; }
        int curX = 0, curY = 0;
        uiPlatformGetCursorScreenPos(&curX, &curY);
        int dx = curX - state->dragStartCursorX;
        int dy = curY - state->dragStartCursorY;

        if (state->draggingWindow) {
            uiPlatformMoveResizeWindow(state->rlHwnd,
                state->dragStartWinX + dx,
                state->dragStartWinY + dy,
                state->dragStartWinW,
                state->dragStartWinH);
        }
        else if (state->resizingWindow) {
            int newW = state->dragStartWinW + ((state->resizeEdges & 1) ? dx : 0);
            int newH = state->dragStartWinH + ((state->resizeEdges & 2) ? dy : 0);
            if (newW < UI_MIN_W) newW = UI_MIN_W;
            if (newH < UI_MIN_H) newH = UI_MIN_H;
            SetWindowSize(newW, newH);
            state->windowW = newW;
            state->windowH = newH;
        }
    }
    else {
        state->draggingWindow = false;
        state->resizingWindow = false;
        state->resizeEdges = 0;
    }
}

void uiInputAnimate(UiState* state, float dt) {
    if (state == NULL) { return; }
    if (dt <= 0.0f || dt > 0.1f) { dt = 1.0f / 60.0f; }

    float searchTarget = state->searchFocused ? 1.0f : 0.0f;
    float sAlpha = 1.0f - expf(-16.0f * dt);
    state->searchFocusAnim += (searchTarget - state->searchFocusAnim) * sAlpha;
    if (fabsf(searchTarget - state->searchFocusAnim) < 0.005f) {
        state->searchFocusAnim = searchTarget;
    }
    state->caretPhase += dt;

    float aAlpha = 1.0f - expf(-18.0f * dt);
    for (int b = 0; b < 3; b++) {
        float target = (state->hoveredActionBtn == b) ? 1.0f : 0.0f;
        state->actionHoverAnim[b] += (target - state->actionHoverAnim[b]) * aAlpha;
        if (fabsf(target - state->actionHoverAnim[b]) < 0.005f) {
            state->actionHoverAnim[b] = target;
        }
    }

    float qrTarget = state->qrModalOpen ? 1.0f : 0.0f;
    state->qrModalAnim += (qrTarget - state->qrModalAnim) * (1.0f - expf(-18.0f * dt));
    if (fabsf(qrTarget - state->qrModalAnim) < 0.005f) {
        state->qrModalAnim = qrTarget;
    }

    float tTarget = (state->hoveredActionBtn >= 0 && state->tooltipText[0] != '\0') ? 1.0f : 0.0f;
    float tAlpha = 1.0f - expf(-14.0f * dt);
    state->tooltipAnim += (tTarget - state->tooltipAnim) * tAlpha;
    if (fabsf(tTarget - state->tooltipAnim) < 0.005f) {
        state->tooltipAnim = tTarget;
    }

    if (state->deleteActive) {
        state->deleteAnim += dt * 6.25f;
        if (state->deleteAnim >= 1.0f) {
            state->deleteAnim = 1.0f;
            uiAppCommitPendingDelete(state);
        }
    }

    if (state->deleteToastTimer > 0.0f) {
        state->deleteToastTimer -= dt;
        if (state->deleteToastTimer < 0.0f) { state->deleteToastTimer = 0.0f; }
    }
    float toastTarget = (state->deleteToastTimer > 0.15f) ? 1.0f : 0.0f;
    state->deleteToastAnim += (toastTarget - state->deleteToastAnim) * (1.0f - expf(-15.0f * dt));
    if (fabsf(toastTarget - state->deleteToastAnim) < 0.005f) {
        state->deleteToastAnim = toastTarget;
    }

    float scAlpha = 1.0f - expf(-16.0f * dt);
    if (fabsf(state->targetScrollY - state->scrollY) < 0.35f) {
        state->scrollY = state->targetScrollY;
    }
    else {
        state->scrollY += (state->targetScrollY - state->scrollY) * scAlpha;
    }
}

static void handleScrollbarAndWheel(UiState* state, Vector2 m) {
    float listTop = (float)(1 + UI_TITLE_H + UI_SEARCH_H + UI_TABS_H);
    float listBot = listTop + state->listViewportH;

    if (state->maxScrollY > 1.0f && state->totalContentH > state->listViewportH) {
        if (!state->draggingScrollbar && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            m.x >= (float)(state->windowW - 15) && m.x < (float)(state->windowW - 5) &&
            m.y >= listTop && m.y <= listBot) {
            state->draggingScrollbar = true;
            state->searchFocused = false;
        }
        if (state->draggingScrollbar) {
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                float trackH = fmaxf(12.0f, state->listViewportH - 8.0f);
                float thumbH = fmaxf(28.0f, trackH * (state->listViewportH / state->totalContentH));
                if (thumbH > trackH) thumbH = trackH;
                float usable = fmaxf(1.0f, trackH - thumbH);
                float ratio = (m.y - (listTop + 4.0f + thumbH * 0.5f)) / usable;
                if (ratio < 0.0f) ratio = 0.0f;
                if (ratio > 1.0f) ratio = 1.0f;
                state->targetScrollY = ratio * state->maxScrollY;
                state->scrollY = state->targetScrollY;
            }
            else {
                state->draggingScrollbar = false;
            }
        }
    }
    else {
        state->draggingScrollbar = false;
    }

    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f && state->maxScrollY > 0.0f) {
        state->targetScrollY -= wheel * 84.0f;
        if (state->targetScrollY < 0.0f) state->targetScrollY = 0.0f;
        if (state->targetScrollY > state->maxScrollY) state->targetScrollY = state->maxScrollY;
    }
}

bool uiInputHasFastAnimations(const UiState* state) {
    if (state == NULL) { return false; }
    float searchTarget = state->searchFocused ? 1.0f : 0.0f;
    if (fabsf(searchTarget - state->searchFocusAnim) > 0.005f) { return true; }
    for (int b = 0; b < 3; b++) {
        float target = (state->hoveredActionBtn == b) ? 1.0f : 0.0f;
        if (fabsf(target - state->actionHoverAnim[b]) > 0.005f) { return true; }
    }
    if (fabsf((state->qrModalOpen ? 1.0f : 0.0f) - state->qrModalAnim) > 0.005f) { return true; }
    float tTarget = (state->hoveredActionBtn >= 0 && state->tooltipText[0] != '\0') ? 1.0f : 0.0f;
    if (fabsf(tTarget - state->tooltipAnim) > 0.005f) { return true; }
    if (state->deleteActive) { return true; }
    if (state->deleteToastTimer > 0.0f || state->deleteToastAnim > 0.005f) { return true; }
    if (fabsf(state->targetScrollY - state->scrollY) > 0.35f) { return true; }
    return false;
}

bool uiInputUpdate(UiState* state, float dt) {
    if (state == NULL) { return false; }

    state->suppressClicksThisFrame = false;
    uiPlatformPollKeyboard();

    Vector2 m = GetMousePosition();
    state->mouseMovedThisFrame = (fabsf(m.x - state->lastMouseX) > 0.5f || fabsf(m.y - state->lastMouseY) > 0.5f);
    state->lastMouseX = m.x;
    state->lastMouseY = m.y;

    bool inputActive = state->mouseMovedThisFrame ||
                       IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                       IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
                       IsMouseButtonReleased(MOUSE_BUTTON_LEFT) ||
                       IsMouseButtonReleased(MOUSE_BUTTON_RIGHT) ||
                       uiPlatformAnyKeyJustPressed();

    bool wasDragging = state->draggingWindow || state->resizingWindow || state->draggingScrollbar;
    handleWindowDragAndResize(state, m);
    if (!state->qrModalOpen) {
        handleScrollbarAndWheel(state, m);
    }
    if (wasDragging || state->draggingWindow || state->resizingWindow || state->draggingScrollbar) {
        inputActive = true;
    }
    if (!state->qrModalOpen && GetMouseWheelMove() != 0.0f) {
        inputActive = true;
    }
    uiInputAnimate(state, dt);

    unsigned int mods = uiPlatformGetModifiers();
    if (state->qrModalOpen) {
        if (IsKeyPressed(KEY_ESCAPE) || (mods == CLIP_MOD_CONTROL && uiPlatformIsVkJustPressed('Q'))) {
            state->qrModalOpen = false;
            state->qrCloseHovered = false;
            return true;
        }
        if (!state->resizingWindow && !state->draggingWindow) {
            if (uiQrModalHandleInput(state, m.x, m.y)) {
                inputActive = true;
            }
        }
        while (GetCharPressed() > 0) {}
        return inputActive;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !state->resizingWindow) {
        bool inSearchBar = (m.y >= (float)UI_TITLE_H && m.y <= (float)(UI_TITLE_H + UI_SEARCH_H) &&
                            m.x >= 0.0f && m.x <= (float)state->windowW);
        if (inSearchBar && !state->searchFocused) {
            state->caretPhase = 0.0f;
        }
        state->searchFocused = inSearchBar;
        inputActive = true;
    }

    bool searchChanged = false;

    if ((mods & (CLIP_MOD_CONTROL | CLIP_MOD_ALT | CLIP_MOD_WIN)) == 0) {
        int cp = GetCharPressed();
        while (cp > 0) {
            inputActive = true;
            if (!state->searchFocused && cp == '/') {
                state->searchFocused = true;
                state->caretPhase = 0.0f;
                cp = GetCharPressed();
                continue;
            }
            if (state->searchFocused && cp >= 32) {
                int byteLen = 0;
                const char* utf8 = CodepointToUTF8(cp, &byteLen);
                if (utf8 != NULL && byteLen > 0 && state->searchLen + (size_t)byteLen < sizeof(state->searchUtf8) - 1) {
                    memcpy(state->searchUtf8 + state->searchLen, utf8, (size_t)byteLen);
                    state->searchLen += (size_t)byteLen;
                    state->searchUtf8[state->searchLen] = '\0';
                    state->caretPhase = 0.0f;
                    searchChanged = true;
                }
            }
            cp = GetCharPressed();
        }
    }

    const Settings* cfg = settingsGet();
    bool searchHasText = (state->searchLen > 0);
    bool deleteWantsBackspace = (cfg->shortcutDelete.vk == 0x08 && mods == cfg->shortcutDelete.modifiers && !searchHasText);

    if (state->searchFocused && searchHasText && !deleteWantsBackspace &&
        (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) {
        if ((mods & CLIP_MOD_CONTROL) != 0) {
            state->searchLen = 0;
            state->searchUtf8[0] = '\0';
        }
        else {
            while (state->searchLen > 0) {
                state->searchLen--;
                unsigned char b = (unsigned char)state->searchUtf8[state->searchLen];
                if ((b & 0xC0) != 0x80) { break; }
            }
            state->searchUtf8[state->searchLen] = '\0';
        }
        state->caretPhase = 0.0f;
        searchChanged = true;
        inputActive = true;
    }

    if (searchChanged) {
        uiAppCommitPendingDelete(state);
        state->selectedIndex = 0;
        state->scrollY = 0.0f;
        state->targetScrollY = 0.0f;
        uiRebuildItems(state);
        inputActive = true;
    }

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) {
        if (state->itemCount > 0) {
            state->selectedIndex = (state->selectedIndex + 1) % state->itemCount;
            scrollSelectedIntoView(state);
        }
        inputActive = true;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) {
        if (state->itemCount > 0) {
            state->selectedIndex = (state->selectedIndex - 1 + state->itemCount) % state->itemCount;
            scrollSelectedIntoView(state);
        }
        inputActive = true;
    }
    if (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressedRepeat(KEY_PAGE_DOWN)) {
        if (state->itemCount > 0) {
            int step = (int)(state->listViewportH / (float)(UI_ROW_H + UI_ROW_GAP));
            if (step < 1) step = 1;
            state->selectedIndex += step;
            if (state->selectedIndex >= state->itemCount) state->selectedIndex = state->itemCount - 1;
            scrollSelectedIntoView(state);
        }
        inputActive = true;
    }
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressedRepeat(KEY_PAGE_UP)) {
        if (state->itemCount > 0) {
            int step = (int)(state->listViewportH / (float)(UI_ROW_H + UI_ROW_GAP));
            if (step < 1) step = 1;
            state->selectedIndex -= step;
            if (state->selectedIndex < 0) state->selectedIndex = 0;
            scrollSelectedIntoView(state);
        }
        inputActive = true;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (state->searchLen > 0) {
            state->searchLen = 0;
            state->searchUtf8[0] = '\0';
            state->scrollY = 0.0f;
            state->targetScrollY = 0.0f;
            uiRebuildItems(state);
        }
        else {
            state->pendingAction = UI_ACT_HIDE;
        }
        return true;
    }

    if (state->selectedIndex >= 0 && state->selectedIndex < state->itemCount) {
        struct {
            ShortcutBinding b;
            UiActionRequest act;
        } bindings[4] = {
            { cfg->shortcutPlainPaste, UI_ACT_PLAIN_PASTE },
            { cfg->shortcutPin,        UI_ACT_TOGGLE_PIN },
            { cfg->shortcutDelete,     UI_ACT_DELETE },
            { cfg->shortcutPaste,      UI_ACT_PASTE }
        };

        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < 4; i++) {
                bool hasMods = (bindings[i].b.modifiers != 0);
                if ((pass == 0) != hasMods) { continue; }
                if (matchShortcutBinding(bindings[i].b, mods, searchHasText, state->searchFocused)) {
                    state->pendingAction = bindings[i].act;
                    state->pendingActionIndex = state->selectedIndex;
                    return true;
                }
            }
        }
    }

    if (mods == CLIP_MOD_CONTROL && uiPlatformIsVkJustPressed('Q')) {
        if (state->selectedIndex >= 0 && state->selectedIndex < state->itemCount) {
            state->pendingAction = UI_ACT_SHOW_QR;
            state->pendingActionIndex = state->selectedIndex;
            return true;
        }
    }

    if (mods == CLIP_MOD_ALT) {
        for (int s = 0; s < 9 && s < state->itemCount; s++) {
            if (uiPlatformIsVkJustPressed((unsigned int)('1' + s))) {
                state->pendingAction = UI_ACT_PASTE;
                state->pendingActionIndex = s;
                return true;
            }
        }
    }

    return inputActive;
}
