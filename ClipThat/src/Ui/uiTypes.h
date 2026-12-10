#ifndef UI_TYPES_H
#define UI_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "clay.h"
#include "config.h"

struct ClipboardEntry;

typedef enum UiFilterTab {
    UI_TAB_ALL = 0,
    UI_TAB_PINNED,
    UI_TAB_TEXT,
    UI_TAB_IMAGES,
    UI_TAB_FILES
} UiFilterTab;

typedef enum UiIconType {
    UI_ICON_SEARCH = 0,
    UI_ICON_PIN,
    UI_ICON_TRASH,
    UI_ICON_TACK_CORNER,
    UI_ICON_KEY_ENTER,
    UI_ICON_KEY_SHIFT,
    UI_ICON_KEY_CTRL,
    UI_ICON_KEY_ALT,
    UI_ICON_KEY_WIN,
    UI_ICON_KEY_DELETE
} UiIconType;

typedef enum UiCustomElementType {
    UI_CUSTOM_ICON = 0,
    UI_CUSTOM_ROTATED_RAIL,
    UI_CUSTOM_CAPTURE_DOT,
    UI_CUSTOM_COLOR_CHIP,
    UI_CUSTOM_TACK_PIN,
    UI_CUSTOM_SCROLLBAR,
    UI_CUSTOM_SEARCH_ACCENT
} UiCustomElementType;

typedef struct UiCustomElement {
    UiCustomElementType type;
    UiIconType icon;
    Clay_Color color;
    const char* text;
    uint16_t fontId;
    uint16_t fontSize;
    float iconSize;
    float animT;
    float scrollY;
    float maxScrollY;
    float viewportH;
    float totalH;
} UiCustomElement;

typedef struct UiDisplayItem {
    char title[256];
    char meta[128];
    const struct ClipboardEntry* source;
    bool pinned;
    bool isMono;
    bool isColor;
    bool isFile;
    bool isImage;
    unsigned char colorR;
    unsigned char colorG;
    unsigned char colorB;
    int slotNumber; /* 1..9 or 0 */
} UiDisplayItem;

typedef enum UiActionRequest {
    UI_ACT_NONE = 0,
    UI_ACT_PASTE,
    UI_ACT_PLAIN_PASTE,
    UI_ACT_COPY,
    UI_ACT_TOGGLE_PIN,
    UI_ACT_DELETE,
    UI_ACT_HIDE
} UiActionRequest;

#define UI_CUSTOM_POOL_CAP  2048
#define UI_STRING_ARENA_CAP 65536

typedef struct UiState {
    int windowW;
    int windowH;
    bool visible;
    double showTimestamp;
    bool smokeTestMode;

    UiFilterTab activeTab;
    char searchUtf8[SEARCH_QUERY_MAX * 3];
    size_t searchLen;
    bool searchFocused;
    float searchFocusAnim;
    float caretPhase;

    int selectedIndex;
    int hoveredIndex;
    bool mouseMovedThisFrame;
    float lastMouseX;
    float lastMouseY;

    /* Action button hover animations (Pin, Delete) & floating tooltip */
    int hoveredActionBtn;
    int hoveredActionRow;
    float actionHoverAnim[2];
    float tooltipAnim;
    char tooltipText[32];
    float tooltipAnchorX;
    float tooltipAnchorY;
    float tooltipAnchorW;
    float tooltipAnchorH;

    /* Delete row collapse animation & "Removed · ..." toast */
    bool deleteActive;
    int deletingIndex;
    float deleteAnim;
    const struct ClipboardEntry* deletingSource;
    float deleteToastTimer;
    float deleteToastAnim;
    char deleteToastText[72];

    /* Frame re-entrancy guard against background WM_CLIPBOARDUPDATE */
    bool inFrame;
    bool deferredRefreshPending;

    /* Virtualized smooth scrolling */
    float scrollY;
    float targetScrollY;
    float maxScrollY;
    float totalContentH;
    float listViewportH;
    bool draggingScrollbar;
    float scrollbarGrabOffsetY;

    /* Fonts ref for text truncation */
    const void* fontsPtr;

    int totalEntryCount;
    int pinnedCount;
    int recentCount;
    bool capturePaused;

    UiDisplayItem* items;
    int itemCount;
    int itemCapacity;

    const struct ClipboardEntry* ramHead;
    struct ClipboardEntry* allDbEntries;
    struct ClipboardEntry* dbSearchResults;

    void* rlHwnd;
    void* pasteTargetHwnd;

    /* Deferred action executed cleanly after Clay_EndLayout() */
    UiActionRequest pendingAction;
    int pendingActionIndex;
    int pendingTabClick;

    /* Drag & edge-resize tracking in desktop screen coordinates */
    bool draggingWindow;
    bool resizingWindow;
    int resizeEdges; /* bit 1 = right, bit 2 = bottom */
    int dragStartCursorX;
    int dragStartCursorY;
    int dragStartWinX;
    int dragStartWinY;
    int dragStartWinW;
    int dragStartWinH;

    /* Per-frame pools reset before each Clay_BeginLayout() */
    UiCustomElement customPool[UI_CUSTOM_POOL_CAP];
    int customPoolUsed;

    char stringArena[UI_STRING_ARENA_CAP];
    size_t stringArenaUsed;

    /* Clay runtime storage */
    void* clayArenaMem;
    size_t clayArenaSize;
    bool clayErrorTriggered;
    char lastClayError[256];
} UiState;

static inline UiCustomElement* uiAllocCustom(UiState* state) {
    if (state == NULL || state->customPoolUsed >= UI_CUSTOM_POOL_CAP) {
        return NULL;
    }
    UiCustomElement* el = &state->customPool[state->customPoolUsed++];
    *el = (UiCustomElement){ 0 };
    return el;
}

static inline Clay_String uiPushString(UiState* state, const char* str) {
    if (state == NULL || str == NULL) {
        return (Clay_String){ .isStaticallyAllocated = true, .length = 0, .chars = "" };
    }
    size_t len = 0;
    while (str[len] != '\0') { len++; }
    if (len == 0) {
        return (Clay_String){ .isStaticallyAllocated = true, .length = 0, .chars = "" };
    }
    if (state->stringArenaUsed + len + 1 > UI_STRING_ARENA_CAP) {
        return (Clay_String){ .isStaticallyAllocated = true, .length = 0, .chars = "" };
    }
    char* dst = &state->stringArena[state->stringArenaUsed];
    for (size_t i = 0; i < len; i++) {
        dst[i] = str[i];
    }
    dst[len] = '\0';
    state->stringArenaUsed += len + 1;
    return (Clay_String){ .isStaticallyAllocated = false, .length = (int32_t)len, .chars = dst };
}

#endif /* UI_TYPES_H */
