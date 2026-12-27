#include "uiSections.h"
#include "uiTheme.h"
#include "uiPlatform.h"
#include "uiRenderer.h"
#include "settings.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool matchesFilterTab(const UiDisplayItem* item, UiFilterTab tab) {
    switch (tab) {
    case UI_TAB_ALL:    return true;
    case UI_TAB_PINNED: return item->pinned;
    case UI_TAB_TEXT:   return !item->isImage && !item->isFile;
    case UI_TAB_IMAGES: return item->isImage;
    case UI_TAB_FILES:  return item->isFile;
    }
    return true;
}

static bool appendItem(UiState* state, const UiDisplayItem* item) {
    if (state->itemCount >= state->itemCapacity) {
        int newCap = state->itemCapacity == 0 ? 128 : state->itemCapacity * 2;
        UiDisplayItem* grown = realloc(state->items, (size_t)newCap * sizeof(UiDisplayItem));
        if (grown == NULL) { return false; }
        state->items = grown;
        state->itemCapacity = newCap;
    }
    state->items[state->itemCount++] = *item;
    return true;
}

void uiRebuildItems(UiState* state) {
    if (state == NULL) { return; }
    state->itemCount = 0;
    state->pinnedCount = 0;
    state->recentCount = 0;
    state->capturePaused = uiPlatformIsClipboardPaused();

    const struct ClipboardEntry* srcHead =
        (!state->smokeTestMode && state->allDbEntries != NULL) ? state->allDbEntries : state->ramHead;

    wchar_t wQuery[SEARCH_QUERY_MAX];
    wQuery[0] = L'\0';
    if (state->searchUtf8[0] != '\0') {
        uiPlatformUtf8ToWideQuery(state->searchUtf8, wQuery, SEARCH_QUERY_MAX);
    }

    int totalPinnedAll = 0;
    int totalAll = 0;
    const struct ClipboardEntry* cur = srcHead;
    while (cur != NULL) {
        totalAll++;
        bool matchesQuery = (wQuery[0] == L'\0') || uiPlatformEntryMatchesWide(cur, wQuery);
        if (matchesQuery) {
            UiDisplayItem item;
            uiPlatformFillDisplayItem(cur, &item);
            if (item.pinned) { totalPinnedAll++; }
            if (matchesFilterTab(&item, state->activeTab)) {
                appendItem(state, &item);
            }
        }
        else if (state->activeTab == UI_TAB_ALL) {

        }
        cur = uiPlatformNextEntry(cur);
    }

    for (int i = 0; i < state->itemCount; i++) {
        state->items[i].slotNumber = (i < 9) ? (i + 1) : 0;
        if (state->items[i].pinned) { state->pinnedCount++; }
        else { state->recentCount++; }
    }

    if (state->searchUtf8[0] == '\0' && state->activeTab == UI_TAB_ALL) {
        state->pinnedCount = totalPinnedAll;
    }

    if (state->itemCount == 0) {
        state->selectedIndex = -1;
    }
    else if (state->selectedIndex < 0) {
        state->selectedIndex = 0;
    }
    else if (state->selectedIndex >= state->itemCount) {
        state->selectedIndex = state->itemCount - 1;
    }

    if (!state->smokeTestMode) {
        int dbTotal = uiPlatformGetTotalCount();
        state->totalEntryCount = (dbTotal >= 0) ? dbTotal : totalAll;
    }
    else {
        state->totalEntryCount = state->itemCount;
    }
}

static bool renderActionBox(UiState* state, int rowIdx, int btnSlot, UiIconType icon, UiActionRequest act, bool enabled, const char* tooltip) {
    Clay_ElementId actId = CLAY_IDI("RowAction", (uint32_t)(rowIdx * 8 + btnSlot));
    bool overBtn = !state->qrModalOpen && !state->suppressClicksThisFrame && Clay_PointerOver(actId);
    bool clicked = false;

    if (overBtn) {
        state->hoveredActionBtn = btnSlot;
        state->hoveredActionRow = rowIdx;
        _snprintf_s(state->tooltipText, sizeof(state->tooltipText), _TRUNCATE, "%s", tooltip);
        Clay_ElementData data = Clay_GetElementData(actId);
        if (data.found) {
            state->tooltipAnchorX = data.boundingBox.x;
            state->tooltipAnchorY = data.boundingBox.y;
            state->tooltipAnchorW = data.boundingBox.width;
            state->tooltipAnchorH = data.boundingBox.height;
        }
    }

    float t = (state->hoveredActionRow == rowIdx && state->hoveredActionBtn == btnSlot)
        ? state->actionHoverAnim[btnSlot]
        : 0.0f;

    Clay_Color hoverBg = (act == UI_ACT_DELETE) ? UI_COL_DELETE_HOVER_BG : UI_COL_ACTION_HOVER_BG;
    Clay_Color hoverBrd = (act == UI_ACT_DELETE) ? UI_COL_DELETE_HOVER_BORDER : UI_COL_ACTION_HOVER_BORDER;
    Clay_Color hoverIco = (act == UI_ACT_DELETE) ? UI_COL_DELETE_HOVER_ICON : UI_COL_ACTION_HOVER_ICON;

    Clay_Color bg = enabled ? uiLerpColor(UI_COL_ACTION_BG, hoverBg, t) : UI_COL_ACTION_BG;
    Clay_Color brd = enabled ? uiLerpColor(UI_COL_ACTION_BORDER, hoverBrd, t) : UI_COL_ACTION_BORDER;
    Clay_Color baseIco = enabled ? UI_COL_ACTION_ICON : (Clay_Color){ 68, 68, 76, 255 };
    Clay_Color icoCol = enabled ? uiLerpColor(baseIco, hoverIco, t) : baseIco;

    UiCustomElement* ce = uiAllocCustom(state);
    if (ce != NULL) {
        ce->type = UI_CUSTOM_ICON;
        ce->icon = icon;
        ce->iconSize = enabled ? (13.0f + 1.5f * t) : 13.0f;
        ce->color = icoCol;
    }

    if (enabled && overBtn && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        state->pendingAction = act;
        state->pendingActionIndex = rowIdx;
        clicked = true;
    }
    else if (!enabled && overBtn && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        clicked = true;
    }

    CLAY({
        .id = actId,
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIXED(26), .height = CLAY_SIZING_FIXED(26) },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = bg,
        .border = { .color = brd, .width = { 1, 1, 1, 1, 0 } },
        .custom = { .customData = ce }
    }) {}

    return clicked;
}

static void renderEntryRow(UiState* state, int idx) {
    const UiDisplayItem* item = &state->items[idx];
    Clay_ElementId rowId = CLAY_IDI("EntryRow", (uint32_t)idx);

    bool isDeleting = (state->deleteActive && state->deletingIndex == idx);
    float delEase = isDeleting ? (1.0f - powf(1.0f - state->deleteAnim, 3.0f)) : 0.0f;
    float fade = 1.0f - delEase;
    float rowH = isDeleting ? fmaxf(1.0f, (float)UI_ROW_H - roundf((float)UI_ROW_H * delEase)) : (float)UI_ROW_H;

    bool overRow = false;
    if (!isDeleting && !state->qrModalOpen && !state->suppressClicksThisFrame) {
        overRow = Clay_PointerOver(rowId);
        for (int b = 0; b < 3 && !overRow; b++) {
            if (Clay_PointerOver(CLAY_IDI("RowAction", (uint32_t)(idx * 8 + b)))) {
                overRow = true;
            }
        }
        if (overRow && state->mouseMovedThisFrame) {
            state->selectedIndex = idx;
        }
        if (overRow) {
            state->hoveredIndex = idx;
        }
    }

    bool isActive = !isDeleting && (overRow || (state->selectedIndex == idx));

    float rowInnerW = (float)(state->windowW - 2 - UI_RAIL_W - 2 * UI_RAIL_PAD - 28);
    float rightW = 8.0f + 16.0f + (isActive ? (3.0f * 26.0f + 2.0f * 4.0f + 8.0f) : 0.0f);
    float textAvailW = rowInnerW - rightW - (item->isColor ? 18.0f : 0.0f);
    if (textAvailW < 40.0f) { textAvailW = 40.0f; }

    char fittedTitle[256];
    char fittedMeta[128];
    const UiFonts* fonts = (const UiFonts*)state->fontsPtr;
    uint16_t titleFontId = item->isMono ? UI_FONT_CODE_14 : UI_FONT_TITLE_15;
    float titlePx = item->isMono ? 14.0f : 15.0f;
    uiRendererFitText(fonts, titleFontId, titlePx, textAvailW, item->title, fittedTitle, sizeof(fittedTitle));
    uiRendererFitText(fonts, UI_FONT_META_12, 12.0f, textAvailW, item->meta, fittedMeta, sizeof(fittedMeta));

    Clay_String titleStr = uiPushString(state, fittedTitle);
    Clay_String metaStr = uiPushString(state, fittedMeta);

    UiCustomElement* tackCe = NULL;
    if (!isDeleting && item->pinned) {
        tackCe = uiAllocCustom(state);
        if (tackCe != NULL) {
            tackCe->type = UI_CUSTOM_TACK_PIN;
            tackCe->iconSize = 11.0f;
            tackCe->color = UI_COL_TACK_PIN;
        }
    }

    UiCustomElement* chipCe = NULL;
    if (item->isColor) {
        chipCe = uiAllocCustom(state);
        if (chipCe != NULL) {
            chipCe->type = UI_CUSTOM_COLOR_CHIP;
            chipCe->color = (Clay_Color){
                (float)item->colorR, (float)item->colorG, (float)item->colorB, 255.0f * fade
            };
        }
    }

    Clay_Color rowBg = UI_COL_CLEAR;
    if (isDeleting) {
        rowBg = (Clay_Color){ 38.0f, 22.0f, 24.0f, 210.0f * fade };
    }
    else if (isActive) {
        rowBg = UI_COL_ROW_HOVER;
    }

    uint16_t padLeft = isDeleting ? (uint16_t)(15 + (int)roundf(delEase * 14.0f)) : 15;
    Clay_Color titleCol = UI_COL_TEXT_PRIMARY;
    Clay_Color metaCol = UI_COL_TEXT_META;
    if (isDeleting) {
        titleCol.a *= fade;
        metaCol.a *= fade;
    }

    CLAY({
        .id = rowId,
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(rowH) },
            .padding = { padLeft, 13, 0, 0 },
            .childGap = 8,
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = rowBg
    }) {
        if (tackCe != NULL) {
            CLAY({
                .id = CLAY_IDI("TackPin", (uint32_t)idx),
                .floating = {
                    .attachTo = CLAY_ATTACH_TO_PARENT,
                    .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_TOP, .parent = CLAY_ATTACH_POINT_LEFT_TOP },
                    .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH
                },
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(14), .height = CLAY_SIZING_FIXED(14) } },
                .custom = { .customData = tackCe }
            }) {}
        }

        if (!isDeleting || (fade > 0.08f && rowH >= 16.0f)) {
            CLAY({
                .id = CLAY_IDI("RowTextCol", (uint32_t)idx),
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0) },
                    .childGap = 3
                }
            }) {
                if (item->isColor && chipCe != NULL) {
                    CLAY({
                        .id = CLAY_IDI("ColorTitle", (uint32_t)idx),
                        .layout = {
                            .sizing = { .width = CLAY_SIZING_GROW(0) },
                            .childGap = 6,
                            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                        }
                    }) {
                        CLAY({
                            .id = CLAY_IDI("ColorChip", (uint32_t)idx),
                            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(10), .height = CLAY_SIZING_FIXED(10) } },
                            .custom = { .customData = chipCe }
                        }) {}
                        CLAY_TEXT(titleStr, CLAY_TEXT_CONFIG({
                            .fontId = UI_FONT_CODE_14,
                            .fontSize = 14,
                            .textColor = titleCol,
                            .wrapMode = CLAY_TEXT_WRAP_NONE
                        }));
                    }
                }
                else {
                    CLAY_TEXT(titleStr, CLAY_TEXT_CONFIG({
                        .fontId = titleFontId,
                        .fontSize = (uint16_t)titlePx,
                        .textColor = titleCol,
                        .wrapMode = CLAY_TEXT_WRAP_NONE
                    }));
                }

                CLAY_TEXT(metaStr, CLAY_TEXT_CONFIG({
                    .fontId = UI_FONT_META_12,
                    .fontSize = 12,
                    .textColor = metaCol,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                }));
            }
        }

        bool actionClicked = false;
        if (!isDeleting) {
            CLAY({
                .id = CLAY_IDI("RowRight", (uint32_t)idx),
                .layout = {
                    .sizing = { .width = CLAY_SIZING_FIT(0) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                if (isActive) {
                    CLAY({
                        .id = CLAY_IDI("RowActions", (uint32_t)idx),
                        .layout = { .childGap = 4, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } }
                    }) {
                        actionClicked |= renderActionBox(state, idx, 0, UI_ICON_PIN,   UI_ACT_TOGGLE_PIN, true, item->pinned ? "Unpin" : "Pin");
                        actionClicked |= renderActionBox(state, idx, 1, UI_ICON_QR,    UI_ACT_SHOW_QR,    item->qrSupported, item->qrSupported ? "QR code" : "Too large for QR");
                        actionClicked |= renderActionBox(state, idx, 2, UI_ICON_TRASH, UI_ACT_DELETE,     true, "Delete");
                    }
                }

                CLAY({
                    .id = CLAY_IDI("RowSlot", (uint32_t)idx),
                    .layout = {
                        .sizing = { .width = CLAY_SIZING_FIXED(16), .height = CLAY_SIZING_FIXED(16) },
                        .childAlignment = { .x = CLAY_ALIGN_X_RIGHT, .y = CLAY_ALIGN_Y_CENTER }
                    }
                }) {
                    if (item->slotNumber > 0) {
                        char numBuf[4];
                        _snprintf_s(numBuf, sizeof(numBuf), _TRUNCATE, "%d", item->slotNumber);
                        CLAY_TEXT(uiPushString(state, numBuf), CLAY_TEXT_CONFIG({
                            .fontId = UI_FONT_LABEL_11,
                            .fontSize = 11,
                            .textColor = isActive ? UI_COL_SLOT_ACTIVE : UI_COL_SLOT_REST,
                            .wrapMode = CLAY_TEXT_WRAP_NONE
                        }));
                    }
                }
            }

            if (overRow && !actionClicked && !state->draggingScrollbar) {
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    state->selectedIndex = idx;
                    state->pendingAction = UI_ACT_PASTE;
                    state->pendingActionIndex = idx;
                }
                else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                    state->selectedIndex = idx;
                    state->pendingAction = UI_ACT_TOGGLE_PIN;
                    state->pendingActionIndex = idx;
                }
            }
        }
    }
}

static void renderVirtualRailSection(
    UiState* state,
    const char* sectionId,
    const char* railLabel,
    int startIdx,
    int rowCount,
    float sectionStartY,
    float minBlockH,
    float deleteDelta
) {
    float stride = (float)(UI_ROW_H + UI_ROW_GAP);
    float innerH = (rowCount > 0) ? ((float)rowCount * stride - (float)UI_ROW_GAP - deleteDelta) : 0.0f;
    if (innerH < 0.0f) { innerH = 0.0f; }
    float naturalH = 2.0f * (float)UI_RAIL_PAD + innerH;
    float blockH = (minBlockH > naturalH) ? minBlockH : naturalH;

    float firstRowY = sectionStartY + (float)UI_RAIL_PAD;
    float bandTop = state->scrollY - (float)UI_ROW_H;
    float bandBot = state->scrollY + state->listViewportH + (float)UI_ROW_H;

    int visStart = (int)floorf((bandTop - firstRowY) / stride);
    int visEnd = (int)ceilf((bandBot - firstRowY) / stride);
    if (visStart < 0) visStart = 0;
    if (visEnd >= rowCount) visEnd = rowCount - 1;

    UiCustomElement* railCe = uiAllocCustom(state);
    if (railCe != NULL) {
        railCe->type = UI_CUSTOM_ROTATED_RAIL;
        railCe->text = railLabel;
        railCe->fontId = UI_FONT_LABEL_11;
        railCe->fontSize = 11;
        railCe->color = UI_COL_RAIL_TEXT;
    }

    CLAY({
        .id = CLAY_SID(uiPushString(state, sectionId)),
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(blockH) }
        }
    }) {
        CLAY({
            .id = CLAY_SID(uiPushString(state, railLabel)),
            .layout = {
                .sizing = { .width = CLAY_SIZING_FIXED(UI_RAIL_W), .height = CLAY_SIZING_GROW(0) }
            },
            .border = { .color = UI_COL_BORDER_RAIL, .width = { .right = 1 } },
            .custom = { .customData = railCe }
        }) {}

        CLAY({
            .id = CLAY_IDI("RailEntries", startIdx),
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
                .padding = { UI_RAIL_PAD, UI_RAIL_PAD, UI_RAIL_PAD, UI_RAIL_PAD },
                .childGap = UI_ROW_GAP
            }
        }) {
            if (visStart <= visEnd) {
                if (visStart > 0) {
                    float topSpacerH = (float)visStart * stride - (float)UI_ROW_GAP;
                    CLAY({
                        .id = CLAY_IDI("TopSpacer", startIdx),
                        .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(topSpacerH) } }
                    }) {}
                }

                for (int k = visStart; k <= visEnd; k++) {
                    renderEntryRow(state, startIdx + k);
                }

                int rem = (rowCount - 1) - visEnd;
                if (rem > 0) {
                    float botSpacerH = (float)rem * stride - (float)UI_ROW_GAP;
                    CLAY({
                        .id = CLAY_IDI("BotSpacer", startIdx),
                        .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(botSpacerH) } }
                    }) {}
                }
            }
            else if (innerH > 0.0f) {
                CLAY({
                    .id = CLAY_IDI("FullSpacer", startIdx),
                    .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(innerH) } }
                }) {}
            }
        }
    }
}

void uiBuildEntriesList(UiState* state) {
    state->hoveredIndex = -1;
    state->hoveredActionBtn = -1;
    state->hoveredActionRow = -1;
    state->listViewportH = fmaxf(40.0f, (float)(state->windowH - 2 - UI_TITLE_H - UI_SEARCH_H - UI_TABS_H - UI_FOOTER_H));

    int firstRecent = 0;
    while (firstRecent < state->itemCount && state->items[firstRecent].pinned) {
        firstRecent++;
    }
    int pinnedRows = firstRecent;
    int recentRows = state->itemCount - firstRecent;

    float delEase = state->deleteActive ? (1.0f - powf(1.0f - state->deleteAnim, 3.0f)) : 0.0f;
    float delDelta = state->deleteActive ? roundf((float)UI_ROW_H * delEase) : 0.0f;
    float pinnedDelDelta = (state->deleteActive && state->deletingIndex >= 0 && state->deletingIndex < pinnedRows) ? delDelta : 0.0f;
    float recentDelDelta = (state->deleteActive && state->deletingIndex >= pinnedRows && state->deletingIndex < state->itemCount) ? delDelta : 0.0f;

    float stride = (float)(UI_ROW_H + UI_ROW_GAP);
    float pinnedH = (pinnedRows > 0) ? fmaxf(0.0f, 2.0f * (float)UI_RAIL_PAD + (float)pinnedRows * stride - (float)UI_ROW_GAP - pinnedDelDelta) : 0.0f;
    float dividerH = (pinnedRows > 0 && recentRows > 0) ? 1.0f : 0.0f;
    float recentNaturalH = (recentRows > 0) ? fmaxf(0.0f, 2.0f * (float)UI_RAIL_PAD + (float)recentRows * stride - (float)UI_ROW_GAP - recentDelDelta) : 0.0f;

    float totalH = pinnedH + dividerH + recentNaturalH;
    state->totalContentH = totalH;
    state->maxScrollY = fmaxf(0.0f, totalH - state->listViewportH);
    if (state->targetScrollY > state->maxScrollY) { state->targetScrollY = state->maxScrollY; }
    if (state->targetScrollY < 0.0f) { state->targetScrollY = 0.0f; }
    if (state->scrollY > state->maxScrollY) { state->scrollY = state->maxScrollY; }
    if (state->scrollY < 0.0f) { state->scrollY = 0.0f; }

    UiCustomElement* sbCe = NULL;
    if (state->maxScrollY > 1.0f) {
        sbCe = uiAllocCustom(state);
        if (sbCe != NULL) {
            sbCe->type = UI_CUSTOM_SCROLLBAR;
            sbCe->color = state->draggingScrollbar ? UI_COL_SCROLLBAR_ACTIVE : UI_COL_SCROLLBAR;
            sbCe->scrollY = state->scrollY;
            sbCe->maxScrollY = state->maxScrollY;
            sbCe->viewportH = state->listViewportH;
            sbCe->totalH = state->totalContentH;
        }
    }

    CLAY({
        .id = CLAY_ID("EntriesList"),
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(state->listViewportH) }
        },
        .clip = { .vertical = true, .childOffset = { 0.0f, -roundf(state->scrollY) } },
        .backgroundColor = UI_COL_BG_WINDOW
    }) {
        if (state->itemCount == 0) {
            CLAY({
                .id = CLAY_ID("EmptyState"),
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(state->listViewportH) },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                const char* msg = (state->searchLen > 0) ? "No matching entries" : "Nothing copied yet";
                CLAY_TEXT(uiPushString(state, msg), CLAY_TEXT_CONFIG({
                    .fontId = UI_FONT_META_12,
                    .fontSize = 12,
                    .textColor = UI_COL_TEXT_META,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                }));
            }
        }
        else {
            if (pinnedRows > 0) {
                float minPinned = (recentRows == 0) ? state->listViewportH : 0.0f;
                renderVirtualRailSection(state, "PinnedBlock", "PINNED", 0, pinnedRows, 0.0f, minPinned, pinnedDelDelta);
            }

            if (dividerH > 0.0f) {
                CLAY({
                    .id = CLAY_ID("SectionDivider"),
                    .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) } },
                    .backgroundColor = UI_COL_BORDER_RAIL
                }) {}
            }

            if (recentRows > 0) {
                float minRecent = fmaxf(0.0f, state->listViewportH - pinnedH - dividerH);
                renderVirtualRailSection(state, "RecentBlock", "RECENT", firstRecent, recentRows, pinnedH + dividerH, minRecent, recentDelDelta);
            }
        }

        if (sbCe != NULL) {
            CLAY({
                .id = CLAY_ID("EntriesScrollbar"),
                .floating = {
                    .attachTo = CLAY_ATTACH_TO_PARENT,
                    .attachPoints = { .element = CLAY_ATTACH_POINT_RIGHT_TOP, .parent = CLAY_ATTACH_POINT_RIGHT_TOP },
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH
                },
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(10), .height = CLAY_SIZING_FIXED(state->listViewportH) } },
                .custom = { .customData = sbCe }
            }) {}
        }
    }
}
