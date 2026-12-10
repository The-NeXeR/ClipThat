#ifndef DATABASE_H
#define DATABASE_H

#include <wchar.h>
#include <stdbool.h>
#include "sqlite3.h"
#include "clipboard.h"

typedef struct Database {
	sqlite3* handle; 
	wchar_t* path;
} Database;

// database cycle
Database* databaseCreate(const wchar_t* path);
void databaseDestroy(Database* db);
bool databaseOpen(Database* db);
void databaseClose(Database* db);

// database setup
bool databaseInit(Database* db);

// database load/touch/search/pin/delete/count
bool databaseLoadH(Database* db, ClipboardEntry** head, int limit);
bool databaseTouchH(Database* db, const wchar_t* text, int maxDbCount);
bool databaseSearchH(Database* db, const wchar_t* query, int maxResults, ClipboardEntry** results);
bool databaseSetPinned(Database* db, const wchar_t* text, bool pinned);
bool databaseDeleteEntry(Database* db, const wchar_t* text);
int databaseCountH(Database* db);

// database flush
bool databaseFlushH(Database* db);

#endif // !DATABASE_H
