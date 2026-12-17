#ifndef UI_THEME_H
#define UI_THEME_H

#include "clay.h"

#define UI_DEFAULT_W   520
#define UI_DEFAULT_H   640
#define UI_MIN_W       420
#define UI_MIN_H       460

#define UI_TITLE_H     32
#define UI_SEARCH_H    48
#define UI_TABS_H      38
#define UI_FOOTER_H    62
#define UI_RAIL_W      28
#define UI_ROW_H       54
#define UI_ROW_GAP      4
#define UI_RAIL_PAD     8

#define UI_FONT_LEGEND_10   0u
#define UI_FONT_LABEL_11    1u
#define UI_FONT_META_12     2u
#define UI_FONT_TAB_13      3u
#define UI_FONT_TAB_MED_13  4u
#define UI_FONT_CODE_14     5u
#define UI_FONT_SEARCH_15   6u
#define UI_FONT_TITLE_15    7u
#define UI_FONT_COUNT       8

#define UI_COL_BG_WINDOW           ((Clay_Color){  17,  17,  19, 255 })
#define UI_COL_BORDER_OUTER        ((Clay_Color){  42,  42,  48, 255 })
#define UI_COL_BORDER_BAR          ((Clay_Color){  30,  30,  34, 255 })
#define UI_COL_BORDER_RAIL         ((Clay_Color){  28,  28,  32, 255 })

#define UI_COL_SEARCH_BG           ((Clay_Color){  29,  29,  34, 255 })
#define UI_COL_SEARCH_BORDER       ((Clay_Color){  56,  56,  64, 255 })
#define UI_COL_SEARCH_BORDER_FOCUS ((Clay_Color){  98,  98, 114, 255 })
#define UI_COL_SEARCH_ACCENT       ((Clay_Color){ 144, 144, 164, 255 })
#define UI_COL_SCROLLBAR           ((Clay_Color){  46,  46,  54, 255 })
#define UI_COL_SCROLLBAR_ACTIVE    ((Clay_Color){  74,  74,  84, 255 })

#define UI_COL_ROW_HOVER           ((Clay_Color){  27,  27,  31, 255 })

#define UI_COL_ACTION_BG           ((Clay_Color){  11,  11,  13, 255 })
#define UI_COL_ACTION_BORDER       ((Clay_Color){  27,  27,  32, 255 })
#define UI_COL_ACTION_ICON         ((Clay_Color){ 138, 138, 148, 255 })

#define UI_COL_ACTION_HOVER_BG     ((Clay_Color){  30,  30,  36, 255 })
#define UI_COL_ACTION_HOVER_BORDER ((Clay_Color){  70,  70,  82, 255 })
#define UI_COL_ACTION_HOVER_ICON   ((Clay_Color){ 244, 244, 245, 255 })

#define UI_COL_DELETE_HOVER_BG     ((Clay_Color){  38,  22,  24, 255 })
#define UI_COL_DELETE_HOVER_BORDER ((Clay_Color){  92,  42,  46, 255 })
#define UI_COL_DELETE_HOVER_ICON   ((Clay_Color){ 240, 113, 120, 255 })

#define UI_COL_TOOLTIP_BG          ((Clay_Color){  10,  10,  12, 255 })
#define UI_COL_TOOLTIP_BORDER      ((Clay_Color){  54,  54,  64, 255 })
#define UI_COL_TOOLTIP_TEXT        ((Clay_Color){ 228, 228, 231, 255 })

#define UI_COL_TEXT_PRIMARY        ((Clay_Color){ 244, 244, 245, 255 })
#define UI_COL_TEXT_SECONDARY      ((Clay_Color){ 161, 161, 170, 255 })
#define UI_COL_TEXT_MUTED          ((Clay_Color){ 113, 113, 122, 255 })
#define UI_COL_TEXT_META           ((Clay_Color){  99,  99, 110, 255 })
#define UI_COL_TEXT_COUNT          ((Clay_Color){  82,  82,  91, 255 })
#define UI_COL_RAIL_TEXT           ((Clay_Color){  78,  78,  88, 255 })

#define UI_COL_SLOT_ACTIVE         ((Clay_Color){ 110, 110, 122, 255 })
#define UI_COL_SLOT_REST           ((Clay_Color){  74,  74,  84, 255 })

#define UI_COL_TACK_PIN            ((Clay_Color){ 161, 161, 170,  76 })

#define UI_COL_FOOTER_ICON         ((Clay_Color){ 200, 200, 208, 255 })
#define UI_COL_FOOTER_LABEL        ((Clay_Color){  94,  94, 104, 255 })
#define UI_COL_LEGEND_ICON         ((Clay_Color){ 138, 138, 148, 255 })
#define UI_COL_LEGEND_TEXT         ((Clay_Color){  90,  90, 100, 255 })

#define UI_COL_DOT_ACTIVE          ((Clay_Color){  76, 175, 120, 255 })
#define UI_COL_DOT_PAUSED          ((Clay_Color){ 224,  82,  82, 255 })

#define UI_COL_CLEAR               ((Clay_Color){   0,   0,   0,   0 })

static inline Clay_Color uiLerpColor(Clay_Color a, Clay_Color b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return (Clay_Color){
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t
    };
}

#endif
