#ifndef UI_PLATFORM_H
#define UI_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include "uiTypes.h"

struct ClipboardEntry;

void uiPlatformEnableDpiAwareness(void);
bool uiPlatformGetEmbeddedFont(int resourceId, const unsigned char** outData, int* outSize);
void uiPlatformAttachWindow(void* nativeHwnd, void (*onCloseRequest)(void));
void uiPlatformShowAndFocus(void* nativeHwnd, int width, int height);
void uiPlatformHide(void* nativeHwnd);
bool uiPlatformIsForeground(void* nativeHwnd);

void uiPlatformGetCursorScreenPos(int* outX, int* outY);
void uiPlatformGetWindowRect(void* nativeHwnd, int* outX, int* outY, int* outW, int* outH);
void uiPlatformMoveResizeWindow(void* nativeHwnd, int x, int y, int w, int h);

void uiPlatformPollKeyboard(void);
bool uiPlatformIsVkJustPressed(unsigned int vk);
unsigned int uiPlatformGetModifiers(void);
void uiPlatformResetKeyEdgeState(void);
bool uiPlatformAnyKeyJustPressed(void);
bool uiPlatformConsumePaintDirty(void);
void uiPlatformWaitForEvents(unsigned int timeoutMs);

void uiPlatformFormatWithCommas(int value, char* dst, size_t dstSize);

const struct ClipboardEntry* uiPlatformNextEntry(const struct ClipboardEntry* entry);
void uiPlatformUtf8ToWideQuery(const char* queryUtf8, wchar_t* outWide, size_t outChars);
bool uiPlatformEntryMatchesWide(const struct ClipboardEntry* entry, const wchar_t* wQuery);
bool uiPlatformEntryMatchesUtf8(const struct ClipboardEntry* entry, const char* queryUtf8);
bool uiPlatformEntryToUtf8(const struct ClipboardEntry* entry, char* outUtf8, size_t outBufSize, size_t* outUtf8Len);
void uiPlatformFillDisplayItem(const struct ClipboardEntry* entry, UiDisplayItem* outItem);
bool uiPlatformLoadAllEntries(int maxCount, struct ClipboardEntry** outHead);
void uiPlatformClearEntryList(struct ClipboardEntry** head);

void uiPlatformPasteEntry(void* ownerHwnd, void* targetHwnd, const struct ClipboardEntry* entry, bool plainOnly);
void uiPlatformTogglePin(const struct ClipboardEntry* entry, bool newPinned);
void uiPlatformDeleteEntry(const struct ClipboardEntry* entry);
bool uiPlatformIsClipboardPaused(void);
int  uiPlatformGetTotalCount(void);

struct ClipboardEntry* uiPlatformCreateSampleHistory(void);
struct ClipboardEntry* uiPlatformCreateLargeSampleHistory(int count);
void uiPlatformToggleSamplePin(struct ClipboardEntry** listHead, const struct ClipboardEntry* entry, bool pinned);
void uiPlatformDeleteSampleEntry(struct ClipboardEntry** listHead, const struct ClipboardEntry* entry);

void uiPlatformGetOpenGlRenderer(char* outRenderer, size_t outRendererSize, char* outVendor, size_t outVendorSize);

bool uiPlatformRasterizeFallbackGlyph(int codepoint, int pxSize, unsigned char* outRgba, int maxW, int maxH, int* outW, int* outH, int* outAdvance, int* outOffsetX, int* outOffsetY);
int uiPlatformMeasureComplexLine(const char* utf8Text, int pxSize, bool isMedium, bool isMono);
bool uiPlatformRasterizeComplexLine(const char* utf8Text, int pxSize, bool isMedium, bool isMono, int maxWidthPx, unsigned char* outRgba, int bufW, int bufH, int* outW, int* outH);
void uiPlatformShutdownGlyphCache(void);

bool uiPlatformRunBackendSelfTest(char* reportBuf, size_t reportBufSize);

#endif
