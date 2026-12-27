#include "uiPlatform.h"
#include "clipboard.h"
#include "database.h"
#include "history.h"
#include "paste.h"
#include "resources.h"
#include "session.h"
#include "mainWindow.h"
#include "settings.h"
#include "updater.h"
#include <Windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_DONOTROUND
#define DWMWCP_DONOTROUND 1
#endif

static void (*gCloseCallback)(void) = NULL;
static bool gKeyPrev[256] = { 0 };
static bool gKeyJustPressed[256] = { 0 };
static bool gAnyKeyJustPressed = false;
static bool gPaintDirty = false;

static LRESULT CALLBACK UiPlatformSubclassProc(
    HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR refData
) {
    (void)subclassId;
    (void)refData;
    switch (message) {
    case WM_PAINT:
    case WM_SIZE:
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
    case WM_ACTIVATE:
    case WM_MOUSELEAVE:
        gPaintDirty = true;
        break;
    case WM_CLOSE:
        if (gCloseCallback != NULL) {
            gCloseCallback();
        }
        else {
            ShowWindow(hwnd, SW_HIDE);
        }
        return 0;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

void uiPlatformEnableDpiAwareness(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 != NULL) {
        typedef BOOL(WINAPI* SetDpiCtxFn)(HANDLE);
        SetDpiCtxFn fn = (SetDpiCtxFn)(void*)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn != NULL && fn((HANDLE)(intptr_t)-4)) {
            return;
        }
    }
    SetProcessDPIAware();
}

bool uiPlatformGetEmbeddedFont(int resourceId, const unsigned char** outData, int* outSize) {
    if (outData == NULL || outSize == NULL) { return false; }
    *outData = NULL;
    *outSize = 0;
    HMODULE mod = GetModuleHandleW(NULL);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (res == NULL) { return false; }
    HGLOBAL loaded = LoadResource(mod, res);
    if (loaded == NULL) { return false; }
    DWORD sz = SizeofResource(mod, res);
    const void* ptr = LockResource(loaded);
    if (ptr == NULL || sz == 0) { return false; }
    *outData = (const unsigned char*)ptr;
    *outSize = (int)sz;
    return true;
}

void uiPlatformAttachWindow(void* nativeHwnd, void (*onCloseRequest)(void)) {
    HWND hwnd = (HWND)nativeHwnd;
    if (hwnd == NULL) { return; }
    gCloseCallback = onCloseRequest;

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOOLWINDOW;
    exStyle &= ~((LONG_PTR)WS_EX_APPWINDOW);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);

    DWORD cornerPref = DWMWCP_DONOTROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    SetWindowSubclass(hwnd, UiPlatformSubclassProc, 1, 0);
}

void uiPlatformShowAndFocus(void* nativeHwnd, int width, int height) {
    HWND hwnd = (HWND)nativeHwnd;
    if (hwnd == NULL) { return; }

    POINT pt = { 0, 0 };
    GetCursorPos(&pt);
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { 0 };
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        RECT work = mi.rcWork;
        int workW = work.right - work.left;
        int workH = work.bottom - work.top;
        int targetW = (width > workW) ? workW : width;
        int targetH = (height > workH) ? workH : height;
        int posX = work.left + (workW - targetW) / 2;
        int posY = work.top + (workH - targetH) / 2;
        SetWindowPos(hwnd, HWND_TOPMOST, posX, posY, targetW, targetH, SWP_SHOWWINDOW);
    }
    else {
        ShowWindow(hwnd, SW_SHOW);
    }
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    gPaintDirty = true;
}

void uiPlatformHide(void* nativeHwnd) {
    HWND hwnd = (HWND)nativeHwnd;
    if (hwnd != NULL) {
        ShowWindow(hwnd, SW_HIDE);
    }
}

bool uiPlatformIsForeground(void* nativeHwnd) {
    HWND hwnd = (HWND)nativeHwnd;
    return hwnd != NULL && GetForegroundWindow() == hwnd;
}

void uiPlatformGetCursorScreenPos(int* outX, int* outY) {
    POINT pt = { 0, 0 };
    GetCursorPos(&pt);
    if (outX) *outX = pt.x;
    if (outY) *outY = pt.y;
}

void uiPlatformGetWindowRect(void* nativeHwnd, int* outX, int* outY, int* outW, int* outH) {
    HWND hwnd = (HWND)nativeHwnd;
    RECT rc = { 0 };
    if (hwnd != NULL && GetWindowRect(hwnd, &rc)) {
        if (outX) *outX = rc.left;
        if (outY) *outY = rc.top;
        if (outW) *outW = rc.right - rc.left;
        if (outH) *outH = rc.bottom - rc.top;
    }
}

void uiPlatformMoveResizeWindow(void* nativeHwnd, int x, int y, int w, int h) {
    HWND hwnd = (HWND)nativeHwnd;
    if (hwnd != NULL) {
        SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void uiPlatformResetKeyEdgeState(void) {
    for (int vk = 0; vk < 256; vk++) {
        gKeyPrev[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
        gKeyJustPressed[vk] = false;
    }
    gAnyKeyJustPressed = false;
}

void uiPlatformPollKeyboard(void) {
    gAnyKeyJustPressed = false;
    for (int vk = 8; vk < 255; vk++) {
        bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        bool justDown = down && !gKeyPrev[vk];
        gKeyJustPressed[vk] = justDown;
        if (justDown) { gAnyKeyJustPressed = true; }
        gKeyPrev[vk] = down;
    }
}

bool uiPlatformAnyKeyJustPressed(void) {
    return gAnyKeyJustPressed;
}

bool uiPlatformConsumePaintDirty(void) {
    bool dirty = gPaintDirty;
    gPaintDirty = false;
    return dirty;
}

void uiPlatformWaitForEvents(unsigned int timeoutMs) {
    MsgWaitForMultipleObjects(0, NULL, FALSE, (DWORD)timeoutMs, QS_ALLINPUT);
}

bool uiPlatformIsVkJustPressed(unsigned int vk) {
    if (vk >= 256) { return false; }
    return gKeyJustPressed[vk];
}

unsigned int uiPlatformGetModifiers(void) {
    unsigned int mods = 0;
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) { mods |= CLIP_MOD_CONTROL; }
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0)    { mods |= CLIP_MOD_ALT; }
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)   { mods |= CLIP_MOD_SHIFT; }
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0) {
        mods |= CLIP_MOD_WIN;
    }
    return mods;
}

static void wideToUtf8(const wchar_t* src, char* dst, size_t dstSize) {
    if (dst == NULL || dstSize == 0) { return; }
    if (src == NULL || src[0] == L'\0') {
        dst[0] = '\0';
        return;
    }
    int n = WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, (int)dstSize, NULL, NULL);
    if (n <= 0) {
        dst[0] = '\0';
    }
    dst[dstSize - 1] = '\0';
}

static void utf8ToWide(const char* src, wchar_t* dst, size_t dstChars) {
    if (dst == NULL || dstChars == 0) { return; }
    if (src == NULL || src[0] == '\0') {
        dst[0] = L'\0';
        return;
    }
    int n = MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)dstChars);
    if (n <= 0) {
        dst[0] = L'\0';
    }
    dst[dstChars - 1] = L'\0';
}

void uiPlatformFormatWithCommas(int value, char* dst, size_t dstSize) {
    if (dst == NULL || dstSize == 0) { return; }
    if (value < 0) { value = 0; }
    char raw[32];
    _snprintf_s(raw, sizeof(raw), _TRUNCATE, "%d", value);
    size_t len = strlen(raw);
    size_t outIdx = 0;
    for (size_t i = 0; i < len && outIdx + 1 < dstSize; i++) {
        if (i > 0 && ((len - i) % 3) == 0) {
            dst[outIdx++] = ',';
            if (outIdx + 1 >= dstSize) { break; }
        }
        dst[outIdx++] = raw[i];
    }
    dst[outIdx] = '\0';
}

static void formatRelativeTime(long long epochSec, char* dst, size_t dstSize) {
    if (dst == NULL || dstSize == 0) { return; }
    if (epochSec <= 0) {
        _snprintf_s(dst, dstSize, _TRUNCATE, "now");
        return;
    }
    long long now = (long long)time(NULL);
    long long diff = now - epochSec;
    if (diff < 60) { _snprintf_s(dst, dstSize, _TRUNCATE, "just now"); }
    else if (diff < 3600) { _snprintf_s(dst, dstSize, _TRUNCATE, "%lldm", diff / 60); }
    else if (diff < 86400) { _snprintf_s(dst, dstSize, _TRUNCATE, "%lldh", diff / 3600); }
    else { _snprintf_s(dst, dstSize, _TRUNCATE, "%lldd", diff / 86400); }
}

static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool tryParseHexColor(const char* s, unsigned char* r, unsigned char* g, unsigned char* b) {
    if (s == NULL) return false;
    while (*s == ' ') s++;
    if (*s != '#') return false;
    s++;
    size_t len = 0;
    while (s[len] != '\0' && s[len] != ' ') len++;
    for (size_t i = len; s[i] != '\0'; i++) {
        if (s[i] != ' ') return false;
    }
    if (len != 6) return false;
    int v[6];
    for (int i = 0; i < 6; i++) {
        v[i] = hexVal(s[i]);
        if (v[i] < 0) return false;
    }
    *r = (unsigned char)((v[0] << 4) | v[1]);
    *g = (unsigned char)((v[2] << 4) | v[3]);
    *b = (unsigned char)((v[4] << 4) | v[5]);
    return true;
}

static bool endsWithIgnoreCase(const char* str, const char* suffix) {
    size_t slen = strlen(str);
    size_t suflen = strlen(suffix);
    if (slen < suflen) return false;
    return _stricmp(str + slen - suflen, suffix) == 0;
}

static void classifyItem(const char* title, UiDisplayItem* item) {
    item->isColor = false;
    item->isImage = false;
    item->isFile = false;
    item->isMono = false;

    if (tryParseHexColor(title, &item->colorR, &item->colorG, &item->colorB)) {
        item->isColor = true;
        item->isMono = true;
        return;
    }
    if (endsWithIgnoreCase(title, ".png") || endsWithIgnoreCase(title, ".jpg") ||
        endsWithIgnoreCase(title, ".jpeg") || endsWithIgnoreCase(title, ".webp") ||
        endsWithIgnoreCase(title, ".bmp") || endsWithIgnoreCase(title, ".gif")) {
        item->isImage = true;
        return;
    }
    if (((title[0] >= 'A' && title[0] <= 'Z') || (title[0] >= 'a' && title[0] <= 'z')) &&
        title[1] == ':' && (title[2] == '\\' || title[2] == '/')) {
        item->isFile = true;
        return;
    }
    if (title[0] == '\\' && title[1] == '\\') {
        item->isFile = true;
        return;
    }
    if (strncmp(title, "http://", 7) != 0 && strncmp(title, "https://", 8) != 0) {
        if (strchr(title, '{') != NULL || strchr(title, ';') != NULL ||
            strstr(title, "SELECT ") != NULL || strstr(title, "#include") != NULL ||
            strstr(title, "->") != NULL) {
            item->isMono = true;
        }
    }
}

const struct ClipboardEntry* uiPlatformNextEntry(const struct ClipboardEntry* entry) {
    return entry != NULL ? entry->next : NULL;
}

void uiPlatformUtf8ToWideQuery(const char* queryUtf8, wchar_t* outWide, size_t outChars) {
    utf8ToWide(queryUtf8, outWide, outChars);
}

bool uiPlatformEntryMatchesWide(const struct ClipboardEntry* entry, const wchar_t* wQuery) {
    if (entry == NULL || entry->text == NULL) { return false; }
    if (wQuery == NULL || wQuery[0] == L'\0') { return true; }
    return historyMatchesQuery(entry->text, wQuery);
}

bool uiPlatformEntryMatchesUtf8(const struct ClipboardEntry* entry, const char* queryUtf8) {
    if (entry == NULL || entry->text == NULL) { return false; }
    if (queryUtf8 == NULL || queryUtf8[0] == '\0') { return true; }
    wchar_t wQuery[SEARCH_QUERY_MAX];
    utf8ToWide(queryUtf8, wQuery, SEARCH_QUERY_MAX);
    return historyMatchesQuery(entry->text, wQuery);
}

bool uiPlatformEntryToUtf8(const struct ClipboardEntry* entry, char* outUtf8, size_t outBufSize, size_t* outUtf8Len) {
    if (entry == NULL || entry->text == NULL || outUtf8 == NULL || outBufSize < 2) {
        return false;
    }
    int srcLen = (entry->length > 0) ? (int)entry->length : (int)wcslen(entry->text);
    if (srcLen <= 0 || srcLen > QR_MAX_UTF8_BYTES) {
        return false;
    }
    int needed = WideCharToMultiByte(CP_UTF8, 0, entry->text, srcLen, NULL, 0, NULL, NULL);
    if (needed <= 0 || (size_t)needed >= outBufSize) {
        return false;
    }
    int written = WideCharToMultiByte(CP_UTF8, 0, entry->text, srcLen, outUtf8, (int)outBufSize - 1, NULL, NULL);
    if (written <= 0) {
        outUtf8[0] = '\0';
        return false;
    }
    outUtf8[written] = '\0';
    if (outUtf8Len != NULL) { *outUtf8Len = (size_t)written; }
    return true;
}

void uiPlatformFillDisplayItem(const struct ClipboardEntry* entry, UiDisplayItem* outItem) {
    if (entry == NULL || outItem == NULL) { return; }
    memset(outItem, 0, sizeof(*outItem));
    outItem->source = entry;
    outItem->pinned = entry->pinned;

    if (entry->text != NULL && entry->length > 0) {
        if (entry->length > QR_MAX_UTF8_BYTES) {
            outItem->utf8Bytes = QR_MAX_UTF8_BYTES + 1;
            outItem->qrSupported = false;
        }
        else {
            int needed = WideCharToMultiByte(CP_UTF8, 0, entry->text, (int)entry->length, NULL, 0, NULL, NULL);
            outItem->utf8Bytes = (needed > 0) ? needed : 0;
            outItem->qrSupported = (needed > 0 && needed <= QR_MAX_UTF8_BYTES);
        }
    }

    wchar_t previewWide[160];
    size_t dstIdx = 0;
    const wchar_t* src = entry->text != NULL ? entry->text : L"";
    bool prevSpace = true;
    for (size_t i = 0; src[i] != L'\0' && dstIdx + 1 < 160; i++) {
        wchar_t c = src[i];
        if (c == L'\r' || c == L'\n' || c == L'\t' || c == L' ') {
            if (!prevSpace && dstIdx + 1 < 160) {
                previewWide[dstIdx++] = L' ';
                prevSpace = true;
            }
        }
        else {
            previewWide[dstIdx++] = c;
            prevSpace = false;
        }
    }
    while (dstIdx > 0 && previewWide[dstIdx - 1] == L' ') { dstIdx--; }
    previewWide[dstIdx] = L'\0';

    wideToUtf8(previewWide, outItem->title, sizeof(outItem->title));
    if (outItem->title[0] == '\0') {
        _snprintf_s(outItem->title, sizeof(outItem->title), _TRUNCATE, "(empty)");
    }

    classifyItem(outItem->title, outItem);

    char relTime[32];
    formatRelativeTime(entry->lastUsed, relTime, sizeof(relTime));
    if (outItem->isColor) {
        _snprintf_s(outItem->meta, sizeof(outItem->meta), _TRUNCATE,
            "RGB(%u, %u, %u) \xC2\xB7 %s",
            (unsigned)outItem->colorR, (unsigned)outItem->colorG, (unsigned)outItem->colorB, relTime);
    }
    else {
        _snprintf_s(outItem->meta, sizeof(outItem->meta), _TRUNCATE,
            "%zu chars \xC2\xB7 %s", entry->length, relTime);
    }
}

bool uiPlatformLoadAllEntries(int maxCount, struct ClipboardEntry** outHead) {
    if (outHead == NULL || maxCount < 1) { return false; }
    *outHead = NULL;
    return sessionLoadAll(outHead, maxCount);
}

void uiPlatformClearEntryList(struct ClipboardEntry** head) {
    historyClear(head);
}

static wchar_t* dupWideLocal(const wchar_t* src) {
    if (src == NULL) { return NULL; }
    size_t len = wcslen(src);
    wchar_t* copy = malloc((len + 1) * sizeof(wchar_t));
    if (copy == NULL) { return NULL; }
    wcscpy_s(copy, len + 1, src);
    return copy;
}

void uiPlatformPasteEntry(void* ownerHwnd, void* targetHwnd, const struct ClipboardEntry* entry, bool plainOnly) {
    (void)plainOnly;
    if (entry == NULL || entry->text == NULL) { return; }
    ClipboardEntry snapshot = *entry;
    snapshot.text = dupWideLocal(entry->text);
    if (snapshot.text == NULL) { return; }
    if (!clipboardSetText((HWND)ownerHwnd, snapshot.text)) {
        free(snapshot.text);
        return;
    }
    ShowWindow((HWND)ownerHwnd, SW_HIDE);
    mainWindowEntry(&snapshot);
    free(snapshot.text);
    if (targetHwnd != NULL) {
        pasteSimulate((HWND)targetHwnd);
    }
}

void uiPlatformTogglePin(const struct ClipboardEntry* entry, bool newPinned) {
    if (entry == NULL || entry->text == NULL) { return; }
    wchar_t* copy = dupWideLocal(entry->text);
    if (copy == NULL) { return; }
    mainWindowSetPinned(copy, newPinned);
    free(copy);
}

void uiPlatformDeleteEntry(const struct ClipboardEntry* entry) {
    if (entry == NULL || entry->text == NULL) { return; }
    wchar_t* copy = dupWideLocal(entry->text);
    if (copy == NULL) { return; }
    mainWindowDeleteEntry(copy);
    free(copy);
}

bool uiPlatformIsClipboardPaused(void) {
    return clipboardPauseStatus();
}

int uiPlatformGetTotalCount(void) {
    return mainWindowTotalCount();
}

struct ClipboardEntry* uiPlatformCreateSampleHistory(void) {
    static const struct { const wchar_t* text; bool pinned; long long ageSec; } samples[] = {
        { L"https://github.com/The-NeXeR/ClipThat", true, 120 },
        { L"#E5A93B", true, 840 },
        { L"clipboardHandleUpdate(hwnd, &head, maxCount);", false, 60 },
        { L"Screenshot_2026-12-09.png", false, 480 },
        { L"C:\\Codes\\ClipThat\\CMakeLists.txt", false, 1320 },
        { L"Ship Pins v3 migration first, then Clay", false, 3600 },
        { L"SELECT text, pinned FROM cHistory ORDER BY pinned DESC;", false, 7200 },
    };
    long long now = (long long)time(NULL);
    ClipboardEntry* head = NULL;
    ClipboardEntry* tail = NULL;
    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
        ClipboardEntry* e = calloc(1, sizeof(ClipboardEntry));
        if (!e) { break; }
        size_t len = wcslen(samples[i].text);
        e->text = malloc((len + 1) * sizeof(wchar_t));
        if (!e->text) { free(e); break; }
        wcscpy_s(e->text, len + 1, samples[i].text);
        e->length = len;
        e->pinned = samples[i].pinned;
        e->firstCopied = now - samples[i].ageSec;
        e->lastUsed = now - samples[i].ageSec;
        if (!head) { head = e; } else { tail->next = e; }
        tail = e;
    }
    return head;
}

struct ClipboardEntry* uiPlatformCreateLargeSampleHistory(int count) {
    long long now = (long long)time(NULL);
    ClipboardEntry* head = NULL;
    ClipboardEntry* tail = NULL;
    for (int i = 0; i < count; i++) {
        ClipboardEntry* e = calloc(1, sizeof(ClipboardEntry));
        if (!e) { break; }
        wchar_t buf[160];
        if (i < 3) {
            swprintf_s(buf, 160, L"Pinned snippet #%d: https://github.com/The-NeXeR/ClipThat/issues/%d", i + 1, i + 10);
            e->pinned = true;
        }
        else {
            swprintf_s(buf, 160, L"Clipboard entry #%d - sample history payload for virtual smooth scrolling check", i + 1);
            e->pinned = false;
        }
        size_t len = wcslen(buf);
        e->text = malloc((len + 1) * sizeof(wchar_t));
        if (!e->text) { free(e); break; }
        wcscpy_s(e->text, len + 1, buf);
        e->length = len;
        e->firstCopied = now - (long long)(i * 60);
        e->lastUsed = now - (long long)(i * 60);
        if (!head) { head = e; } else { tail->next = e; }
        tail = e;
    }
    return head;
}

void uiPlatformToggleSamplePin(struct ClipboardEntry** listHead, const struct ClipboardEntry* entry, bool pinned) {
    if (!listHead || !*listHead || !entry || !entry->text) { return; }
    wchar_t* copy = dupWideLocal(entry->text);
    if (!copy) { return; }
    historySetPinned(listHead, copy, pinned);
    free(copy);
}

void uiPlatformDeleteSampleEntry(struct ClipboardEntry** listHead, const struct ClipboardEntry* entry) {
    if (!listHead || !entry || !entry->text) { return; }
    historyRemove(listHead, entry->text);
}

void uiPlatformGetOpenGlRenderer(char* outRenderer, size_t outRendererSize, char* outVendor, size_t outVendorSize) {
    const unsigned char* ren = glGetString(GL_RENDERER);
    const unsigned char* ven = glGetString(GL_VENDOR);
    if (outRenderer && outRendererSize > 0) {
        _snprintf_s(outRenderer, outRendererSize, _TRUNCATE, "%s", ren ? (const char*)ren : "(null)");
    }
    if (outVendor && outVendorSize > 0) {
        _snprintf_s(outVendor, outVendorSize, _TRUNCATE, "%s", ven ? (const char*)ven : "(null)");
    }
}

static HDC gGlyphDc = NULL;
static HBITMAP gGlyphBmp = NULL;
static HBITMAP gGlyphOldBmp = NULL;
static unsigned char* gGlyphBits = NULL;
static const int G_GLYPH_DIB_SIZE = 64;

static HDC gLineDc = NULL;
static HBITMAP gLineBmp = NULL;
static HBITMAP gLineOldBmp = NULL;
static unsigned char* gLineBits = NULL;
static const int G_LINE_DIB_W = 640;
static const int G_LINE_DIB_H = 48;

static bool ensureLineSurface(void) {
    if (gLineDc != NULL && gLineBits != NULL) { return true; }
    HDC screenDc = GetDC(NULL);
    gLineDc = CreateCompatibleDC(screenDc);
    ReleaseDC(NULL, screenDc);
    if (gLineDc == NULL) { return false; }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = G_LINE_DIB_W;
    bmi.bmiHeader.biHeight = -G_LINE_DIB_H;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    gLineBmp = CreateDIBSection(gLineDc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (gLineBmp == NULL || bits == NULL) {
        if (gLineBmp != NULL) { DeleteObject(gLineBmp); gLineBmp = NULL; }
        DeleteDC(gLineDc);
        gLineDc = NULL;
        return false;
    }
    gLineBits = (unsigned char*)bits;
    gLineOldBmp = (HBITMAP)SelectObject(gLineDc, gLineBmp);
    return true;
}

static bool ensureGlyphSurface(void) {
    if (gGlyphDc != NULL && gGlyphBits != NULL) { return true; }
    HDC screenDc = GetDC(NULL);
    gGlyphDc = CreateCompatibleDC(screenDc);
    ReleaseDC(NULL, screenDc);
    if (gGlyphDc == NULL) { return false; }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = G_GLYPH_DIB_SIZE;
    bmi.bmiHeader.biHeight = -G_GLYPH_DIB_SIZE;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    gGlyphBmp = CreateDIBSection(gGlyphDc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (gGlyphBmp == NULL || bits == NULL) {
        uiPlatformShutdownGlyphCache();
        return false;
    }
    gGlyphBits = (unsigned char*)bits;
    gGlyphOldBmp = (HBITMAP)SelectObject(gGlyphDc, gGlyphBmp);
    return true;
}

void uiPlatformShutdownGlyphCache(void) {
    if (gGlyphDc != NULL && gGlyphOldBmp != NULL) {
        SelectObject(gGlyphDc, gGlyphOldBmp);
        gGlyphOldBmp = NULL;
    }
    if (gGlyphBmp != NULL) {
        DeleteObject(gGlyphBmp);
        gGlyphBmp = NULL;
    }
    if (gGlyphDc != NULL) {
        DeleteDC(gGlyphDc);
        gGlyphDc = NULL;
    }
    gGlyphBits = NULL;

    if (gLineDc != NULL && gLineOldBmp != NULL) {
        SelectObject(gLineDc, gLineOldBmp);
        gLineOldBmp = NULL;
    }
    if (gLineBmp != NULL) {
        DeleteObject(gLineBmp);
        gLineBmp = NULL;
    }
    if (gLineDc != NULL) {
        DeleteDC(gLineDc);
        gLineDc = NULL;
    }
    gLineBits = NULL;
}

static HFONT createLineFont(int pxSize, bool isMedium, bool isMono) {
    const wchar_t* face = isMono ? L"Cascadia Mono" : L"Segoe UI";
    int weight = isMedium ? FW_MEDIUM : FW_NORMAL;
    return CreateFontW(
        -pxSize, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face
    );
}

int uiPlatformMeasureComplexLine(const char* utf8Text, int pxSize, bool isMedium, bool isMono) {
    if (utf8Text == NULL || utf8Text[0] == '\0' || pxSize < 6 || pxSize > 48) { return 0; }
    if (!ensureLineSurface()) { return 0; }

    wchar_t wbuf[256];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, wbuf, 256);
    if (wlen <= 1) { return 0; }
    wlen--;

    HFONT font = createLineFont(pxSize, isMedium, isMono);
    if (font == NULL) { return 0; }
    HFONT oldFont = (HFONT)SelectObject(gLineDc, font);

    RECT rc = { 0, 0, 0, 0 };
    DrawTextW(gLineDc, wbuf, wlen, &rc, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);

    SelectObject(gLineDc, oldFont);
    DeleteObject(font);
    return (int)(rc.right - rc.left) + 2;
}

bool uiPlatformRasterizeComplexLine(
    const char* utf8Text,
    int pxSize,
    bool isMedium,
    bool isMono,
    int maxWidthPx,
    unsigned char* outRgba,
    int bufW,
    int bufH,
    int* outW,
    int* outH
) {
    if (utf8Text == NULL || utf8Text[0] == '\0' || outRgba == NULL || outW == NULL || outH == NULL) {
        return false;
    }
    if (pxSize < 6 || pxSize > 48 || bufW < 4 || bufH < 4) { return false; }
    if (!ensureLineSurface()) { return false; }

    wchar_t wbuf[256];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, wbuf, 256);
    if (wlen <= 1) { return false; }
    wlen--;

    HFONT font = createLineFont(pxSize, isMedium, isMono);
    if (font == NULL) { return false; }
    HFONT oldFont = (HFONT)SelectObject(gLineDc, font);

    RECT rc = { 0, 0, 0, 0 };
    DrawTextW(gLineDc, wbuf, wlen, &rc, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);

    int natW = (int)(rc.right - rc.left) + 2;
    int natH = (int)(rc.bottom - rc.top) + 2;
    if (natW < 1) natW = 1;
    if (natH < 1) natH = 1;

    bool needsEllipsis = false;
    int drawW = natW;
    if (maxWidthPx > 0 && natW > maxWidthPx) {
        drawW = maxWidthPx;
        needsEllipsis = true;
    }
    if (drawW > bufW) { drawW = bufW; needsEllipsis = true; }
    if (drawW > G_LINE_DIB_W) { drawW = G_LINE_DIB_W; needsEllipsis = true; }
    int drawH = natH;
    if (drawH > bufH) drawH = bufH;
    if (drawH > G_LINE_DIB_H) drawH = G_LINE_DIB_H;

    for (int y = 0; y < drawH; y++) {
        memset(gLineBits + (size_t)y * (size_t)G_LINE_DIB_W * 4u, 0, (size_t)drawW * 4u);
    }

    SetBkMode(gLineDc, TRANSPARENT);
    SetTextColor(gLineDc, RGB(255, 255, 255));
    RECT drawRc = { 0, 0, drawW, drawH };
    UINT fmt = DT_SINGLELINE | DT_NOPREFIX | DT_LEFT | DT_TOP | (needsEllipsis ? DT_END_ELLIPSIS : 0);
    DrawTextW(gLineDc, wbuf, wlen, &drawRc, fmt);
    GdiFlush();

    for (int y = 0; y < drawH; y++) {
        const unsigned char* srcRow = gLineBits + (size_t)y * (size_t)G_LINE_DIB_W * 4u;
        unsigned char* dstRow = outRgba + (size_t)y * (size_t)drawW * 4u;
        for (int x = 0; x < drawW; x++) {
            unsigned char b = srcRow[x * 4 + 0];
            unsigned char g = srcRow[x * 4 + 1];
            unsigned char r = srcRow[x * 4 + 2];
            unsigned char a = r;
            if (g > a) a = g;
            if (b > a) a = b;
            dstRow[x * 4 + 0] = 255;
            dstRow[x * 4 + 1] = 255;
            dstRow[x * 4 + 2] = 255;
            dstRow[x * 4 + 3] = a;
        }
    }

    SelectObject(gLineDc, oldFont);
    DeleteObject(font);

    *outW = drawW;
    *outH = drawH;
    return true;
}

bool uiPlatformRasterizeFallbackGlyph(
    int codepoint,
    int pxSize,
    unsigned char* outRgba,
    int maxW,
    int maxH,
    int* outW,
    int* outH,
    int* outAdvance,
    int* outOffsetX,
    int* outOffsetY
) {
    if (outRgba == NULL || outW == NULL || outH == NULL || outAdvance == NULL || outOffsetX == NULL || outOffsetY == NULL) {
        return false;
    }
    if (codepoint <= 0 || codepoint > 0x10FFFF || pxSize < 6 || pxSize > 48 || maxW < 4 || maxH < 4) {
        return false;
    }
    if (!ensureGlyphSurface()) { return false; }

    wchar_t wch[2];
    int wlen = 0;
    if (codepoint <= 0xFFFF) {
        wch[0] = (wchar_t)codepoint;
        wlen = 1;
    }
    else {
        int u = codepoint - 0x10000;
        wch[0] = (wchar_t)(0xD800 + (u >> 10));
        wch[1] = (wchar_t)(0xDC00 + (u & 0x3FF));
        wlen = 2;
    }

    const wchar_t* faceName = L"Segoe UI";
    if (codepoint >= 0x1F000 || (codepoint >= 0x2600 && codepoint <= 0x27BF)) {
        faceName = L"Segoe UI Emoji";
    }
    else if (codepoint >= 0x2100 && codepoint <= 0x25FF) {
        faceName = L"Segoe UI Symbol";
    }

    HFONT font = CreateFontW(
        -pxSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, faceName
    );
    if (font == NULL) { return false; }

    HFONT oldFont = (HFONT)SelectObject(gGlyphDc, font);
    memset(gGlyphBits, 0, (size_t)G_GLYPH_DIB_SIZE * (size_t)G_GLYPH_DIB_SIZE * 4u);
    SetBkMode(gGlyphDc, TRANSPARENT);
    SetTextColor(gGlyphDc, RGB(255, 255, 255));

    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(gGlyphDc, wch, wlen, &sz);

    int drawW = sz.cx + 4;
    int drawH = sz.cy + 2;
    if (drawW > maxW) drawW = maxW;
    if (drawW > G_GLYPH_DIB_SIZE) drawW = G_GLYPH_DIB_SIZE;
    if (drawH > maxH) drawH = maxH;
    if (drawH > G_GLYPH_DIB_SIZE) drawH = G_GLYPH_DIB_SIZE;
    if (drawW < 1) drawW = 1;
    if (drawH < 1) drawH = 1;

    ExtTextOutW(gGlyphDc, 2, 0, 0, NULL, wch, (UINT)wlen, NULL);
    GdiFlush();

    for (int y = 0; y < drawH; y++) {
        const unsigned char* srcRow = gGlyphBits + (size_t)y * (size_t)G_GLYPH_DIB_SIZE * 4u;
        unsigned char* dstRow = outRgba + (size_t)y * (size_t)drawW * 4u;
        for (int x = 0; x < drawW; x++) {
            unsigned char b = srcRow[x * 4 + 0];
            unsigned char g = srcRow[x * 4 + 1];
            unsigned char r = srcRow[x * 4 + 2];
            unsigned char a = r;
            if (g > a) a = g;
            if (b > a) a = b;
            dstRow[x * 4 + 0] = 255;
            dstRow[x * 4 + 1] = 255;
            dstRow[x * 4 + 2] = 255;
            dstRow[x * 4 + 3] = a;
        }
    }

    SelectObject(gGlyphDc, oldFont);
    DeleteObject(font);

    *outW = drawW;
    *outH = drawH;
    *outAdvance = (sz.cx > 0) ? (int)sz.cx : (pxSize / 2);
    *outOffsetX = -2;
    *outOffsetY = 0;
    return true;
}

bool uiPlatformRunBackendSelfTest(char* reportBuf, size_t reportBufSize) {
    bool allOk = true;
    size_t off = 0;
    #define APPEND_LINE(fmt, ...) do { \
        if (reportBuf && off + 1 < reportBufSize) { \
            int n = _snprintf_s(reportBuf + off, reportBufSize - off, _TRUNCATE, fmt "\n", __VA_ARGS__); \
            if (n > 0) off += (size_t)n; \
        } \
    } while (0)

    const unsigned char* regBytes = NULL;
    const unsigned char* medBytes = NULL;
    int regSz = 0, medSz = 0;
    bool embRegOk = uiPlatformGetEmbeddedFont(IDR_FONT_RUBIK_REG, &regBytes, &regSz) && regSz > 100000;
    bool embMedOk = uiPlatformGetEmbeddedFont(IDR_FONT_RUBIK_MED, &medBytes, &medSz) && medSz > 100000;
    allOk &= (embRegOk && embMedOk);
    APPEND_LINE("embedded_rubik_rcdata: %s (reg=%dB med=%dB)", (embRegOk && embMedOk) ? "PASS" : "FAIL", regSz, medSz);

    ClipboardEntry* h = NULL;
    bool hNullReject = (historyAdd(NULL, L"a") == NULL && historyAdd(&h, NULL) == NULL && historyAdd(&h, L"") == NULL);
    ClipboardEntry* e1 = historyAdd(&h, L"first\nentry");
    ClipboardEntry* e2 = historyAdd(&h, L"second entry");
    ClipboardEntry* e3 = historyAdd(&h, L"third entry");
    bool hAddOk = (e1 != NULL && e2 != NULL && e3 != NULL);
    bool hMatchOk = historyMatchesQuery(e1 ? e1->text : L"", L"FIRST ENTRY") &&
                    !historyMatchesQuery(e1 ? e1->text : L"", L"missing") &&
                    historyMatchesQuery(e1 ? e1->text : L"", L"");
    bool hPinOk = historySetPinned(&h, L"first\nentry", true) && (h != NULL && h->pinned);
    bool hDupPromoteOk = (historyAdd(&h, L"first\nentry") != NULL) && (h != NULL && h->pinned);
    bool hRemoveOk = historyRemove(&h, L"second entry") && !historyRemove(&h, L"not_present");

    for (int i = 0; i < 2000; i++) {
        wchar_t buf[64];
        swprintf_s(buf, 64, L"bulk_hist_%d", i);
        ClipboardEntry* node = historyAdd(&h, buf);
        if (i < 25 && node != NULL) {
            historySetPinned(&h, buf, true);
        }
    }
    historyLimit(&h, 50);
    int pinAfterLim = 0, unpinAfterLim = 0;
    bool orderOk = true, seenUnpinned = false;
    for (ClipboardEntry* c = h; c != NULL; c = c->next) {
        if (c->pinned) {
            pinAfterLim++;
            if (seenUnpinned) { orderOk = false; }
        }
        else {
            seenUnpinned = true;
            unpinAfterLim++;
        }
    }
    bool hLoadOk = (pinAfterLim == 26 && unpinAfterLim == 50 && orderOk);
    historyClearUnpinned(&h);
    int afterClearUnpin = 0;
    for (ClipboardEntry* c = h; c != NULL; c = c->next) { afterClearUnpin++; }
    bool hClearUnpinOk = (afterClearUnpin == 26);
    historyClear(&h);
    bool hFinalOk = hNullReject && hAddOk && hMatchOk && hPinOk && hDupPromoteOk && hRemoveOk && hLoadOk && hClearUnpinOk && (h == NULL);
    allOk &= hFinalOk;
    APPEND_LINE("backend_history_2000load: %s (pins=%d unpins=%d order=%d)", hFinalOk ? "PASS" : "FAIL", pinAfterLim, unpinAfterLim, orderOk ? 1 : 0);

    wchar_t tempDir[MAX_PATH] = { 0 };
    wchar_t tempDb[MAX_PATH] = { 0 };
    GetTempPathW(MAX_PATH, tempDir);
    swprintf_s(tempDb, MAX_PATH, L"%sclipthat_prod_test_%lu.db", tempDir, GetCurrentProcessId());
    DeleteFileW(tempDb);

    Database* db = databaseCreate(tempDb);
    bool dbCreateOk = (db != NULL && databaseInit(db));
    bool dbCrudOk = false;
    int dbStressCount = -1;
    if (dbCreateOk) {
        databaseTouchH(db, L"alpha snippet", 100);
        databaseTouchH(db, L"beta pinned snippet", 100);
        databaseTouchH(db, L"gamma url https://clipthat.dev", 100);
        databaseSetPinned(db, L"beta pinned snippet", true);

        ClipboardEntry* loaded = NULL;
        bool loadOk = databaseLoadH(db, &loaded, 50);
        bool firstIsPinned = (loaded != NULL && loaded->pinned && wcscmp(loaded->text, L"beta pinned snippet") == 0);
        historyClear(&loaded);

        ClipboardEntry* srch = NULL;
        bool srchHit = databaseSearchH(db, L"clipthat", 10, &srch) && (srch != NULL);
        historyClear(&srch);
        bool srchZero = databaseSearchH(db, L"no_such_token_xyz", 10, &srch) && (srch == NULL);
        historyClear(&srch);

        bool delOk = databaseDeleteEntry(db, L"alpha snippet") && (databaseCountH(db) == 2);
        bool flushOk = databaseFlushH(db) && (databaseCountH(db) == 1);

        for (int i = 0; i < 2000; i++) {
            wchar_t rowTxt[96];
            swprintf_s(rowTxt, 96, L"db_load_row_%04d_payload_verify", i);
            databaseTouchH(db, rowTxt, 2500);
        }
        dbStressCount = databaseCountH(db);
        dbCrudOk = loadOk && firstIsPinned && srchHit && srchZero && delOk && flushOk && (dbStressCount == 2001);
        databaseDestroy(db);
    }
    DeleteFileW(tempDb);
    wchar_t walPath[MAX_PATH], shmPath[MAX_PATH];
    swprintf_s(walPath, MAX_PATH, L"%s-wal", tempDb);
    swprintf_s(shmPath, MAX_PATH, L"%s-shm", tempDb);
    DeleteFileW(walPath);
    DeleteFileW(shmPath);
    allOk &= (dbCreateOk && dbCrudOk);
    APPEND_LINE("backend_database_2000load: %s (count=%d)", (dbCreateOk && dbCrudOk) ? "PASS" : "FAIL", dbStressCount);

    const Settings* s = settingsGet();
    ShortcutBinding origPaste = s->shortcutPaste;
    ShortcutBinding origPlain = s->shortcutPlainPaste;
    ShortcutBinding origPin = s->shortcutPin;
    ShortcutBinding origDel = s->shortcutDelete;

    settingsSetShortcut(SHORTCUT_PASTE, (ShortcutBinding){ CLIP_MOD_CONTROL, 'M' });
    settingsSetShortcut(SHORTCUT_PLAIN_PASTE, (ShortcutBinding){ CLIP_MOD_ALT, VK_F2 });
    settingsSetShortcut(SHORTCUT_PIN, (ShortcutBinding){ CLIP_MOD_SHIFT, VK_SPACE });
    settingsSetShortcut(SHORTCUT_DELETE, (ShortcutBinding){ CLIP_MOD_WIN, VK_BACK });
    char f1[16], f2[16], f3[16], f4[16];
    settingsFormatKeyLabel('M', f1, sizeof(f1));
    settingsFormatKeyLabel(VK_F2, f2, sizeof(f2));
    settingsFormatKeyLabel(VK_SPACE, f3, sizeof(f3));
    settingsFormatKeyLabel(VK_BACK, f4, sizeof(f4));
    wchar_t hkBuf[64] = { 0 };
    settingsHotkeyText(hkBuf, 64);
    bool settingsOk = (s->autoUpdate == true) &&
                      (s->shortcutPaste.vk == 'M') && (s->shortcutPlainPaste.vk == VK_F2) &&
                      (strcmp(f1, "M") == 0) && (strcmp(f2, "F2") == 0) &&
                      (strcmp(f3, "SPC") == 0) && (strcmp(f4, "BACK") == 0) && (hkBuf[0] != L'\0');
    settingsSetShortcut(SHORTCUT_PASTE, origPaste);
    settingsSetShortcut(SHORTCUT_PLAIN_PASTE, origPlain);
    settingsSetShortcut(SHORTCUT_PIN, origPin);
    settingsSetShortcut(SHORTCUT_DELETE, origDel);
    allOk &= settingsOk;
    APPEND_LINE("backend_settings_shortcuts: %s", settingsOk ? "PASS" : "FAIL");

    bool origPause = clipboardPauseStatus();
    clipboardPause(!origPause);
    bool pauseToggleOk = (clipboardPauseStatus() == !origPause);
    clipboardPause(origPause);

    char commaBuf[32] = { 0 };
    uiPlatformFormatWithCommas(1234567, commaBuf, sizeof(commaBuf));
    bool commaOk = (strcmp(commaBuf, "1,234,567") == 0);

    wchar_t giant[10010];
    for (int i = 0; i < 10005; i++) giant[i] = L'x';
    giant[10005] = L'\0';
    ClipboardEntry giantEnt = { .text = giant, .length = 10005, .lastUsed = 0, .pinned = true, .next = NULL };
    UiDisplayItem giantDisp;
    uiPlatformFillDisplayItem(&giantEnt, &giantDisp);

    ClipboardEntry colEnt = { .text = L"#E5A93B", .length = 7, .lastUsed = 0, .pinned = true, .next = NULL };
    UiDisplayItem colDisp;
    uiPlatformFillDisplayItem(&colEnt, &colDisp);

    ClipboardEntry imgEnt = { .text = L"Shot.PNG", .length = 8, .lastUsed = 0, .pinned = false, .next = NULL };
    UiDisplayItem imgDisp;
    uiPlatformFillDisplayItem(&imgEnt, &imgDisp);

    ClipboardEntry fileEnt = { .text = L"C:\\Codes\\ClipThat\\main.c", .length = 24, .lastUsed = 0, .pinned = false, .next = NULL };
    UiDisplayItem fileDisp;
    uiPlatformFillDisplayItem(&fileEnt, &fileDisp);

    bool classifyOk = (strlen(giantDisp.title) < 256) &&
                      (colDisp.isColor && colDisp.colorR == 0xE5 && colDisp.colorG == 0xA9 && colDisp.colorB == 0x3B) &&
                      imgDisp.isImage && fileDisp.isFile;
    allOk &= (pauseToggleOk && commaOk && classifyOk);
    APPEND_LINE("backend_classify_pause_comma: %s", (pauseToggleOk && commaOk && classifyOk) ? "PASS" : "FAIL");

    UpdaterVersion v1 = { 0 }, v2 = { 0 }, v3 = { 0 }, v4 = { 0 };
    bool verParseOk = updaterParseVersion("v1.3.0", &v1) && (v1.major == 1 && v1.minor == 3 && v1.patch == 0) &&
                      updaterParseVersion("Ver1.2.1", &v2) && (v2.major == 1 && v2.minor == 2 && v2.patch == 1) &&
                      updaterParseVersion("ClipThat 1.2.0", &v3) && (v3.major == 1 && v3.minor == 2 && v3.patch == 0) &&
                      updaterParseVersion("2.0", &v4) && (v4.major == 2 && v4.minor == 0 && v4.patch == 0) &&
                      !updaterParseVersion("ClipThat", &v4) &&
                      !updaterParseVersion("", &v4);
    bool verCmpOk = (updaterCompareVersion(v1, v2) > 0) &&
                    (updaterCompareVersion(v3, v2) < 0) &&
                    (updaterCompareVersion(v1, (UpdaterVersion){ 1, 3, 0 }) == 0);

    bool urlTrustOk = updaterIsTrustedUrl("https://github.com/The-NeXeR/ClipThat/releases/download/v1.3.1/ClipThat.exe") &&
                      updaterIsTrustedUrl("https://objects.githubusercontent.com/github-production-release-asset/123/ClipThat.exe?X-Amz-Signature=abc") &&
                      !updaterIsTrustedUrl("http://github.com/The-NeXeR/ClipThat/releases/download/v1.3.1/ClipThat.exe") &&
                      !updaterIsTrustedUrl("https://github.com.evil.com/ClipThat.exe") &&
                      !updaterIsTrustedUrl("https://evil.com/ClipThat.exe") &&
                      !updaterIsTrustedUrl("https://user@github.com/ClipThat.exe");

    const char* liveLikeJson =
        "{"
        "  \"tag_name\": \"ClipThat\","
        "  \"name\": \"ClipThat 1.2.0\","
        "  \"author\": { \"login\": \"The-NeXeR\", \"name\": \"Decoy 9.9.9\" },"
        "  \"draft\": false,"
        "  \"prerelease\": false,"
        "  \"assets\": ["
        "    { \"name\": \"notes.txt\", \"size\": 100, \"browser_download_url\": \"https:\\/\\/github.com\\/The-NeXeR\\/ClipThat\\/notes.txt\" },"
        "    { \"name\": \"ClipThat.exe\", \"size\": 1413120, \"uploader\": { \"name\": \"Upload 8.8.8\" }, \"browser_download_url\": \"https:\\/\\/github.com\\/The-NeXeR\\/ClipThat\\/releases\\/download\\/ClipThat\\/ClipThat.exe\" }"
        "  ]"
        "}";
    const char* semverJson =
        "{"
        "  \"tag_name\": \"v2.0.1\","
        "  \"name\": \"Release v2.0.1\","
        "  \"draft\": false,"
        "  \"prerelease\": false,"
        "  \"assets\": ["
        "    { \"name\": \"OtherTool.exe\", \"size\": 90000, \"browser_download_url\": \"https://github.com/The-NeXeR/ClipThat/OtherTool.exe\" },"
        "    { \"name\": \"ClipThat.exe\", \"size\": 1500000, \"browser_download_url\": \"https://github.com/The-NeXeR/ClipThat/releases/download/v2.0.1/ClipThat.exe\" }"
        "  ]"
        "}";
    const char* draftJson =
        "{ \"tag_name\": \"v9.0.0\", \"draft\": true, \"prerelease\": false, \"assets\": [ { \"name\": \"ClipThat.exe\", \"size\": 100000, \"browser_download_url\": \"https://github.com/a/b/ClipThat.exe\" } ] }";
    const char* untrustedJson =
        "{ \"tag_name\": \"v9.0.0\", \"draft\": false, \"prerelease\": false, \"assets\": [ { \"name\": \"ClipThat.exe\", \"size\": 100000, \"browser_download_url\": \"http://evil.com/ClipThat.exe\" } ] }";

    UpdaterReleaseInfo rel1 = { 0 }, rel2 = { 0 }, relBad = { 0 };
    bool jsonOk = updaterParseReleaseJson(liveLikeJson, strlen(liveLikeJson), &rel1) &&
                  (rel1.version.major == 1 && rel1.version.minor == 2 && rel1.version.patch == 0) &&
                  (strcmp(rel1.versionStr, "1.2.0") == 0) &&
                  (rel1.assetSize == 1413120) &&
                  updaterParseReleaseJson(semverJson, strlen(semverJson), &rel2) &&
                  (rel2.version.major == 2 && rel2.version.minor == 0 && rel2.version.patch == 1) &&
                  (_stricmp(rel2.assetName, "ClipThat.exe") == 0) &&
                  !updaterParseReleaseJson(draftJson, strlen(draftJson), &relBad) &&
                  !updaterParseReleaseJson(untrustedJson, strlen(untrustedJson), &relBad);

    wchar_t parsedArg[32] = { 0 };
    bool cliOk = updaterParseUpdatedArg("--updated 1.3.1", parsedArg, 32) && (wcscmp(parsedArg, L"1.3.1") == 0) &&
                 updaterParseUpdatedArg("--updated=2.0.0", parsedArg, 32) && (wcscmp(parsedArg, L"2.0.0") == 0) &&
                 updaterParseUpdatedArg("--foo --updated v1.4.2 --bar", parsedArg, 32) && (wcscmp(parsedArg, L"1.4.2") == 0) &&
                 !updaterParseUpdatedArg("--updated nope", parsedArg, 32) &&
                 !updaterParseUpdatedArg("", parsedArg, 32);

    wchar_t updCur[MAX_PATH] = { 0 };
    wchar_t updNew[MAX_PATH] = { 0 };
    wchar_t updOld[MAX_PATH] = { 0 };
    wchar_t updBad[MAX_PATH] = { 0 };
    DWORD pid = GetCurrentProcessId();
    swprintf_s(updCur, MAX_PATH, L"%sclipthat_upd_cur_%lu.bin", tempDir, pid);
    swprintf_s(updNew, MAX_PATH, L"%sclipthat_upd_new_%lu.bin", tempDir, pid);
    swprintf_s(updOld, MAX_PATH, L"%sclipthat_upd_old_%lu.bin", tempDir, pid);
    swprintf_s(updBad, MAX_PATH, L"%sclipthat_upd_bad_%lu.bin", tempDir, pid);
    DeleteFileW(updCur);
    DeleteFileW(updNew);
    DeleteFileW(updOld);
    DeleteFileW(updBad);

    unsigned char curPe[512] = { 0 };
    curPe[0] = 'M'; curPe[1] = 'Z'; curPe[0x3C] = 0x40;
    curPe[0x40] = 'P'; curPe[0x41] = 'E'; curPe[0x42] = 0; curPe[0x43] = 0;
    curPe[0x80] = 0x11;

    unsigned char newPe[512] = { 0 };
    newPe[0] = 'M'; newPe[1] = 'Z'; newPe[0x3C] = 0x40;
    newPe[0x40] = 'P'; newPe[0x41] = 'E'; newPe[0x42] = 0; newPe[0x43] = 0;
    newPe[0x80] = 0x22;

    const char* badHtml = "<html>404</html>";
    FILE* fCur = NULL;
    FILE* fNew = NULL;
    FILE* fBad = NULL;
    bool wroteFiles = (_wfopen_s(&fCur, updCur, L"wb") == 0 && fCur != NULL) &&
                      (_wfopen_s(&fNew, updNew, L"wb") == 0 && fNew != NULL) &&
                      (_wfopen_s(&fBad, updBad, L"wb") == 0 && fBad != NULL);
    if (fCur) { fwrite(curPe, 1, sizeof(curPe), fCur); fclose(fCur); }
    if (fNew) { fwrite(newPe, 1, sizeof(newPe), fNew); fclose(fNew); }
    if (fBad) { fwrite(badHtml, 1, strlen(badHtml), fBad); fclose(fBad); }

    bool peRejectBad = !updaterValidatePeFile(updBad, 64) &&
                       !updaterReplaceBinaryAtomic(updCur, updBad, updOld, 64);
    bool swapOk = false;
    if (wroteFiles && peRejectBad && updaterValidatePeFile(updNew, 512) &&
        updaterReplaceBinaryAtomic(updCur, updNew, updOld, 512)) {
        FILE* fChkCur = NULL;
        FILE* fChkOld = NULL;
        unsigned char readCur[512] = { 0 };
        unsigned char readOld[512] = { 0 };
        if (_wfopen_s(&fChkCur, updCur, L"rb") == 0 && fChkCur != NULL) {
            fread(readCur, 1, sizeof(readCur), fChkCur);
            fclose(fChkCur);
        }
        if (_wfopen_s(&fChkOld, updOld, L"rb") == 0 && fChkOld != NULL) {
            fread(readOld, 1, sizeof(readOld), fChkOld);
            fclose(fChkOld);
        }
        swapOk = (readCur[0x80] == 0x22) && (readOld[0x80] == 0x11) &&
                 (GetFileAttributesW(updNew) == INVALID_FILE_ATTRIBUTES);
    }
    DeleteFileW(updCur);
    DeleteFileW(updNew);
    DeleteFileW(updOld);
    DeleteFileW(updBad);

    bool updaterOk = verParseOk && verCmpOk && urlTrustOk && jsonOk && cliOk && peRejectBad && swapOk;
    allOk &= updaterOk;
    APPEND_LINE("backend_updater_unit_and_swap: %s", updaterOk ? "PASS" : "FAIL");

    QrCodeMatrix qm = { 0 };
    bool qrRejectOk = !qrCodeGenerateUtf8(NULL, 0, &qm) &&
                      !qrCodeGenerateUtf8("", 0, &qm) &&
                      !qrCodeGenerateUtf8("a", QR_MAX_UTF8_BYTES + 1u, &qm);

    const char* qrAscii = "https://github.com/The-NeXeR/ClipThat";
    bool qrAsciiOk = qrCodeGenerateUtf8(qrAscii, strlen(qrAscii), &qm) &&
                     !qm.hasNonAscii && qm.tier == QR_TIER_SHORT && qm.size >= 21 &&
                     qrCodeGetModule(&qm, 0, 0) &&
                     qrCodeGetModule(&qm, 6, 0) &&
                     qrCodeGetModule(&qm, 0, 6) &&
                     qrCodeGetModule(&qm, qm.size - 1, 0) &&
                     qrCodeGetModule(&qm, 0, qm.size - 1) &&
                     !qrCodeGetModule(&qm, -1, 0) &&
                     !qrCodeGetModule(&qm, qm.size, 0);

    const char* qrPersian = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 \xD8\xAF\xD9\x86\xDB\x8C\xD8\xA7 \xC2\xB7 \xD9\xBE \xDA\x86 \xDA\x98 \xDA\xAF \xDB\x8C \xC2\xB7 \xDB\xB0\xDB\xB1\xDB\xB2\xDB\xB3\xDB\xB4\xDB\xB5\xDB\xB6\xDB\xB7\xDB\xB8\xDB\xB9";
    bool qrPersianOk = qrCodeGenerateUtf8(qrPersian, strlen(qrPersian), &qm) &&
                       qm.hasNonAscii && qm.utf8Bytes == (int)strlen(qrPersian) &&
                       qm.size >= 21 && qm.version >= 1;

    char denseBuf[1200];
    memset(denseBuf, 'A', 1100);
    denseBuf[1100] = '\0';
    QrCodeMatrix qmDense = { 0 };
    bool qrDenseOk = qrCodeGenerateUtf8(denseBuf, 1100, &qmDense) &&
                     qmDense.isDense && qmDense.tier == QR_TIER_DENSE && qmDense.size > 60;

    char maxPersian[2850];
    size_t mpLen = 0;
    while (mpLen + 2 <= 2800) {
        maxPersian[mpLen++] = (char)0xD8;
        maxPersian[mpLen++] = (char)0xB3;
    }
    maxPersian[mpLen] = '\0';
    QrCodeMatrix qmMaxFa = { 0 };
    bool qrMaxFaOk = qrCodeGenerateUtf8(maxPersian, mpLen, &qmMaxFa) &&
                     qmMaxFa.hasNonAscii && qmMaxFa.isDense && qmMaxFa.version <= 40;

    int mSmall = 0, cSmall = 0, mDense = 0, cDense = 0, mTiny = 0, cTiny = 0;
    qrCodeComputeCardLayout(29, 444, 490, &mSmall, &cSmall);
    qrCodeComputeCardLayout(qmDense.size, 444, 490, &mDense, &cDense);
    qrCodeComputeCardLayout(177, 200, 200, &mTiny, &cTiny);
    bool qrLayoutOk = (cSmall == mSmall * (29 + 8)) &&
                      (cDense == mDense * (qmDense.size + 8)) &&
                      (cDense > cSmall) &&
                      (mSmall >= 4) &&
                      (mDense >= 2) &&
                      (mTiny < 2);

    qrCodeCacheClear();
    bool qrCacheOk = (qrCodeCacheCount() == 0);
    for (int i = 0; i < 32; i++) {
        char key[64];
        int kl = _snprintf_s(key, sizeof(key), _TRUNCATE, "qr_cache_item_%02d", i);
        QrCodeMatrix tmp = { 0 };
        qrCacheOk &= qrCodeGetOrGenerateUtf8(key, (size_t)kl, &tmp);
    }
    qrCacheOk &= (qrCodeCacheCount() == QR_CACHE_CAP);
    QrCodeMatrix hit1 = { 0 }, hit2 = { 0 };
    qrCacheOk &= qrCodeGetOrGenerateUtf8("qr_cache_item_31", 16, &hit1) &&
                 qrCodeGetOrGenerateUtf8("qr_cache_item_31", 16, &hit2) &&
                 hit1.size == hit2.size &&
                 memcmp(hit1.modules, hit2.modules, (size_t)QR_MATRIX_BUF_MAX) == 0;
    qrCodeCacheClear();
    qrCacheOk &= (qrCodeCacheCount() == 0);

    wchar_t bigWide[4005];
    for (int i = 0; i < 4000; i++) { bigWide[i] = L'Z'; }
    bigWide[4000] = L'\0';
    ClipboardEntry bigEnt = { .text = bigWide, .length = 4000, .lastUsed = 0, .pinned = false, .next = NULL };
    UiDisplayItem bigDisp;
    uiPlatformFillDisplayItem(&bigEnt, &bigDisp);
    char bigOut[QR_MAX_UTF8_BYTES + 1];
    size_t bigOutLen = 0;
    bool qrBigRejectOk = !bigDisp.qrSupported && !uiPlatformEntryToUtf8(&bigEnt, bigOut, sizeof(bigOut), &bigOutLen);

    wchar_t faWide[] = L"\x0633\x0644\x0627\x0645 \x062F\x0646\x06CC\x0627";
    ClipboardEntry faEnt = { .text = faWide, .length = wcslen(faWide), .lastUsed = 0, .pinned = false, .next = NULL };
    UiDisplayItem faDisp;
    uiPlatformFillDisplayItem(&faEnt, &faDisp);
    char faOut[128];
    size_t faOutLen = 0;
    bool qrFaBridgeOk = faDisp.qrSupported && uiPlatformEntryToUtf8(&faEnt, faOut, sizeof(faOut), &faOutLen) &&
                        faDisp.utf8Bytes == (int)faOutLen && faOutLen > faEnt.length;

    bool qrAllOk = qrRejectOk && qrAsciiOk && qrPersianOk && qrDenseOk && qrMaxFaOk &&
                   qrLayoutOk && qrCacheOk && qrBigRejectOk && qrFaBridgeOk;
    allOk &= qrAllOk;
    APPEND_LINE("backend_qrcode_unit_and_cache: %s (rej=%d asc=%d fa=%d dense=%d maxFa=%d lay=%d cache=%d bridge=%d)",
                qrAllOk ? "PASS" : "FAIL",
                qrRejectOk ? 1 : 0, qrAsciiOk ? 1 : 0, qrPersianOk ? 1 : 0,
                qrDenseOk ? 1 : 0, qrMaxFaOk ? 1 : 0, qrLayoutOk ? 1 : 0, qrCacheOk ? 1 : 0,
                (qrBigRejectOk && qrFaBridgeOk) ? 1 : 0);

    #undef APPEND_LINE
    return allOk;
}
