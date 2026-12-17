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
void uiPlatformFillDisplayItem(const struct ClipboardEntry* entry, UiDisplayItem* outItem);
bool uiPlatformLoadAllEntries(int maxCount, struct ClipboardEntry** outHead);
bool uiPlatformSearchDb(const char* queryUtf8, int maxResults, struct ClipboardEntry** outResults);
void uiPlatformClearEntryList(struct ClipboardEntry** head);
bool uiPlatformEntryEqualsList(const struct ClipboardEntry* entry, const struct ClipboardEntry* listHead);

bool uiPlatformCopyToClipboard(void* ownerHwnd, const struct ClipboardEntry* entry, bool plainOnly);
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

bool uiPlatformRunBackendSelfTest(char* reportBuf, size_t reportBufSize);

#endif
