#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <Windows.h>
#include <stdbool.h>
#include "clipboard.h"


#define WM_CLIPTHAT_SHOW (WM_APP + 1)
#define MAIN_WINDOW_CLASS_NAME L"ClipThatMainWindow"

bool mainWindowCreate(HINSTANCE hInstance);
void mainWindowEntry(const ClipboardEntry* entry);
void mainWindowSetPinned(const wchar_t* text, bool pinned);
void mainWindowDeleteEntry(const wchar_t* text);
int mainWindowTotalCount(void);
bool mainWindowShouldExit(void);

#endif // !MAIN_WINDOW_H
