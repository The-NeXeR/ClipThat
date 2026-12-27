#include "uiSections.h"
#include "uiTheme.h"
#include <math.h>

void uiBuildSearchBar(UiState* state) {
    float t = state->searchFocusAnim;

    UiCustomElement* searchIcon = uiAllocCustom(state);
    if (searchIcon != NULL) {
        searchIcon->type = UI_CUSTOM_ICON;
        searchIcon->icon = UI_ICON_SEARCH;
        searchIcon->iconSize = 16.0f;
        searchIcon->animT = t;
        searchIcon->color = uiLerpColor((Clay_Color){ 158, 158, 169, 255 }, UI_COL_TEXT_PRIMARY, t);
    }

    UiCustomElement* accentLine = uiAllocCustom(state);
    if (accentLine != NULL) {
        accentLine->type = UI_CUSTOM_SEARCH_ACCENT;
        accentLine->animT = t;
        accentLine->color = UI_COL_SEARCH_ACCENT;
    }

    Clay_Color borderCol = uiLerpColor(UI_COL_SEARCH_BORDER, UI_COL_SEARCH_BORDER_FOCUS, t);
    Clay_Color slashCol = UI_COL_TEXT_MUTED;
    slashCol.a = 255.0f * (1.0f - 0.6f * t);

    CLAY({
        .id = CLAY_ID("SearchBar"),
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(UI_SEARCH_H) },
            .padding = { 14, 14, 0, 0 },
            .childGap = 10,
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = UI_COL_SEARCH_BG,
        .border = { .color = borderCol, .width = { .bottom = 1 } }
    }) {
        CLAY({
            .id = CLAY_ID("SearchIconBox"),
            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(20), .height = CLAY_SIZING_FIXED(20) } },
            .custom = { .customData = searchIcon }
        }) {}

        CLAY({
            .id = CLAY_ID("SearchInputBox"),
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(24) },
                .childGap = 2,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            },
            .clip = { .horizontal = true }
        }) {
            if (state->searchLen > 0) {
                Clay_String qStr = uiPushString(state, state->searchUtf8);
                CLAY_TEXT(qStr, CLAY_TEXT_CONFIG({
                    .fontId = UI_FONT_SEARCH_15,
                    .fontSize = 15,
                    .textColor = UI_COL_TEXT_PRIMARY,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                }));
            }

            if (t > 0.05f) {
                float pulse = 0.25f + 0.75f * (0.5f + 0.5f * cosf(state->caretPhase * 4.5f));
                Clay_Color caretCol = UI_COL_TEXT_PRIMARY;
                caretCol.a = 255.0f * pulse * t;
                CLAY({
                    .id = CLAY_ID("SearchCaret"),
                    .layout = { .sizing = { .width = CLAY_SIZING_FIXED(1), .height = CLAY_SIZING_FIXED(16) } },
                    .backgroundColor = caretCol
                }) {}
            }

            if (state->searchLen == 0) {
                float phAlpha = (1.0f - t);
                if (phAlpha > 0.02f) {
                    float slideX = roundf(t * 8.0f);
                    if (slideX > 0.5f) {
                        CLAY({
                            .id = CLAY_ID("SearchPhSlide"),
                            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(slideX), .height = CLAY_SIZING_FIXED(1) } }
                        }) {}
                    }
                    Clay_Color phCol = UI_COL_TEXT_SECONDARY;
                    phCol.a = 255.0f * phAlpha;
                    CLAY_TEXT(CLAY_STRING("Looking for something?"), CLAY_TEXT_CONFIG({
                        .fontId = UI_FONT_SEARCH_15,
                        .fontSize = 15,
                        .textColor = phCol,
                        .wrapMode = CLAY_TEXT_WRAP_NONE
                    }));
                }
            }
        }

        CLAY({
            .id = CLAY_ID("SearchSlashKey"),
            .layout = {
                .padding = { 5, 5, 2, 2 },
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY_TEXT(CLAY_STRING("/"), CLAY_TEXT_CONFIG({
                .fontId = UI_FONT_META_12,
                .fontSize = 12,
                .textColor = slashCol,
                .wrapMode = CLAY_TEXT_WRAP_NONE
            }));
        }

        if (accentLine != NULL && t > 0.01f) {
            CLAY({
                .id = CLAY_ID("SearchFocusAccent"),
                .floating = {
                    .attachTo = CLAY_ATTACH_TO_PARENT,
                    .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_BOTTOM, .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM },
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH
                },
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED((float)state->windowW - 2.0f), .height = CLAY_SIZING_FIXED(2) } },
                .custom = { .customData = accentLine }
            }) {}
        }
    }
}
