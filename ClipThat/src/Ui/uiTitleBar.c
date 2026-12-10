#include "uiSections.h"
#include "uiTheme.h"
#include "uiPlatform.h"

void uiBuildTitleBar(UiState* state) {
    char countBuf[32];
    uiPlatformFormatWithCommas(state->totalEntryCount, countBuf, sizeof(countBuf));
    Clay_String countStr = uiPushString(state, countBuf);

    CLAY({
        .id = CLAY_ID("TitleBar"),
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(UI_TITLE_H) },
            .padding = { 14, 12, 0, 0 },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = UI_COL_BG_WINDOW,
        .border = { .color = UI_COL_BORDER_BAR, .width = { .bottom = 1 } }
    }) {
        CLAY_TEXT(CLAY_STRING("CLIPTHAT"), CLAY_TEXT_CONFIG({
            .fontId = UI_FONT_LABEL_11,
            .fontSize = 11,
            .letterSpacing = 2,
            .textColor = UI_COL_TEXT_MUTED,
            .wrapMode = CLAY_TEXT_WRAP_NONE
        }));

        CLAY({ .layout = { .sizing = { .width = CLAY_SIZING_GROW(0) } } }) {}

        CLAY_TEXT(countStr, CLAY_TEXT_CONFIG({
            .fontId = UI_FONT_META_12,
            .fontSize = 12,
            .textColor = UI_COL_TEXT_COUNT,
            .wrapMode = CLAY_TEXT_WRAP_NONE
        }));
    }
}
