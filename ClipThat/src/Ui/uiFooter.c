#include "uiSections.h"
#include "uiTheme.h"
#include "settings.h"

static void appendModIcon(UiState* state, UiIconType icon, uint32_t idSalt) {
    UiCustomElement* ce = uiAllocCustom(state);
    if (ce != NULL) {
        ce->type = UI_CUSTOM_ICON;
        ce->icon = icon;
        ce->iconSize = 13.0f;
        ce->color = UI_COL_FOOTER_ICON;
    }
    CLAY({
        .id = CLAY_IDI("ScModIcon", idSalt),
        .layout = { .sizing = { .width = CLAY_SIZING_FIXED(13), .height = CLAY_SIZING_FIXED(14) } },
        .custom = { .customData = ce }
    }) {}
}

static void renderDynamicShortcut(UiState* state, int slotIdx, const char* actionLabel, ShortcutBinding binding) {
    bool hasMods = (binding.modifiers != 0);
    uint32_t base = (uint32_t)(slotIdx * 16);

    CLAY({
        .id = CLAY_IDI("FooterShortcut", (uint32_t)slotIdx),
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .childGap = 4,
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
        }
    }) {
        CLAY({
            .id = CLAY_IDI("FooterGlyphs", (uint32_t)slotIdx),
            .layout = {
                .sizing = { .height = CLAY_SIZING_FIXED(16) },
                .childGap = 3,
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            if ((binding.modifiers & CLIP_MOD_CONTROL) != 0) { appendModIcon(state, UI_ICON_KEY_CTRL, base + 1); }
            if ((binding.modifiers & CLIP_MOD_ALT) != 0)     { appendModIcon(state, UI_ICON_KEY_ALT, base + 2); }
            if ((binding.modifiers & CLIP_MOD_SHIFT) != 0)   { appendModIcon(state, UI_ICON_KEY_SHIFT, base + 3); }
            if ((binding.modifiers & CLIP_MOD_WIN) != 0)     { appendModIcon(state, UI_ICON_KEY_WIN, base + 4); }

            if (binding.vk == 0x0D) {
                float sz = hasMods ? 14.0f : 15.0f;
                UiCustomElement* ce = uiAllocCustom(state);
                if (ce != NULL) {
                    ce->type = UI_CUSTOM_ICON;
                    ce->icon = UI_ICON_KEY_ENTER;
                    ce->iconSize = sz;
                    ce->color = UI_COL_FOOTER_ICON;
                }
                CLAY({
                    .id = CLAY_IDI("ScKeyEnter", (uint32_t)slotIdx),
                    .layout = { .sizing = { .width = CLAY_SIZING_FIXED(sz), .height = CLAY_SIZING_FIXED(sz) } },
                    .custom = { .customData = ce }
                }) {}
            }
            else if (binding.vk == 0x2E || binding.vk == 0x08) {
                UiCustomElement* ce = uiAllocCustom(state);
                if (ce != NULL) {
                    ce->type = UI_CUSTOM_ICON;
                    ce->icon = UI_ICON_KEY_DELETE;
                    ce->iconSize = 15.0f;
                    ce->color = UI_COL_FOOTER_ICON;
                }
                CLAY({
                    .id = CLAY_IDI("ScKeyDel", (uint32_t)slotIdx),
                    .layout = { .sizing = { .width = CLAY_SIZING_FIXED(16), .height = CLAY_SIZING_FIXED(15) } },
                    .custom = { .customData = ce }
                }) {}
            }
            else {
                char keyBuf[16];
                settingsFormatKeyLabel(binding.vk, keyBuf, sizeof(keyBuf));
                CLAY_TEXT(uiPushString(state, keyBuf), CLAY_TEXT_CONFIG({
                    .fontId = UI_FONT_TAB_MED_13,
                    .fontSize = 13,
                    .textColor = UI_COL_FOOTER_ICON,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                }));
            }
        }

        CLAY_TEXT(uiPushString(state, actionLabel), CLAY_TEXT_CONFIG({
            .fontId = UI_FONT_LABEL_11,
            .fontSize = 11,
            .letterSpacing = 1,
            .textColor = UI_COL_FOOTER_LABEL,
            .wrapMode = CLAY_TEXT_WRAP_NONE
        }));
    }
}

static void renderFooterDivider(int idx) {
    CLAY({
        .id = CLAY_IDI("FooterDiv", (uint32_t)idx),
        .layout = { .sizing = { .width = CLAY_SIZING_FIXED(1), .height = CLAY_SIZING_FIXED(18) } },
        .backgroundColor = UI_COL_BORDER_BAR
    }) {}
}

static void renderLegendRow(UiState* state, int idx, UiIconType icon, const char* label) {
    UiCustomElement* ce = uiAllocCustom(state);
    if (ce != NULL) {
        ce->type = UI_CUSTOM_ICON;
        ce->icon = icon;
        ce->iconSize = 9.5f;
        ce->color = UI_COL_LEGEND_ICON;
    }

    CLAY({
        .id = CLAY_IDI("LegendRow", (uint32_t)idx),
        .layout = { .childGap = 5, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } }
    }) {
        CLAY({
            .id = CLAY_IDI("LegendIcon", (uint32_t)idx),
            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(11), .height = CLAY_SIZING_FIXED(11) } },
            .custom = { .customData = ce }
        }) {}
        CLAY_TEXT(uiPushString(state, label), CLAY_TEXT_CONFIG({
            .fontId = UI_FONT_LEGEND_10,
            .fontSize = 10,
            .lineHeight = 11,
            .textColor = UI_COL_LEGEND_TEXT,
            .wrapMode = CLAY_TEXT_WRAP_NONE
        }));
    }
}

void uiBuildFooter(UiState* state) {
    const Settings* cfg = settingsGet();

    UiCustomElement* dotCe = uiAllocCustom(state);
    if (dotCe != NULL) {
        dotCe->type = UI_CUSTOM_CAPTURE_DOT;
        dotCe->color = state->capturePaused ? UI_COL_DOT_PAUSED : UI_COL_DOT_ACTIVE;
    }

    CLAY({
        .id = CLAY_ID("Footer"),
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(UI_FOOTER_H) },
            .padding = { 14, 14, 0, 0 },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = UI_COL_BG_WINDOW,
        .border = { .color = UI_COL_BORDER_BAR, .width = { .top = 1 } }
    }) {
        CLAY({
            .id = CLAY_ID("FooterLeftWing"),
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
                .childGap = 2,
                .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            if (state->windowW >= 440) {
                renderLegendRow(state, 0, UI_ICON_KEY_CTRL,  "Ctrl");
                renderLegendRow(state, 1, UI_ICON_KEY_ALT,   "Alt");
                renderLegendRow(state, 2, UI_ICON_KEY_SHIFT, "Shift");
                renderLegendRow(state, 3, UI_ICON_KEY_ENTER, "Enter");
            }
        }

        CLAY({
            .id = CLAY_ID("FooterShortcuts"),
            .layout = {
                .sizing = { .width = CLAY_SIZING_FIT(0) },
                .childGap = 16,
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            renderDynamicShortcut(state, 0, "PASTE",  cfg->shortcutPaste);
            renderFooterDivider(0);
            renderDynamicShortcut(state, 1, "PLAIN",  cfg->shortcutPlainPaste);
            renderFooterDivider(1);
            renderDynamicShortcut(state, 2, "PIN",    cfg->shortcutPin);
            renderFooterDivider(2);
            renderDynamicShortcut(state, 3, "REMOVE", cfg->shortcutDelete);
        }

        CLAY({
            .id = CLAY_ID("FooterRightWing"),
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
                .childAlignment = { .x = CLAY_ALIGN_X_RIGHT, .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY({
                .id = CLAY_ID("CaptureDot"),
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(10), .height = CLAY_SIZING_FIXED(10) } },
                .custom = { .customData = dotCe }
            }) {}
        }
    }
}
