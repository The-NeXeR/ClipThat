#include "mainWindow.h"
#include "trayIcon.h"
#include "historyWindow.h"
#include "clipboard.h"
#include "history.h"
#include "session.h"
#include "resources.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>

#define HOTKEY_SHOW_HISTORY 1

static ClipboardEntry* head = NULL;
static HWND lastForegroundWindow = NULL;
static UINT taskbarCreatedMsg = 0;
static bool exitRequested = false;

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
	case WM_QUERYENDSESSION:
		return TRUE;

	case WM_ENDSESSION:
		return 0;

	case WM_DESTROY:
		exitRequested = true;
		sessionShutdown();
		historyClear(&head);
		RemoveClipboardFormatListener(hwnd);
		UnregisterHotKey(hwnd, HOTKEY_SHOW_HISTORY);
		trayIconDestroy();
		PostQuitMessage(0);
		return 0;

	case WM_TRAYICON:
		if (lParam == WM_RBUTTONUP) {
			lastForegroundWindow = GetForegroundWindow();
			trayIconShowContextMenu(hwnd, clipboardPauseStatus());
		}
		else if (lParam == WM_LBUTTONUP) {
			if (historyWindowIsVisible()) {
				historyWindowHide();
			}
			else {
				lastForegroundWindow = GetForegroundWindow();
				historyWindowShow(head, lastForegroundWindow);
			}
		}
		return 0;

	case WM_HOTKEY:
		if (wParam == HOTKEY_SHOW_HISTORY) {
			if (historyWindowIsVisible()) {
				historyWindowHide();
			}
			else {
				lastForegroundWindow = GetForegroundWindow();
				historyWindowShow(head, lastForegroundWindow);
			}
		}
		return 0;
	case WM_CLIPTHAT_SHOW:
		lastForegroundWindow = GetForegroundWindow();
		historyWindowShow(head, lastForegroundWindow);
		return 0;

	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case ID_TRAY_FLUSH_HISTORY:
			if (MessageBoxW(hwnd, L"Are you sure? This will delete all unpinned clipboard history (pinned entries will be kept).", L"Confirmation", MB_YESNO | MB_ICONWARNING) == IDYES) {
				sessionFlush();
				historyClearUnpinned(&head);
				historyWindowRefresh(head);
			}
			break;
		case ID_TRAY_PAUSE_CAPTURE:
			clipboardPause(!clipboardPauseStatus());
			trayIconSetTip(clipboardPauseStatus() ? L"ClipThat (Paused)" : L"ClipThat");
			historyWindowRefresh(head);
			break;
		case ID_TRAY_SHOW_HISTORY:
			historyWindowShow(head, lastForegroundWindow);
			break;
		case ID_TRAY_EXIT:
			DestroyWindow(hwnd);
			break;
		}
		return 0;

	case WM_CLIPBOARDUPDATE:
	{
		bool entrySkipped = false;
		const ClipboardEntry* updatedEntry = NULL;
		if (clipboardHandleUpdate(hwnd, &head, (size_t)settingsGet()->ramHistoryCount, (size_t)settingsGet()->maxEntryChars, &entrySkipped, &updatedEntry)) {
			if (entrySkipped) {
				trayIconNotify(L"ClipThat", L"Skipped a large entry, raise maxEntryChars in settings.ini to keep those copies.");
			}
			else if (updatedEntry != NULL) {
				// Pinned entries stay at `*head`, so new unpinned copies land after them;
				// persist the actual added/promoted node rather than `head->text`.
				sessionTouch(updatedEntry->text, (size_t)settingsGet()->dbHistoryCount);
				historyWindowRefresh(head);
			}
		}
		return 0;
	}

	default:
		if (taskbarCreatedMsg != 0 && message == taskbarCreatedMsg) {
			trayIconRestore();
			return 0;
		}
		return DefWindowProc(hwnd, message, wParam, lParam);
	}
}
void mainWindowEntry(const ClipboardEntry* entry) {
	if (entry == NULL || entry->text == NULL) { return; }
	ClipboardEntry* updated = historyAdd(&head, entry->text);
	if (updated == NULL) { return; }
	historyLimit(&head, (size_t)settingsGet()->ramHistoryCount);
	sessionTouch(updated->text, (size_t)settingsGet()->dbHistoryCount);
	historyWindowRefresh(head);
}

void mainWindowSetPinned(const wchar_t* text, bool pinned) {
	if (text == NULL || text[0] == L'\0') { return; }

	// Copy first: if `text` came from historyWindow's `searchResults`,
	// historyWindowRefresh() below frees `searchResults`.
	size_t len = wcslen(text);
	wchar_t* textCopy = malloc((len + 1) * sizeof(wchar_t));
	if (textCopy == NULL) { return; }
	wcscpy_s(textCopy, len + 1, text);

	// If pinning an older DB-search result that was evicted from RAM, restore it
	// into RAM first so it appears immediately in the pinned section.
	if (!historySetPinned(&head, textCopy, pinned) && pinned) {
		if (historyAdd(&head, textCopy) != NULL) {
			historySetPinned(&head, textCopy, true);
		}
	}

	// Re-apply unpinned RAM limit (unpinning can push unpinned count above the cap).
	historyLimit(&head, (size_t)settingsGet()->ramHistoryCount);
	sessionSetPinned(textCopy, pinned);

	free(textCopy);
	historyWindowRefresh(head);
}

void mainWindowDeleteEntry(const wchar_t* text) {
	if (text == NULL || text[0] == L'\0') { return; }
	size_t len = wcslen(text);
	wchar_t* textCopy = malloc((len + 1) * sizeof(wchar_t));
	if (textCopy == NULL) { return; }
	wcscpy_s(textCopy, len + 1, text);

	historyRemove(&head, textCopy);
	sessionDelete(textCopy);

	free(textCopy);
	historyWindowRefresh(head);
}

int mainWindowTotalCount(void) {
	int dbCount = sessionCount();
	if (dbCount >= 0) { return dbCount; }
	int count = 0;
	for (const ClipboardEntry* curr = head; curr != NULL; curr = curr->next) {
		count++;
	}
	return count;
}

bool mainWindowShouldExit(void) {
	return exitRequested;
}

bool mainWindowCreate(HINSTANCE hInstance) {
	if (!sessionInit(&head)) {
		MessageBoxW(
			NULL,
			L"Failed to initialize the history database. Your clipboard history will not be saved this session.",
			L"ClipThat - Database Error",
			MB_ICONWARNING
		);
	}
	WNDCLASSEX wc = { 0 };
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.lpfnWndProc = MainWndProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = MAIN_WINDOW_CLASS_NAME;
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON));
	wc.hIconSm = wc.hIcon;

	if (!RegisterClassEx(&wc)) {
		MessageBoxW(NULL, L"Failed to register the main window class.", L"ClipThat - Startup Error", MB_ICONERROR);
		return false;
	}
	HWND hwnd = CreateWindowEx(
		WS_EX_TOOLWINDOW,
		MAIN_WINDOW_CLASS_NAME,
		L"ClipThat",
		WS_POPUP,
		CW_USEDEFAULT, CW_USEDEFAULT, 400, 300,
		NULL, NULL, hInstance, NULL
	);
	if (hwnd == NULL) {
		MessageBoxW(NULL, L"Failed to create the main window.", L"ClipThat - Startup Error", MB_ICONERROR);
		return false;
	}
	taskbarCreatedMsg = trayIconTaskbarCreatedMessage();
	if (!trayIconCreate(hwnd)) {
		MessageBoxW(NULL, L"Failed to create tray icon.", L"ClipThat - Startup Error", MB_ICONERROR);
		DestroyWindow(hwnd);
		return false;
	}
	if (!RegisterHotKey(hwnd, HOTKEY_SHOW_HISTORY, settingsGet()->hotkeyModifiers | MOD_NOREPEAT, settingsGet()->hotkeyKey)) {
		wchar_t hotkeyText[64];
		settingsHotkeyText(hotkeyText, 64);
		wchar_t warning[256];
		swprintf_s(warning, 256, L"Hotkey %s is in use or reserved. ClipThat still works - use the tray icon, or edit settings.ini to change it.", hotkeyText);
		trayIconNotify(L"ClipThat", warning);
	}
	if (!AddClipboardFormatListener(hwnd)) {
		MessageBoxW(NULL, L"Failed to register clipboard listener.", L"ClipThat - Startup Error", MB_ICONERROR);
		DestroyWindow(hwnd);
		return false;
	}
	return true;
}
