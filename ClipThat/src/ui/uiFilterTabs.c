#include "uiSections.h"
#include "uiTheme.h"
#include "raylib.h"
#include <stdio.h>

static void renderTab(UiState* state, UiFilterTab tab, const char* label) {
    Clay_ElementId tabId = CLAY_IDI("FilterTab", (uint32_t)tab);
    bool hovered = !state->qrModalOpen && !state->suppressClicksThisFrame && Clay_PointerOver(tabId);
    bool active = (state->activeTab == tab);
    Clay_String lblStr = uiPushString(state, label);

    if (!state->qrModalOpen && !state->suppressClicksThisFrame && hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        state->pendingTabClick = (int)tab;
    }

    CLAY({
        .id = tabId,
        .layout = {
            .sizing = { .height = CLAY_SIZING_GROW(0) },
            .padding = { 2, 2, 8, 8 },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .border = active
            ? (Clay_BorderElementConfig){ .color = UI_COL_TEXT_PRIMARY, .width = { .bottom = 2 } }
            : (Clay_BorderElementConfig){ 0 }
    }) {
        CLAY_TEXT(lblStr, CLAY_TEXT_CONFIG({
            .fontId = active ? UI_FONT_TAB_MED_13 : UI_FONT_TAB_13,
            .fontSize = 13,
            .textColor = (active || hovered) ? UI_COL_TEXT_PRIMARY : UI_COL_TEXT_MUTED,
            .wrapMode = CLAY_TEXT_WRAP_NONE
        }));
    }
}

void uiBuildFilterTabs(UiState* state) {
    char pinnedLbl[32];
    _snprintf_s(pinnedLbl, sizeof(pinnedLbl), _TRUNCATE, "Pinned \xC2\xB7 %d", state->pinnedCount);

    CLAY({
        .id = CLAY_ID("FilterTabs"),
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(UI_TABS_H) },
            .padding = { 14, 14, 0, 0 },
            .childGap = 18,
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = UI_COL_BG_WINDOW,
        .border = { .color = UI_COL_BORDER_BAR, .width = { .bottom = 1 } }
    }) {
        renderTab(state, UI_TAB_ALL, "All");
        renderTab(state, UI_TAB_PINNED, pinnedLbl);
        renderTab(state, UI_TAB_TEXT, "Text");
        renderTab(state, UI_TAB_IMAGES, "Images");
        renderTab(state, UI_TAB_FILES, "Files");
    }
}
