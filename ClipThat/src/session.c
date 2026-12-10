#include "session.h"
#include "database.h"
#include "path.h"
#include "settings.h"
#include <stdlib.h>
#include <Windows.h>

static Database* db = NULL;

bool sessionInit(ClipboardEntry** head) {
	if (head == NULL) { return false; }
	*head = NULL;
	wchar_t* databasePath = NULL;
	if (!getLocalPath(&databasePath)) {
		OutputDebugStringW(L"sessionInit: failed to resolve database path.\n");
		return false;
	}

	db = databaseCreate(databasePath);
	free(databasePath);
	if (db == NULL) {
		OutputDebugStringW(L"sessionInit: failed to create database.\n");
		return false;
	}
	if (!databaseLoadH(db, head, settingsGet()->ramHistoryCount)) {
		OutputDebugStringW(L"sessionInit: failed to load existing history.\n");
		sessionShutdown();
		return false;
	}
	return true;
}
bool sessionLoadAll(ClipboardEntry** head, int maxCount) {
	if (db == NULL || head == NULL || maxCount < 1) { return false; }
	*head = NULL;
	return databaseLoadH(db, head, maxCount);
}
bool sessionFlush(void) {
	if (db == NULL) { return false; }
	return databaseFlushH(db);
}

bool sessionTouch(const wchar_t* text, size_t maxDbCount) {
	if (db == NULL) { return false; }
	return databaseTouchH(db, text, (int)maxDbCount);
}

bool sessionSearch(const wchar_t* query, int maxResults, ClipboardEntry** results) {
	if (db == NULL) { return false; }
	return databaseSearchH(db, query, maxResults, results);
}

bool sessionSetPinned(const wchar_t* text, bool pinned) {
	if (db == NULL) { return false; }
	return databaseSetPinned(db, text, pinned);
}

bool sessionDelete(const wchar_t* text) {
	if (db == NULL) { return false; }
	return databaseDeleteEntry(db, text);
}

int sessionCount(void) {
	if (db == NULL) { return -1; }
	return databaseCountH(db);
}

void sessionShutdown(void) {
	if (db != NULL) {
		databaseDestroy(db);
		db = NULL;
	}
}